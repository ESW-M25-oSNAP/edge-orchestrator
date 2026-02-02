#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
DEFAULT_PROMPT_FILE="${REPO_ROOT}/tests/RQ1/prompt_list.txt"
PROMPT_FILE="${1:-$DEFAULT_PROMPT_FILE}"

# Default nodes
if [ $# -ge 2 ]; then
    shift
    NODE_INDICES=("$@")
else
    NODE_INDICES=(1)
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
current_prompt=""
while IFS= read -r line || [ -n "$line" ]; do
    if [[ "$line" == "ENDOFPROMPT" ]]; then
        if [[ -n "${current_prompt// }" ]]; then
            PROMPTS+=("$current_prompt")
        fi
        current_prompt=""
    else
        if [[ -n "$current_prompt" ]]; then
            current_prompt="${current_prompt}"$'\n'"${line}"
        else
            current_prompt="$line"
        fi
    fi
done < "$PROMPT_FILE"
if [[ -n "${current_prompt// }" ]]; then
    PROMPTS+=("$current_prompt")
fi

if [ ${#PROMPTS[@]} -eq 0 ]; then
    echo "No prompts found in '$PROMPT_FILE'"
    exit 1
fi

# Initialize CSV log (timestamp,prompt_number,winner_device,winner_latency_score,execution_time)
LOG_FILE="${REPO_ROOT}/tests/RQ1/latency.csv"
if [ ! -f "$LOG_FILE" ]; then
    echo "timestamp,prompt_number,winner_device,winner_latency_score,execution_time,cpu_percent,ram_percent" > "$LOG_FILE"
fi

echo "\n=== Triggering prompts on nodes (parallel) ==="

# Create a run directory for outputs
RUN_DIR="${REPO_ROOT}/latency_$(date +%s)"
mkdir -p "$RUN_DIR"

# Simple CSV append helper using a directory lock to avoid races
append_csv() {
    local line="$1"
    local lockdir="${LOG_FILE}.lock"
    # Spin until we get the lock
    while ! mkdir "$lockdir" 2>/dev/null; do
        sleep 0.05
    done
    echo "$line" >> "$LOG_FILE"
    rmdir "$lockdir"
}

# Start CPU/RAM loads on the device (node index -> adb device id)
start_device_loads() {
    local node_index="$1"
    local cpu_pct="$2"
    local ram_pct="$3"

    DEVICE_ID=$(adb devices | awk 'NR>1 && $2=="device" {print $1}' | sed -n "$((node_index+1))p")
    if [ -z "$DEVICE_ID" ]; then
        echo "Error: No device found for node index $node_index"
        return 1
    fi

    echo "Starting loadgen on device $DEVICE_ID (cpu=$cpu_pct, ram=$ram_pct)"

    # Use host 'timeout' to avoid adb hanging forever; use nohup to background on-device
    timeout 5 adb -s "$DEVICE_ID" shell "cd /data/local/tmp/cppllama-bundle && chmod +x loadgen ramload || true; nohup ./loadgen $cpu_pct 8 >/dev/null 2>&1 < /dev/null &" 2>/dev/null || true
    timeout 5 adb -s "$DEVICE_ID" shell "cd /data/local/tmp/cppllama-bundle && nohup ./ramload $ram_pct 8 >/dev/null 2>&1 < /dev/null &" 2>/dev/null || true

    # Verify processes started (retry a few times)
    started_loadgen=0
    started_ramload=0
    for i in $(seq 1 6); do
        sleep 0.5
        if [ $started_loadgen -eq 0 ]; then
            pids=$(adb -s "$DEVICE_ID" shell "pgrep -f loadgen || true" 2>/dev/null | tr -d '\r')
            if [ -n "$pids" ]; then
                started_loadgen=1
            fi
        fi
        if [ $started_ramload -eq 0 ]; then
            rids=$(adb -s "$DEVICE_ID" shell "pgrep -f ramload || true" 2>/dev/null | tr -d '\r')
            if [ -n "$rids" ]; then
                started_ramload=1
            fi
        fi
        if [ $started_loadgen -eq 1 ] && [ $started_ramload -eq 1 ]; then
            break
        fi
    done

    if [ $started_loadgen -eq 0 ]; then
        echo "Warning: loadgen not detected on $DEVICE_ID after start (continuing)"
    fi
    if [ $started_ramload -eq 0 ]; then
        echo "Warning: ramload not detected on $DEVICE_ID after start (continuing)"
    fi

    # Allow brief ramp-up (2s as requested)
    sleep 2
}

stop_device_loads() {
    local node_index="$1"
    DEVICE_ID=$(adb devices | awk 'NR>1 && $2=="device" {print $1}' | sed -n "$((node_index+1))p")
    if [ -z "$DEVICE_ID" ]; then
        echo "Error: No device found for node index $node_index"
        return 1
    fi
    echo "Stopping load processes on device $DEVICE_ID"
    timeout 5 adb -s "$DEVICE_ID" shell "pkill -f loadgen || true; pkill -f ramload || true; killall loadgen || true; killall ramload || true" 2>/dev/null || true

    # Small delay for processes to stop
    sleep 1
}

# Background job: run trigger_orchestrator for a specific prompt/node and log results
# Now accepts cpu and ram arguments for logging purposes
run_job() {
    local p_index="$1"
    local node="$2"
    local prompt_text="$3"
    local cpu_pct="$4"
    local ram_pct="$5"
    local outfile="$RUN_DIR/p${p_index}_n${node}_c${cpu_pct}_r${ram_pct}.log"

    start_ts=$(date +%s.%N)
    start_time_human=$(date '+%F %T')
    echo "Starting prompt $((p_index+1)) on node $node at $start_time_human (cpu=$cpu_pct, ram=$ram_pct)"

    # Run the orchestrator and capture output
    ./build-tools/trigger_orchestrator "$node" "$prompt_text" > "$outfile" 2>&1 || true

    end_ts=$(date +%s.%N)
    elapsed=$(awk -v s="$start_ts" -v e="$end_ts" 'BEGIN{printf "%.3f", e - s}')
    output="$(cat "$outfile")"

    # Parse winner device (try multiple formats)
    winner_device="$(echo "$output" | awk -F'✓ Winner: ' '/✓ Winner:/ { split($2,a," "); print a[1]; exit }')"
    if [ -z "$winner_device" ]; then
        winner_device="$(echo "$output" | awk -F'\[WINNER\] ' '/\[WINNER\]/ { split($2,a," "); print a[1]; exit }')"
    fi
    if [ -z "$winner_device" ]; then
        winner_device="$(echo "$output" | awk -F'Winner was ' '/Winner was/ { split($2,a," "); print a[1]; exit }')"
    fi
    if [ -z "$winner_device" ]; then
        winner_device="N/A"
    fi

    # Parse winner latency/score if present
    winner_score="$(echo "$output" | sed -n 's/.*(score: *\([0-9.]*\)).*/\1/p' | head -n1)"
    if [ -z "$winner_score" ]; then
        winner_score="$(echo "$output" | sed -n 's/.*latency score: *\([0-9.]*\)s.*/\1/p' | head -n1)"
    fi
    if [ -z "$winner_score" ]; then
        winner_score="N/A"
    fi

    # Prefer the device-reported [TIME] marker and pick the FIRST occurrence (device internal time).
    exec_time=""

    # 1) [TIME] Execution Time: 6.832s  (pick first match)
    exec_time="$(echo "$output" | awk '/\[TIME\] Execution Time:/ { if (match($0, /[0-9]+(\.[0-9]+)?/)) {print substr($0,RSTART,RLENGTH)} }' | head -n1)"

    # 2) "Execution completed in 6.832344s" or "✓ Execution completed in 6.832344s" (pick earliest)
    if [ -z "$exec_time" ]; then
        exec_time="$(echo "$output" | awk '/Execution completed/ { if (match($0, /[0-9]+(\.[0-9]+)?/)) {print substr($0,RSTART,RLENGTH)} }' | head -n1)"
    fi

    # 3) Generic "Execution Time: 6.832s" occurrences (pick earliest)
    if [ -z "$exec_time" ]; then
        exec_time="$(echo "$output" | awk '/Execution Time:/ { if (match($0, /[0-9]+(\.[0-9]+)?/)) {print substr($0,RSTART,RLENGTH)} }' | head -n1)"
    fi

    if [ -z "$exec_time" ]; then
        exec_time="N/A"
        echo "Warning: No execution time marker found in output; recorded execution_time as N/A for $outfile"
    else
        # If we also measured wall-clock elapsed, report discrepancy for debugging
        if [ "$exec_time" != "N/A" ] && [ "$(printf "%.3f" "$elapsed")" != "$exec_time" ]; then
            echo "Debug: device reported exec_time=$exec_time s, host measured elapsed=$elapsed s" >> "$outfile"
        fi
    fi

    # Append CSV line: timestamp,prompt_number,winner_device,winner_latency_score,execution_time
    csv_line="\"$start_time_human\",$((p_index+1)),\"$winner_device\",$winner_score,$exec_time,$cpu_pct,$ram_pct"
    append_csv "$csv_line"
    echo "Logged results to $LOG_FILE: $csv_line (details in $outfile)"
}


# Iterate CPU/RAM sweep and run all prompts for each combination
for cpu in $(seq 10 10 95); do
    for ram in $(seq 5 10 95); do
        echo "\n=== CPU=${cpu}% RAM=${ram}% ==="
        for node in "${NODE_INDICES[@]}"; do
            echo "Preparing node ${node} for load (cpu=${cpu}, ram=${ram})"
            start_device_loads "$node" "$cpu" "$ram" || true

            # Spawn all prompts in parallel for this node under the same load
            pids=()
            for p_index in "${!PROMPTS[@]}"; do
                prompt_text="${PROMPTS[$p_index]}"
                echo "Node ${node} -> '${prompt_text}' (starting under load)"
                run_job "$p_index" "$node" "$prompt_text" "$cpu" "$ram" &
                pids+=("$!")
                sleep 1.1
            done

            # Wait for all prompts on this node to finish
            for pid in "${pids[@]}"; do
                wait "$pid" || true
            done

            # Stop loads and allow cooldown
            stop_device_loads "$node" || true
            echo "Completed CPU=${cpu}% RAM=${ram}% for node ${node}. Cooling down..."
            sleep 100
        done
    done
done

echo "\nAll sweeps complete. Logs in $RUN_DIR"