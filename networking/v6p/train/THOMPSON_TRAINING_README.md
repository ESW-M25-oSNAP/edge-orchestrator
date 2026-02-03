# Thompson Sampler Training Guide

## Overview

`train_thompson_sampler.py` is a comprehensive training script that systematically trains the Thompson Sampler algorithm across different CPU and RAM load points. It:

1. **Iterates through CPU/RAM load combinations** - Uses `loadgen` and `ramload` to simulate various system states
2. **Runs prompts at each load point** - Executes prompts from the RQ2 folder
3. **Collects actual latency metrics** - Measures TTFT (Time to First Token) and TPS (Tokens Per Second)
4. **Performs feedback loop** - Updates Thompson Sampler knowledge matrices with actual performance data

## Prerequisites

### On Android Device

1. **Thompson Sampler Binary**: `/data/local/tmp/thompson`
2. **llama.cpp Setup**: `/data/local/tmp/cppllama-bundle/llama.cpp/`
   - `llama-cli` binary
   - Model: `models/llama-3.2-3b-instruct-q4_k_m.gguf`
3. **Load Generators**:
   - `loadgen` - CPU load generator
   - `ramload` - RAM load generator
4. **ADB Access**: Device connected via adb

### On Laptop

- Python 3.6+
- ADB tools
- Connected to target Android device

## Usage

### Basic Usage

```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p
./train_thompson_sampler.py
```

This will use default settings:
- Device: `60e0c72f` (change if your device serial is different)
- Prompts: `tests/RQ2/prompt_list.txt`
- CPU range: 1-100% in steps of 6%
- RAM range: 1-100% in steps of 6%
- Output: `thompson_training_data.csv`

### Advanced Options

```bash
./train_thompson_sampler.py \
  --device <DEVICE_SERIAL> \
  --prompts <PATH_TO_PROMPTS> \
  --output <OUTPUT_CSV> \
  --cpu-start 10 \
  --cpu-end 90 \
  --cpu-step 10 \
  --ram-start 10 \
  --ram-end 90 \
  --ram-step 10
```

### Parameters

| Parameter | Default | Description |
|-----------|---------|-------------|
| `--device` | `60e0c72f` | Android device serial ID |
| `--prompts` | `tests/RQ2/prompt_list.txt` | Path to prompt list file |
| `--output` | `thompson_training_data.csv` | Output CSV file path |
| `--cpu-start` | `1` | Starting CPU load percentage |
| `--cpu-end` | `100` | Ending CPU load percentage |
| `--cpu-step` | `6` | CPU load step size |
| `--ram-start` | `1` | Starting RAM load percentage |
| `--ram-end` | `100` | Ending RAM load percentage |
| `--ram-step` | `6` | RAM load step size |

### Example: Quick Test Run

For faster testing with fewer load points:

```bash
./train_thompson_sampler.py \
  --cpu-start 10 \
  --cpu-end 50 \
  --cpu-step 20 \
  --ram-start 10 \
  --ram-end 50 \
  --ram-step 20
```

This will test 3 CPU levels (10%, 30%, 50%) × 3 RAM levels (10%, 30%, 50%) = 9 load combinations.

## How It Works

### 1. Load Point Iteration

For each combination of CPU and RAM load:

```python
for cpu_target in range(1, 101, 6):    # 1%, 7%, 13%, ..., 97%
    for ram_target in range(1, 101, 6):  # 1%, 7%, 13%, ..., 97%
        # Start load generators
        # Process all prompts
        # Stop load generators
```

### 2. At Each Load Point

For each prompt:

```
1. Start loadgen(cpu_target, 8) and ramload(ram_target, 8)
2. Wait 3 seconds for load stabilization
3. Measure actual CPU/RAM load
4. Run llama-cli with prompt
5. Parse performance metrics (TTFT, TPS, tokens)
6. Normalize features: cpu_norm, ram_norm, prompt_norm
7. Call Thompson Sampler feedback:
   thompson train <cpu_norm> <ram_norm> <prompt_norm> <ttft> <tps>
8. Log results to CSV
```

### 3. Thompson Sampler Feedback

The Thompson binary is called with:

```bash
adb shell "export LD_LIBRARY_PATH=/data/local/tmp:$LD_LIBRARY_PATH && \
  /data/local/tmp/thompson train <cpu_norm> <ram_norm> <prompt_norm> <actual_ttft> <actual_speed>"
```

This updates the internal knowledge matrices on the device, enabling better predictions in future orchestration decisions.

## Output Format

The script generates a CSV file with the following columns:

| Column | Description |
|--------|-------------|
| `iteration` | Sequential iteration number |
| `cpu_load_target` | Target CPU load percentage |
| `ram_load_target` | Target RAM load percentage |
| `cpu_load_actual` | Actual measured CPU load |
| `ram_load_actual` | Actual measured RAM load |
| `prompt_number` | Prompt index (1-N) |
| `prompt_length` | Length of prompt in characters |
| `prompt_preview` | First 50 characters of prompt |
| `tokens` | Number of tokens generated |
| `ttft_sec` | Time to First Token in seconds |
| `stream_speed_tps` | Streaming speed (tokens per second) |
| `cpu_norm` | Normalized CPU load (0-1) |
| `ram_norm` | Normalized RAM load (0-1) |
| `prompt_norm` | Normalized prompt length (0-1) |
| `feedback_success` | Whether feedback was successful (Yes/No) |

