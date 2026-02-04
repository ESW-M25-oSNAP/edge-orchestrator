# How to Run Thompson Training Script

## Date: February 4, 2026

## Quick Start

### 1. Navigate to the directory
```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p
```

### 2. Check device is connected
```bash
adb devices
# Should show: 9688d142    device
```

### 3. Run the training script
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 10 --cpu-end 90 --cpu-step 10 \
  --ram-start 10 --ram-end 90 --ram-step 10 \
  --output thompson_training_full.csv
```

---

## Command Line Arguments

### Required Arguments
None - all have defaults!

### Optional Arguments

| Argument | Default | Description |
|----------|---------|-------------|
| `--device` | `9688d142` | ADB device ID |
| `--prompts` | `tests/RQ2/prompt_list.txt` | Path to prompt file |
| `--output` | `thompson_training_data.csv` | Output CSV filename |
| `--cpu-start` | `1` | Starting CPU load % |
| `--cpu-end` | `100` | Ending CPU load % |
| `--cpu-step` | `6` | CPU load step size |
| `--ram-start` | `1` | Starting RAM load % |
| `--ram-end` | `100` | Ending RAM load % |
| `--ram-step` | `6` | RAM load step size |

---

## Calculating Number of Test Points

### Formula
```
load_points = ((cpu_end - cpu_start) / cpu_step + 1) × ((ram_end - ram_start) / ram_step + 1)
total_iterations = load_points × number_of_prompts
```

### Examples

#### Example 1: Default Settings
```bash
python3 train/train_thompson_sampler.py
```
**Load Points:**
- CPU: 1 to 100, step 6 → (100-1)/6 + 1 = 17.5 ≈ **17 points** (1, 7, 13, 19, 25, 31, 37, 43, 49, 55, 61, 67, 73, 79, 85, 91, 97)
- RAM: 1 to 100, step 6 → (100-1)/6 + 1 = 17.5 ≈ **17 points**
- Load Points: 17 × 17 = **289 load points**
- Prompts: **3 prompts** (from RQ2)
- **Total: 289 × 3 = 867 iterations**

#### Example 2: Small Test (Quick)
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 40 --cpu-end 40 --cpu-step 1 \
  --ram-start 60 --ram-end 60 --ram-step 1 \
  --output test_quick.csv
```
**Calculation:**
- CPU: 40 to 40, step 1 → **1 point**
- RAM: 60 to 60, step 1 → **1 point**
- Load Points: 1 × 1 = **1 load point**
- Prompts: **3 prompts**
- **Total: 1 × 3 = 3 iterations** ⚡ Fast!

#### Example 3: Medium Coverage
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 10 --cpu-end 90 --cpu-step 10 \
  --ram-start 10 --ram-end 90 --ram-step 10 \
  --output training_medium.csv
```
**Calculation:**
- CPU: 10 to 90, step 10 → (90-10)/10 + 1 = **9 points** (10, 20, 30, 40, 50, 60, 70, 80, 90)
- RAM: 10 to 90, step 10 → **9 points**
- Load Points: 9 × 9 = **81 load points**
- Prompts: **3 prompts**
- **Total: 81 × 3 = 243 iterations** 📊 Good coverage

#### Example 4: Fine-Grained (Slow)
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 10 --cpu-end 90 --cpu-step 5 \
  --ram-start 10 --ram-end 90 --ram-step 5 \
  --output training_fine.csv
```
**Calculation:**
- CPU: 10 to 90, step 5 → (90-10)/5 + 1 = **17 points**
- RAM: 10 to 90, step 5 → **17 points**
- Load Points: 17 × 17 = **289 load points**
- Prompts: **3 prompts**
- **Total: 289 × 3 = 867 iterations** 🐌 Comprehensive!

#### Example 5: Match Original host_harness
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 0 --cpu-end 100 --cpu-step 4 \
  --ram-start 0 --ram-end 100 --ram-step 4 \
  --output training_original_pattern.csv
```
**Calculation:**
- CPU: 0 to 100, step 4 → (100-0)/4 + 1 = **26 points**
- RAM: 0 to 100, step 4 → **26 points**
- Load Points: 26 × 26 = **676 load points**
- Prompts: **3 prompts**
- **Total: 676 × 3 = 2,028 iterations** 📈 Very comprehensive!

---

## Execution Time Estimates

### Per Iteration Time
- Load start: 1 second
- CPU measurement: ~0.5 seconds
- RAM measurement: ~0.05 seconds
- Thompson predict: ~0.1 seconds
- SLM inference: **10-30 seconds** (varies by prompt/load)
- Thompson feedback: ~0.1 seconds
- CSV logging: ~0.01 seconds

**Average per iteration: ~15-35 seconds**

### Total Time Estimates

| Iterations | Conservative (35s/iter) | Optimistic (15s/iter) |
|------------|------------------------|-----------------------|
| 3 (quick test) | 1.75 minutes | 0.75 minutes |
| 81 (single CPU/RAM) | 47 minutes | 20 minutes |
| 243 (medium) | 2.4 hours | 1 hour |
| 867 (default) | 8.4 hours | 3.6 hours |
| 2,028 (original) | 19.7 hours | 8.4 hours |

**Note:** Load generators run for entire load point (all 3 prompts), so 1-second startup is amortized.

---

## Recommended Configurations

### 1. Quick Test (Verify Setup)
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 50 --cpu-end 50 --cpu-step 1 \
  --ram-start 60 --ram-end 60 --ram-step 1 \
  --output test_verify.csv
```
- **Iterations:** 3
- **Time:** ~1-2 minutes
- **Use:** Verify script works before long run

