#!/usr/bin/env bash
# example_training_runs.sh - Example commands for Thompson Sampler training

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TRAIN_SCRIPT="${SCRIPT_DIR}/train_thompson_sampler.py"

echo "=================================================="
echo "Thompson Sampler Training Examples"
echo "=================================================="
echo ""

# Example 1: Quick test (fast, for verification)
echo "Example 1: Quick Test Run (3x3 = 9 load points)"
echo "  Estimated time: ~15 minutes"
echo "  Command:"
echo "    $TRAIN_SCRIPT \\"
echo "      --cpu-start 10 --cpu-end 50 --cpu-step 20 \\"
echo "      --ram-start 10 --ram-end 50 --ram-step 20 \\"
echo "      --output quick_test.csv"
echo ""

# Example 2: Medium coverage
echo "Example 2: Medium Coverage (7x7 = 49 load points)"
echo "  Estimated time: ~2 hours"
echo "  Command:"
echo "    $TRAIN_SCRIPT \\"
echo "      --cpu-step 15 --ram-step 15 \\"
echo "      --output medium_training.csv"
echo ""

# Example 3: Full training (default)
echo "Example 3: Full Training (17x17 = 289 load points)"
echo "  Estimated time: ~10 hours"
echo "  Command:"
echo "    $TRAIN_SCRIPT \\"
echo "      --output full_training.csv"
echo ""

# Example 4: Custom device and prompts
echo "Example 4: Custom Device and Prompts"
echo "  Command:"
echo "    $TRAIN_SCRIPT \\"
echo "      --device ABC123XYZ \\"
echo "      --prompts tests/RQ1/prompt_list.txt \\"
echo "      --output custom_device_training.csv"
echo ""

# Example 5: Focused training (high load only)
echo "Example 5: High Load Training (60-100% CPU/RAM)"
echo "  Useful for training on heavy load scenarios"
echo "  Command:"
echo "    $TRAIN_SCRIPT \\"
echo "      --cpu-start 60 --cpu-end 100 --cpu-step 10 \\"
echo "      --ram-start 60 --ram-end 100 --ram-step 10 \\"
echo "      --output high_load_training.csv"
echo ""

# Example 6: Background training with logging
echo "Example 6: Background Training with Logging"
echo "  Run training in background and save logs"
echo "  Command:"
echo "    nohup $TRAIN_SCRIPT \\"
echo "      --output background_training.csv \\"
echo "      > training_log.txt 2>&1 &"
echo "    echo \$! > training.pid"
echo ""
echo "  Monitor progress:"
echo "    tail -f training_log.txt"
echo ""
echo "  Stop training:"
echo "    kill \$(cat training.pid)"
echo ""

echo "=================================================="
echo "To run any example, copy the command and execute it"
echo "=================================================="
