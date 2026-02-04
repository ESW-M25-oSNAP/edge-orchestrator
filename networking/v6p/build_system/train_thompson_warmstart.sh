#!/bin/bash
#
# train_thompson_warmstart.sh: Computes Thompson Sampler initialization matrices from final2.csv
#
# This script implements Ridge Regression to compute warm-start matrices:
# A_ttft = I + X^T * X
# b_ttft = X^T * y_ttft
# A_tps = I + X^T * X  (same as A_ttft)
# b_tps = X^T * y_tps
#
# Feature vector: [1.0, cpu_load/100, ram_load/100, prompt_length/1000]
# Target 1: ttft_sec (Time to First Token)
# Target 2: stream_speed_tps (Tokens Per Second)
#

# --- Configuration ---
DATASET_FILE="../../data_collection/final/final2.csv"
OUTPUT_FILE="thompson_matrices.txt"

# Column indices (0-based for awk)
COL_CPU_LOAD=1    # cpu_load
COL_RAM_LOAD=2    # ram_load
COL_PLEN=5        # prompt_length
COL_TTFT=6        # ttft_sec
COL_TPS=7         # stream_speed_tps

DIMENSIONS=4
BC_SCALE=10

# --- Helper function ---
calc() {
    echo "scale=$BC_SCALE; $@" | bc -l
}

# --- Check dataset ---
if [ ! -f "$DATASET_FILE" ]; then
    echo "Error: Dataset file not found at '$DATASET_FILE'" >&2
    exit 1
fi

echo "========================================================================"
echo "Thompson Sampler Warm-Start Training"
echo "========================================================================"
echo "Dataset: $DATASET_FILE"
echo "Features: [1.0, cpu/100, ram/100, prompt_len/1000]"
echo "Targets: TTFT (seconds), TPS (tokens/sec)"
echo "========================================================================"
echo ""

# --- Initialize A = Identity ---
declare -a A_arr
d=$DIMENSIONS
for ((i=0; i<d; i++)); do
    for ((j=0; j<d; j++)); do
        idx=$((i * d + j))
        if [ $i -eq $j ]; then
            A_arr[$idx]="1.0"
        else
            A_arr[$idx]="0.0"
        fi
    done
done

# --- Initialize b_ttft = Zeros ---
declare -a b_ttft_arr
for ((i=0; i<d; i++)); do
    b_ttft_arr[$i]="0.0"
done

# --- Initialize b_tps = Zeros ---
declare -a b_tps_arr
for ((i=0; i<d; i++)); do
    b_tps_arr[$i]="0.0"
done

# --- Process dataset ---
line_count=0
skip_count=0