### 2. Small Training Run (Development)
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 20 --cpu-end 80 --cpu-step 20 \
  --ram-start 20 --ram-end 80 --ram-step 20 \
  --output training_small.csv
```
- **Load Points:** 4 × 4 = 16
- **Iterations:** 16 × 3 = 48
- **Time:** ~12-28 minutes
- **Use:** Quick training for development/testing

### 3. Medium Training Run (Recommended)
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 10 --cpu-end 90 --cpu-step 10 \
  --ram-start 10 --ram-end 90 --ram-step 10 \
  --output training_medium.csv
```
- **Load Points:** 9 × 9 = 81
- **Iterations:** 81 × 3 = 243
- **Time:** ~1-2.5 hours
- **Use:** Good balance of coverage and time

### 4. Full Training Run (Production)
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 0 --cpu-end 100 --cpu-step 5 \
  --ram-start 0 --ram-end 100 --ram-step 5 \
  --output training_full.csv
```
- **Load Points:** 21 × 21 = 441
- **Iterations:** 441 × 3 = 1,323
- **Time:** ~5.5-12 hours
- **Use:** Comprehensive training for production

---

## Monitoring Progress

### During Execution
The script prints:
```
================================================================================
Load Point 15/81: CPU=50%, RAM=60%
================================================================================
Waiting 1 second for load stabilization...
[INFO] Initial load: CPU=18.2%, RAM=65.3%

--- Iteration 43/243 ---
Prompt 1/3: What is the capital of France?... (max_tokens=100)
[INFO] Current load: CPU=18.5%, RAM=65.8%
[INFO] Training features: CPU=0.500 (target), RAM=0.658 (actual), Prompt=0.062
[INFO] Predicted score: 15.234s
```

### Check Progress
```bash
# Count completed iterations
wc -l training_medium.csv
# Subtract 1 for header

# Watch in real-time
tail -f training_medium.csv
```

---

## Output Files

### CSV Format
```csv
iteration,cpu_load_target,ram_load_target,cpu_load_actual,ram_load_actual,prompt_number,max_tokens,prompt_length,prompt_preview,predicted_score,actual_ttft,actual_tps,tokens,calculated_latency,actual_latency,calc_minus_pred,actual_minus_calc,actual_minus_pred,cpu_norm,ram_norm,prompt_norm,feedback_success
1,40,60,13.2,68.5,1,100,31,"What is the capital of France?",15.234,12.450,2.15,95,56.628,58.123,41.394,1.495,42.889,0.400,0.685,0.062,True
```

### Analysis
```bash
# View summary
head -20 training_medium.csv

# Count successful feedbacks
grep -c "True" training_medium.csv

# Check for errors
grep "False" training_medium.csv

# Average prediction error
# (requires additional processing)
```

---

## Troubleshooting

### Device Not Found
```bash
adb devices
# If not showing, reconnect device or restart adb
adb kill-server
adb start-server
adb devices
```

### Prompt File Not Found
```bash
ls tests/RQ2/prompt_list.txt
# If missing, specify custom prompt file:
--prompts /path/to/your/prompts.txt
```

### Out of Memory
Reduce load points:
```bash
--cpu-step 20 --ram-step 20  # Fewer points
```

### Script Crashes
Check logs and resume with different range:
```bash
# If crashed at Load Point 45/81, resume from next:
--cpu-start 50 --output training_resume.csv
```

---

## Summary Table

| Configuration | CPU Range | RAM Range | Load Points | Iterations | Est. Time |
|---------------|-----------|-----------|-------------|------------|-----------|
| **Quick Test** | 50-50/1 | 60-60/1 | 1 | 3 | 1-2 min |
| **Small** | 20-80/20 | 20-80/20 | 16 | 48 | 12-28 min |
| **Medium** ✅ | 10-90/10 | 10-90/10 | 81 | 243 | 1-2.5 hr |
| **Large** | 10-90/5 | 10-90/5 | 289 | 867 | 3.6-8.4 hr |
| **Full** | 0-100/5 | 0-100/5 | 441 | 1,323 | 5.5-12 hr |
| **Original** | 0-100/4 | 0-100/4 | 676 | 2,028 | 8.4-19.7 hr |

**Recommended:** Start with **Medium** (81 load points, ~1-2.5 hours)

---

## Calculator

To calculate for your own parameters:

```python
cpu_points = (cpu_end - cpu_start) // cpu_step + 1
ram_points = (ram_end - ram_start) // ram_step + 1
load_points = cpu_points * ram_points
total_iterations = load_points * 3  # 3 prompts

print(f"Load Points: {load_points}")
print(f"Total Iterations: {total_iterations}")
print(f"Estimated Time: {total_iterations * 15 / 60:.1f} - {total_iterations * 35 / 60:.1f} minutes")
```

---

## Getting Help

```bash
python3 train/train_thompson_sampler.py --help
```

This shows all available options and their defaults.
