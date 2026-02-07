#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
DEFAULT_PROMPT_FILE="${REPO_ROOT}/tests/RQ1/prompt_list.txt"
PROMPT_FILE="${1:-$DEFAULT_PROMPT_FILE}"

# Default nodes to trigger on (Device A)
if [ $# -ge 2 ]; then
    shift
    NODE_INDICES=("$@")
else
    NODE_INDICES=(0)
fi

echo "Using prompt file: ${PROMPT_FILE}"
echo "Trigger Node indices: ${NODE_INDICES[*]}"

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

# ==========================================
# 1. Detect Devices & Build CSV Header
# ==========================================
TOTAL_DEVICES=$(adb devices | awk 'NR>1 && $2=="device" {count++} END {print count}')
echo "Detected $TOTAL_DEVICES devices in the mesh."

LOG_FILE="${REPO_ROOT}/tests/RQ2/rq2_2_main.csv"

# Construct dynamic header: timestamp,prompt,...,test_case,dev0_cpu,dev0_ram,dev1_cpu,dev1_ram...
HEADER="timestamp,prompt_number,winner_device,winner_latency_score,execution_time,test_case"
for (( i=0; i<TOTAL_DEVICES; i++ )); do
    HEADER="${HEADER},dev${i}_cpu,dev${i}_ram"
done

if [ ! -f "$LOG_FILE" ]; then
    echo "$HEADER" > "$LOG_FILE"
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

    # Use host 'timeout' to avoid adb hanging forever; use nohup to background on-device
    timeout 5 adb -s "$DEVICE_ID" shell "cd /data/local/tmp/cppllama-bundle && chmod +x loadgen ramload || true; nohup ./loadgen $cpu_pct 8 >/dev/null 2>&1 < /dev/null &" 2>/dev/null || true
    timeout 5 adb -s "$DEVICE_ID" shell "cd /data/local/tmp/cppllama-bundle && nohup ./ramload $ram_pct 8 >/dev/null 2>&1 < /dev/null &" 2>/dev/null || true
}

stop_device_loads() {
    local node_index="$1"
    DEVICE_ID=$(adb devices | awk 'NR>1 && $2=="device" {print $1}' | sed -n "$((node_index+1))p")
    if [ -z "$DEVICE_ID" ]; then return 1; fi
    timeout 5 adb -s "$DEVICE_ID" shell "pkill -f loadgen || true; pkill -f ramload || true; killall loadgen || true; killall ramload || true" 2>/dev/null || true
    sleep 0.5
}

# Helper to generate random load based on condition relative to base value
get_random_load() {
    local base=$1
    local cond=$2
    
    if [ "$cond" == "e" ]; then
        echo "$base"
    elif [ "$cond" == "h" ]; then
        if [ "$base" -ge 99 ]; then echo "-1"; return; fi
        shuf -i "$((base+1))-100" -n 1
    elif [ "$cond" == "l" ]; then
        if [ "$base" -le 1 ]; then echo "-1"; return; fi
        shuf -i "1-$((base-1))" -n 1
    else
        echo "$base"
    fi
}

# Background job: run trigger_orchestrator
run_job() {
    local p_index="$1"
    local node="$2"
    local prompt_text="$3"
    local t_case="$4"
    local csv_suffix="$5" # Contains the "dev0_cpu,dev0_ram,..." part
    
    # Generate filename based on partial info to avoid too long names, or just use p_index
    local outfile="$RUN_DIR/p${p_index}_n${node}_${t_case}.log"

    start_ts=$(date +%s.%N)
    start_time_human=$(date '+%F %T')
    echo "[$t_case] Starting prompt $((p_index+1)) on node $node"

    # Run the orchestrator and capture output
    ./build-tools/trigger_orchestrator "$node" "$prompt_text" > "$outfile" 2>&1 || true

    end_ts=$(date +%s.%N)
    elapsed=$(awk -v s="$start_ts" -v e="$end_ts" 'BEGIN{printf "%.3f", e - s}')
    output="$(cat "$outfile")"

    # Parse winner device
    winner_device="$(echo "$output" | awk -F'✓ Winner: ' '/✓ Winner:/ { split($2,a," "); print a[1]; exit }')"
    if [ -z "$winner_device" ]; then winner_device="$(echo "$output" | awk -F'\[WINNER\] ' '/\[WINNER\]/ { split($2,a," "); print a[1]; exit }')"; fi
    if [ -z "$winner_device" ]; then winner_device="$(echo "$output" | awk -F'Winner was ' '/Winner was/ { split($2,a," "); print a[1]; exit }')"; fi
    if [ -z "$winner_device" ]; then winner_device="N/A"; fi

    # Parse winner latency/score
    winner_score="$(echo "$output" | sed -n 's/.*(score: *\([0-9.]*\)).*/\1/p' | head -n1)"
    if [ -z "$winner_score" ]; then winner_score="$(echo "$output" | sed -n 's/.*latency score: *\([0-9.]*\)s.*/\1/p' | head -n1)"; fi
    if [ -z "$winner_score" ]; then winner_score="N/A"; fi

    # Parse execution time
    exec_time="$(echo "$output" | awk '/\[TIME\] Execution Time:/ { if (match($0, /[0-9]+(\.[0-9]+)?/)) {print substr($0,RSTART,RLENGTH)} }' | head -n1)"
    if [ -z "$exec_time" ]; then exec_time="$(echo "$output" | awk '/Execution completed/ { if (match($0, /[0-9]+(\.[0-9]+)?/)) {print substr($0,RSTART,RLENGTH)} }' | head -n1)"; fi
    if [ -z "$exec_time" ]; then exec_time="$(echo "$output" | awk '/Execution Time:/ { if (match($0, /[0-9]+(\.[0-9]+)?/)) {print substr($0,RSTART,RLENGTH)} }' | head -n1)"; fi
    if [ -z "$exec_time" ]; then exec_time="N/A"; fi

    # Append CSV line
    # Format: basics , test_case , dynamic_device_loads
    csv_line="\"$start_time_human\",$((p_index+1)),\"$winner_device\",$winner_score,$exec_time,\"$t_case\",$csv_suffix"
    append_csv "$csv_line"
}