while IFS=, read -r -a cols; do
    # Skip empty lines
    if [ ${#cols[@]} -eq 0 ]; then
        continue
    fi

    # Skip header
    if (( line_count == 0 )); then
        line_count=$((line_count + 1))
        echo "Header: ${cols[*]}"
        continue
    fi

    # Extract raw values
    cpu_raw=${cols[$COL_CPU_LOAD]}
    ram_raw=${cols[$COL_RAM_LOAD]}
    plen_raw=${cols[$COL_PLEN]}
    ttft_raw=${cols[$COL_TTFT]}
    tps_raw=${cols[$COL_TPS]}

    # Validate and set defaults
    cpu_raw=${cpu_raw:-0}
    ram_raw=${ram_raw:-0}
    plen_raw=${plen_raw:-0}
    ttft_raw=${ttft_raw:-0}
    tps_raw=${tps_raw:-0}

    # Skip rows with invalid data (zero values likely indicate errors)
    if [ $(echo "$ttft_raw == 0" | bc) -eq 1 ] || [ $(echo "$tps_raw == 0" | bc) -eq 1 ]; then
        skip_count=$((skip_count + 1))
        continue
    fi

    # Normalize features
    x_c="1.0"
    x_cpu=$(calc "$cpu_raw / 100.0")
    x_ram=$(calc "$ram_raw / 100.0")
    x_plen=$(calc "$plen_raw / 1000.0")

    # Feature vector
    x=($x_c $x_cpu $x_ram $x_plen)

    # Target values
    y_ttft="$ttft_raw"
    y_tps="$tps_raw"

    # --- Update A: A = A + (x * x^T) ---
    for ((i=0; i<d; i++)); do
        for ((j=0; j<d; j++)); do
            idx=$((i * d + j))
            x_i=${x[i]}
            x_j=${x[j]}
            
            x_outer=$(calc "$x_i * $x_j")
            a_old=${A_arr[$idx]}
            
            A_arr[$idx]=$(calc "$a_old + $x_outer")
        done
    done

    # --- Update b_ttft: b_ttft = b_ttft + (x * y_ttft) ---
    for ((i=0; i<d; i++)); do
        x_i=${x[i]}
        x_scaled=$(calc "$x_i * $y_ttft")
        b_old=${b_ttft_arr[i]}
        b_ttft_arr[$i]=$(calc "$b_old + $x_scaled")
    done

    # --- Update b_tps: b_tps = b_tps + (x * y_tps) ---
    for ((i=0; i<d; i++)); do
        x_i=${x[i]}
        x_scaled=$(calc "$x_i * $y_tps")
        b_old=${b_tps_arr[i]}
        b_tps_arr[$i]=$(calc "$b_old + $x_scaled")
    done

    # Progress
    line_count=$((line_count + 1))
    if (( (line_count - 1) % 500 == 0 && line_count > 1 )); then
        echo "Processed $((line_count - 1)) rows..."
    fi

done < <(tr -d '\r' < "$DATASET_FILE")

total_processed=$((line_count - 1 - skip_count))

echo ""
echo "========================================================================"
echo "Processing Complete"
echo "========================================================================"
echo "Total rows: $((line_count - 1))"
echo "Valid rows: $total_processed"
echo "Skipped rows: $skip_count"
echo "========================================================================"
echo ""

# --- Calculate statistics ---
echo "Computing dataset statistics..."

# Average TTFT
avg_ttft=$(awk -F',' 'NR>1 && $7>0 {sum+=$7; count++} END {if(count>0) print sum/count; else print 0}' "$DATASET_FILE")
echo "Average TTFT: ${avg_ttft} seconds"

# Average TPS
avg_tps=$(awk -F',' 'NR>1 && $8>0 {sum+=$8; count++} END {if(count>0) print sum/count; else print 0}' "$DATASET_FILE")
echo "Average TPS: ${avg_tps} tokens/sec"

echo ""
echo "========================================================================"
echo "Matrix A (shared for TTFT and TPS)"
echo "========================================================================"
for ((i=0; i<d; i++)); do
    line=""
    for ((j=0; j<d; j++)); do
        idx=$((i * d + j))
        line+="$(printf '%15.6f' ${A_arr[$idx]}) "
    done
    echo "$line"
done

echo ""
echo "========================================================================"
echo "Vector b_ttft (for Time to First Token)"
echo "========================================================================"
for ((i=0; i<d; i++)); do
    printf '%15.6f\n' ${b_ttft_arr[i]}
done

echo ""
echo "========================================================================"
echo "Vector b_tps (for Tokens Per Second)"
echo "========================================================================"
for ((i=0; i<d; i++)); do
    printf '%15.6f\n' ${b_tps_arr[i]}
done

# --- Generate C++ formatted output ---
echo ""
echo "========================================================================"
echo "Generating C++ Formatted Output"
echo "========================================================================"

cat > "$OUTPUT_FILE" <<EOF
// Thompson Sampler Initialization Matrices
// Generated from: $DATASET_FILE
// Date: $(date)
// Total observations: $total_processed
// Average TTFT: ${avg_ttft} sec
// Average TPS: ${avg_tps} tok/s

// A_ttft (4x4 matrix, row-major order)
const double A_ttft_init[16] = {
EOF

# Write A matrix
for ((i=0; i<d; i++)); do
    line="    "
    for ((j=0; j<d; j++)); do
        idx=$((i * d + j))
        val=${A_arr[$idx]}
        line+="$val"
        if [ $idx -lt 15 ]; then
            line+=", "
        fi
    done
    echo "$line" >> "$OUTPUT_FILE"
done

cat >> "$OUTPUT_FILE" <<EOF
};

// b_ttft (4-element vector)
const double b_ttft_init[4] = {
    ${b_ttft_arr[0]}, ${b_ttft_arr[1]}, ${b_ttft_arr[2]}, ${b_ttft_arr[3]}
};

// A_ss (4x4 matrix, same as A_ttft)
const double A_ss_init[16] = {
EOF

# Write A matrix again (same for TPS)
for ((i=0; i<d; i++)); do
    line="    "
    for ((j=0; j<d; j++)); do
        idx=$((i * d + j))
        val=${A_arr[$idx]}
        line+="$val"
        if [ $idx -lt 15 ]; then
            line+=", "
        fi
    done
    echo "$line" >> "$OUTPUT_FILE"
done

cat >> "$OUTPUT_FILE" <<EOF
};

// b_ss (4-element vector for TPS)
const double b_ss_init[4] = {
    ${b_tps_arr[0]}, ${b_tps_arr[1]}, ${b_tps_arr[2]}, ${b_tps_arr[3]}
};
EOF

echo ""
echo "✓ C++ formatted output saved to: $OUTPUT_FILE"
echo ""
echo "========================================================================"
echo "Next Steps"
echo "========================================================================"
echo "1. Copy the matrix values from $OUTPUT_FILE"
echo "2. Update thompson_solver.cpp (lines 31-48)"
echo "3. Rebuild: ./build_thompson.sh"
echo "4. Deploy: ./deploy_thompson.sh"
echo "========================================================================"