## Expected Duration

With default settings:
- CPU levels: 17 (1, 7, 13, ..., 97)
- RAM levels: 17 (1, 7, 13, ..., 97)
- Prompts: ~3-5 (from RQ2)
- **Total iterations**: 17 × 17 × 3 = **867 iterations**

Assuming:
- ~30-60 seconds per prompt execution
- ~3 seconds for load stabilization per load point

**Estimated time**: 7-14 hours

### Recommendations

For initial testing:
```bash
# Quick test: ~15 minutes
./train_thompson_sampler.py --cpu-step 25 --ram-step 25

# Medium test: ~2 hours
./train_thompson_sampler.py --cpu-step 15 --ram-step 15

# Full training: ~10 hours (default)
./train_thompson_sampler.py
```

## Monitoring Progress

The script provides colorized output:
- 🔵 **[INFO]** - General information
- 🟢 **[SUCCESS]** - Successful operations
- 🟡 **[WARNING]** - Non-critical issues
- 🔴 **[ERROR]** - Critical errors

Example output:
```
================================================================================
Load Point: CPU=25%, RAM=43%
================================================================================

[INFO] Starting load generators: CPU=25%, RAM=43%
[INFO] Waiting 3s for load stabilization...

--- Iteration 123/867 ---
Prompt 2/3: Act as a Senior HR Compensation & Benefits Consultant...

[INFO] Actual load: CPU=27.3%, RAM=45.1%
[INFO] Running SLM on device...
[SUCCESS] SLM executed successfully in 45.23s
[INFO]   TTFT (final): 2.345 sec
[INFO]   Stream speed: 18.42 tokens/sec
[INFO]   Tokens generated: 156
[SUCCESS] Thompson feedback successful (TTFT=2.345s, TPS=18.42)
[SUCCESS] ✓ Logged iteration 123
```

## Troubleshooting

### Device Not Found

```bash
# Check connected devices
adb devices

# Update device serial in command
./train_thompson_sampler.py --device <YOUR_DEVICE_SERIAL>
```

### Thompson Binary Not Found

```bash
# Verify thompson binary exists on device
adb shell "ls -la /data/local/tmp/thompson"

# If missing, deploy it
cd build_system
./build_android.sh
adb push build-android/thompson /data/local/tmp/
adb shell chmod +x /data/local/tmp/thompson
```

### Load Generators Not Working

```bash
# Check if loadgen/ramload exist
adb shell "ls -la /data/local/tmp/cppllama-bundle/llama.cpp/loadgen"
adb shell "ls -la /data/local/tmp/cppllama-bundle/llama.cpp/ramload"

# If missing, deploy them
adb push /path/to/loadgen /data/local/tmp/cppllama-bundle/llama.cpp/
adb push /path/to/ramload /data/local/tmp/cppllama-bundle/llama.cpp/
adb shell chmod +x /data/local/tmp/cppllama-bundle/llama.cpp/loadgen
adb shell chmod +x /data/local/tmp/cppllama-bundle/llama.cpp/ramload
```

### SLM Execution Timeout

If prompts are timing out (>300s), consider:
1. Reducing number of tokens generated
2. Using a smaller model
3. Increasing timeout in the script (line ~230)

### Prompt File Not Found

```bash
# Verify prompt file exists
ls -la tests/RQ2/prompt_list.txt

# Or use RQ1 prompts
./train_thompson_sampler.py --prompts tests/RQ1/prompt_list.txt
```

## Post-Training

After training completes:

1. **Verify Results**:
   ```bash
   # Check output file
   cat thompson_training_data.csv | wc -l
   
   # View summary statistics
   python3 -c "
   import pandas as pd
   df = pd.read_csv('thompson_training_data.csv')
   print(df.describe())
   print(f'\nFeedback success rate: {(df.feedback_success == \"Yes\").sum() / len(df) * 100:.1f}%')
   "
   ```

2. **Backup Trained Matrices**:
   ```bash
   # Pull trained matrices from device
   adb pull /data/local/tmp/thompson_state.dat ./backup/
   ```

3. **Test Orchestration**:
   ```bash
   # Test that trained Thompson Sampler makes better predictions
   cd build_system
   ./build-tools/trigger_orchestrator 0 "Test prompt after training"
   ```

## Integration with RQ2

This script is designed to work with RQ2 (Research Question 2) experiments:

```bash
# Use RQ2 prompts for training
./train_thompson_sampler.py --prompts tests/RQ2/prompt_list.txt

# After training, run RQ2 experiments
cd tests/RQ2
./main.sh
```

The trained Thompson Sampler will now have learned from the diverse load conditions and can make more accurate latency predictions during orchestration.

## Notes

- **Non-Destructive**: Training updates matrices incrementally; previous training is preserved
- **Device-Specific**: Training is device-specific; repeat for each device in your mesh
- **Interruptible**: You can stop (Ctrl+C) and resume; CSV tracks progress
- **Reproducible**: Same prompts + load points = reproducible training data

## Citation

Based on `host_harness_final.py` pattern from data_collection/ folder, adapted for Thompson Sampler feedback loop in v6p mesh networking system.