# Define the test cases (h=Higher, l=Lower, e=Equal)
TEST_CASES=("hh" "hl" "he" "lh" "ll" "le" "ee")

# Iterate CPU/RAM sweep for the Trigger Device (A)
for cpu in $(seq 5 10 95); do
    for ram in $(seq 5 10 95); do
        echo "\n=== SWEEP: Trigger Device CPU=${cpu}% RAM=${ram}% ==="
        
        for node in "${NODE_INDICES[@]}"; do
            echo "--- Focus: Triggering on Node ${node} ---"
            
            # 1. Start load on the Trigger Device A (Baseline load)
            start_device_loads "$node" "$cpu" "$ram" || true

            # 2. Iterate through Decision Quality Test Cases
            for t_case in "${TEST_CASES[@]}"; do
                cpu_cond="${t_case:0:1}" # first char
                ram_cond="${t_case:1:1}" # second char
                
                # Check for impossible cases for the general condition
                check_cpu=$(get_random_load "$cpu" "$cpu_cond")
                check_ram=$(get_random_load "$ram" "$ram_cond")
                
                if [ "$check_cpu" == "-1" ] || [ "$check_ram" == "-1" ]; then
                    continue
                fi

                # Arrays to store the exact load on each device for logging
                # Initialize with 0
                declare -a current_cpu_loads
                declare -a current_ram_loads
                for (( k=0; k<TOTAL_DEVICES; k++ )); do
                    current_cpu_loads[$k]=0
                    current_ram_loads[$k]=0
                done

                # Set Trigger Node Load in array
                current_cpu_loads[$node]=$cpu
                current_ram_loads[$node]=$ram

                echo "  > Test Case: $t_case (Applying background loads to others...)"

                # 3. Apply randomized loads to ALL OTHER devices and record them
                active_others=()
                for (( i=0; i<TOTAL_DEVICES; i++ )); do
                    if [ "$i" -eq "$node" ]; then continue; fi
                    
                    # Generate random load satisfying the condition
                    other_cpu=$(get_random_load "$cpu" "$cpu_cond")
                    other_ram=$(get_random_load "$ram" "$ram_cond")
                    
                    if [ "$other_cpu" != "-1" ] && [ "$other_ram" != "-1" ]; then
                        start_device_loads "$i" "$other_cpu" "$other_ram" || true
                        active_others+=("$i")
                        
                        # Store in array for CSV
                        current_cpu_loads[$i]=$other_cpu
                        current_ram_loads[$i]=$other_ram
                    fi
                done
                
                # Construct the CSV suffix string: "d0_c,d0_r,d1_c,d1_r,..."
                csv_suffix=""
                for (( k=0; k<TOTAL_DEVICES; k++ )); do
                    val_c="${current_cpu_loads[$k]}"
                    val_r="${current_ram_loads[$k]}"
                    if [ -z "$csv_suffix" ]; then
                        csv_suffix="$val_c,$val_r"
                    else
                        csv_suffix="$csv_suffix,$val_c,$val_r"
                    fi
                done

                # Allow environment to stabilize
                sleep 2

                # 4. Run Prompts on Trigger Device A
                pids=()
                for p_index in "${!PROMPTS[@]}"; do
                    prompt_text="${PROMPTS[$p_index]}"
                    # Pass the csv_suffix to run_job
                    run_job "$p_index" "$node" "$prompt_text" "$t_case" "$csv_suffix" &
                    pids+=("$!")
                    sleep 1.1
                done

                # Wait for completion
                for pid in "${pids[@]}"; do
                    wait "$pid" || true
                done

                # 5. Stop loads on OTHER devices
                for other_node in "${active_others[@]}"; do
                    stop_device_loads "$other_node" || true
                done
                
                sleep 1
            done # End Test Case Loop

            # 6. Stop load on Trigger Device A
            stop_device_loads "$node" || true
            echo "Completed all cases for Node ${node} @ ${cpu}%/${ram}%. Cooling down..."
            sleep 2
        done
    done
done

echo "\nAll sweeps complete. Logs in $RUN_DIR"