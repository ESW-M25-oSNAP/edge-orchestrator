#!/usr/bin/env bash
# QUICK_START_TRAINING.sh - Quick start guide for Thompson Sampler training

cat << 'EOF'
================================================================================
                    THOMPSON SAMPLER TRAINING - QUICK START
================================================================================

This script trains the Thompson Sampler by running prompts across various
CPU/RAM load points and performing feedback updates.

PREREQUISITES:
--------------
1. Android device connected via ADB
2. Thompson binary deployed: /data/local/tmp/thompson
3. llama.cpp setup: /data/local/tmp/cppllama-bundle/llama.cpp/
4. Load generators: loadgen and ramload in llama.cpp directory

STEP 1: VERIFY DEVICE CONNECTION
---------------------------------
Check your device is connected:

    adb devices

Note your device serial (e.g., 60e0c72f)

STEP 2: QUICK TEST (RECOMMENDED FIRST)
---------------------------------------
Run a quick test with fewer load points (~15 minutes):

    cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p
    
    ./train_thompson_sampler.py \
      --device YOUR_DEVICE_SERIAL \
      --cpu-start 10 --cpu-end 50 --cpu-step 20 \
      --ram-start 10 --ram-end 50 --ram-step 20 \
      --output quick_test.csv

This will test:
  - 3 CPU levels: 10%, 30%, 50%
  - 3 RAM levels: 10%, 30%, 50%
  - All prompts from RQ2 (uses RQ1 prompts)
  - Total: 3×3×3 = 27 iterations

STEP 3: MONITOR PROGRESS
-------------------------
Watch the colorized output showing:
  - Current load point (CPU%, RAM%)
  - Prompt being executed
  - Actual metrics (TTFT, TPS, tokens)
  - Feedback success/failure

Output saved to: quick_test.csv

STEP 4: VERIFY RESULTS
-----------------------
After completion:

    # Check results
    wc -l quick_test.csv
    head quick_test.csv
    tail quick_test.csv

STEP 5: FULL TRAINING (OPTIONAL)
---------------------------------
If quick test works, run full training (~10 hours):

    ./train_thompson_sampler.py \
      --device YOUR_DEVICE_SERIAL \
      --output full_training.csv

This covers:
  - 17 CPU levels (1-100% in steps of 6)
  - 17 RAM levels (1-100% in steps of 6)
  - All prompts
  - Total: 17×17×3 = 867 iterations

STEP 6: BACKGROUND TRAINING
----------------------------
For long training runs, use background mode:

    nohup ./train_thompson_sampler.py \
      --device YOUR_DEVICE_SERIAL \
      --output full_training.csv \
      > training_log.txt 2>&1 &
    
    echo $! > training.pid

Monitor progress:
    tail -f training_log.txt

Stop if needed:
    kill $(cat training.pid)

TROUBLESHOOTING:
----------------
Device not found:
    adb devices
    # Update --device parameter

Thompson binary missing:
    adb shell "ls -la /data/local/tmp/thompson"
    # Deploy from build-android/thompson

Load generators missing:
    adb shell "ls -la /data/local/tmp/cppllama-bundle/llama.cpp/loadgen"
    # Deploy loadgen and ramload

Prompt file not found:
    ls tests/RQ2/prompt_list.txt
    # Should be a symlink to RQ1

MORE INFO:
----------
Full documentation: THOMPSON_TRAINING_README.md
Example commands:    ./example_training_runs.sh

================================================================================
                               READY TO START!
================================================================================

Copy one of the commands above and run it!

EOF
