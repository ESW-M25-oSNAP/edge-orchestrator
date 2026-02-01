#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${SCRIPT_DIR}"
DEFAULT_PROMPT_FILE="${REPO_ROOT}/prompt_list.txt"
PROMPT_FILE="${1:-$DEFAULT_PROMPT_FILE}"

# Default nodes
if [ $# -ge 2 ]; then
    shift
    NODE_INDICES=("$@")
else
    NODE_INDICES=(0)
fi

echo "Using prompt file: ${PROMPT_FILE}"
echo "Node indices: ${NODE_INDICES[*]}"

if [ ! -x "${REPO_ROOT}/setup_mesh_network.sh" ]; then
    echo "Error: ${REPO_ROOT}/setup_mesh_network.sh not found or not executable"
    exit 1
fi
if [ ! -x "${REPO_ROOT}/restart_mesh_nodes.sh" ]; then
    echo "Error: ${REPO_ROOT}/restart_mesh_nodes.sh not found or not executable"
    exit 1
fi

echo "\n=== Setting up mesh network ==="
cd "${REPO_ROOT}"
"${REPO_ROOT}/setup_mesh_network.sh"

echo "\n=== Restarting mesh network ==="
"${REPO_ROOT}/restart_mesh_nodes.sh"

cd "${REPO_ROOT}/build_system"
if [ ! -x "./build-tools/trigger_orchestrator" ]; then
    echo "\ntrigger_orchestrator not found, attempting to build..."
    if [ -x "./build_tools.sh" ]; then
        ./build_tools.sh || true
    fi
    if [ ! -x "./build-tools/trigger_orchestrator" ]; then
        echo "Error: ./build-tools/trigger_orchestrator not found or failed to build"
        exit 1
    fi
fi

if [ ! -f "$PROMPT_FILE" ]; then
    echo "Error: prompt file '$PROMPT_FILE' not found"
    exit 1
fi

PROMPTS=()
while IFS= read -r line || [ -n "$line" ]; do
    prompt="$line"
    if [[ -z "${prompt// }" ]] || [[ "$prompt" =~ ^# ]]; then
        continue
    fi
    PROMPTS+=("$prompt")
done < "$PROMPT_FILE"

if [ ${#PROMPTS[@]} -eq 0 ]; then
    echo "No prompts found in '$PROMPT_FILE'"
    exit 1
fi

# Initialize CSV log (timestamp,prompt_number,winner_device,winner_latency_score,execution_time)
LOG_FILE="${REPO_ROOT}/orch_results.csv"
if [ ! -f "$LOG_FILE" ]; then
    echo "timestamp,prompt_number,winner_device,winner_latency_score,execution_time" > "$LOG_FILE"
fi

echo "\n=== Triggering prompts on nodes ==="
for p_index in "${!PROMPTS[@]}"; do
    prompt_text="${PROMPTS[$p_index]}"
    echo "\n--- Prompt $((p_index+1))/${#PROMPTS[@]}: ${prompt_text} ---"

    for node in "${NODE_INDICES[@]}"; do
        echo "Node ${node} -> '${prompt_text}'"

        # Record start time and run the orchestrator trigger, capturing output
        start_ts=$(date +%s.%N)
        start_time_human=$(date '+%F %T')
        output="$(./build-tools/trigger_orchestrator "$node" "$prompt_text" 2>&1 || true)"
        echo "$output"
        end_ts=$(date +%s.%N)

        # Compute elapsed time (seconds)
        elapsed=$(awk -v s="$start_ts" -v e="$end_ts" 'BEGIN{printf "%.3f", e - s}')

        # Parse winner device (try multiple formats)
        winner_device=$(echo "$output" | awk -F'✓ Winner: ' '/✓ Winner:/ { split($2,a," "); print a[1]; exit }')
        if [ -z "$winner_device" ]; then
            winner_device=$(echo "$output" | awk -F'\[WINNER\] ' '/\[WINNER\]/ { split($2,a," "); print a[1]; exit }')
        fi
        if [ -z "$winner_device" ]; then
            winner_device=$(echo "$output" | awk -F'Winner was ' '/Winner was/ { split($2,a," "); print a[1]; exit }')
        fi
        if [ -z "$winner_device" ]; then
            winner_device="N/A"
        fi

        # Parse winner latency/score if present
        winner_score=$(echo "$output" | sed -n 's/.*(score: *\([0-9.]*\)).*/\1/p' | head -n1)
        if [ -z "$winner_score" ]; then
            winner_score=$(echo "$output" | sed -n 's/.*latency score: *\([0-9.]*\)s.*/\1/p' | head -n1)
        fi
        if [ -z "$winner_score" ]; then
            winner_score="N/A"
        fi

        # Try extracting execution time from output; fallback to measured elapsed time
        exec_time=$(echo "$output" | sed -n 's/.*Execution completed in *\([0-9.]*\)s.*/\1/p' | tail -n1)
        if [ -z "$exec_time" ]; then
            exec_time="$elapsed"
        fi

        # Append CSV line: timestamp,prompt_number,winner_device,winner_latency_score,execution_time
        csv_line="\"$start_time_human\",$((p_index+1)),\"$winner_device\",$winner_score,$exec_time"
        echo "$csv_line" >> "$LOG_FILE"
        echo "Logged results to $LOG_FILE: $csv_line"

        sleep 30
    done

    sleep 30
done

echo "\nAll prompts triggered on all nodes."