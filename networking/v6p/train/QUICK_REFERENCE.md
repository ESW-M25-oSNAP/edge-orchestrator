# Quick Reference: Test Points Calculator

## Formula
```
cpu_points = (cpu_end - cpu_start) / cpu_step + 1
ram_points = (ram_end - ram_start) / ram_step + 1
load_points = cpu_points × ram_points
total_iterations = load_points × 3 prompts
```

---

## Common Configurations

### 1. Quick Test ⚡
```bash
--cpu-start 50 --cpu-end 50 --cpu-step 1 \
--ram-start 60 --ram-end 60 --ram-step 1
```
**Result:** 1 × 1 = **1 load point** → **3 iterations** (~1-2 min)

---

### 2. Small Training 📊
```bash
--cpu-start 20 --cpu-end 80 --cpu-step 20 \
--ram-start 20 --ram-end 80 --ram-step 20
```
**Calculation:**
- CPU: (80-20)/20 + 1 = 4 points
- RAM: (80-20)/20 + 1 = 4 points
- Load: 4 × 4 = **16 load points**
- **Total: 16 × 3 = 48 iterations** (~12-28 min)

---

### 3. Medium Training ✅ (RECOMMENDED)
```bash
--cpu-start 10 --cpu-end 90 --cpu-step 10 \
--ram-start 10 --ram-end 90 --ram-step 10
```
**Calculation:**
- CPU: (90-10)/10 + 1 = 9 points
- RAM: (90-10)/10 + 1 = 9 points
- Load: 9 × 9 = **81 load points**
- **Total: 81 × 3 = 243 iterations** (~1-2.5 hours)

---

### 4. Large Training 📈
```bash
--cpu-start 10 --cpu-end 90 --cpu-step 5 \
--ram-start 10 --ram-end 90 --ram-step 5
```
**Calculation:**
- CPU: (90-10)/5 + 1 = 17 points
- RAM: (90-10)/5 + 1 = 17 points
- Load: 17 × 17 = **289 load points**
- **Total: 289 × 3 = 867 iterations** (~3.6-8.4 hours)

---

### 5. Full Training 🎯
```bash
--cpu-start 0 --cpu-end 100 --cpu-step 5 \
--ram-start 0 --ram-end 100 --ram-step 5
```
**Calculation:**
- CPU: (100-0)/5 + 1 = 21 points
- RAM: (100-0)/5 + 1 = 21 points
- Load: 21 × 21 = **441 load points**
- **Total: 441 × 3 = 1,323 iterations** (~5.5-12 hours)

---

### 6. Original Pattern (host_harness match)
```bash
--cpu-start 0 --cpu-end 100 --cpu-step 4 \
--ram-start 0 --ram-end 100 --ram-step 4
```
**Calculation:**
- CPU: (100-0)/4 + 1 = 26 points
- RAM: (100-0)/4 + 1 = 26 points
- Load: 26 × 26 = **676 load points**
- **Total: 676 × 3 = 2,028 iterations** (~8.4-19.7 hours)

---

## Default Settings

If you run with NO arguments:
```bash
python3 train/train_thompson_sampler.py
```

Uses:
- CPU: 1 to 100, step 6 → ~17 points
- RAM: 1 to 100, step 6 → ~17 points
- Load: 17 × 17 = **~289 load points**
- **Total: ~289 × 3 = ~867 iterations** (~3.6-8.4 hours)

---

## Time Estimates

| Load Points | Iterations | Min Time | Max Time |
|-------------|------------|----------|----------|
| 1 | 3 | 0.75 min | 1.75 min |
| 16 | 48 | 12 min | 28 min |
| 81 | 243 | 61 min | 142 min |
| 289 | 867 | 217 min | 505 min |
| 441 | 1,323 | 331 min | 771 min |
| 676 | 2,028 | 507 min | 1,183 min |

**Assumptions:**
- Min: 15 seconds/iteration (fast inference)
- Max: 35 seconds/iteration (slow inference)
- Actual time depends on device performance and load

---

## Command Template

```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p

python3 train/train_thompson_sampler.py \
  --cpu-start <START> --cpu-end <END> --cpu-step <STEP> \
  --ram-start <START> --ram-end <END> --ram-step <STEP> \
  --output <FILENAME>.csv
```

Replace `<START>`, `<END>`, `<STEP>` with your values.

---

## Quick Calculator (Python)

```python
# Your parameters
cpu_start, cpu_end, cpu_step = 10, 90, 10
ram_start, ram_end, ram_step = 10, 90, 10

# Calculate
cpu_points = (cpu_end - cpu_start) // cpu_step + 1
ram_points = (ram_end - ram_start) // ram_step + 1
load_points = cpu_points * ram_points
iterations = load_points * 3

# Display
print(f"CPU Points: {cpu_points}")
print(f"RAM Points: {ram_points}")
print(f"Load Points: {load_points}")
print(f"Total Iterations: {iterations}")
print(f"Time: {iterations*15/60:.0f}-{iterations*35/60:.0f} minutes")
```

---

## Recommended Starting Point

For first-time users:
```bash
python3 train/train_thompson_sampler.py \
  --cpu-start 10 --cpu-end 90 --cpu-step 10 \
  --ram-start 10 --ram-end 90 --ram-step 10 \
  --output my_first_training.csv
```

✅ **81 load points, 243 iterations, ~1-2.5 hours**
✅ Good coverage without excessive time
✅ Covers most interesting load ranges

---

## Monitor Progress

```bash
# In another terminal, watch progress
watch -n 5 'wc -l my_first_training.csv'

# Or tail the file
tail -f my_first_training.csv
```

---

## Example Output During Run

```
================================================================================
Thompson Sampler Training Script (with Score Validation)
================================================================================
Device: 9688d142
Prompts: 3 from tests/RQ2/prompt_list.txt
CPU Load Range: 10-90% (step 10)
RAM Load Range: 10-90% (step 10)
Output: training_medium.csv
================================================================================

[INFO] Loaded 3 prompts
[INFO] Randomized 81 load points for training

================================================================================
Load Point 1/81: CPU=60%, RAM=30%
================================================================================
Waiting 1 second for load stabilization...
[INFO] Initial load: CPU=22.4%, RAM=35.2%

--- Iteration 1/243 ---
Prompt 1/3: What is the capital of France?... (max_tokens=100)
[INFO] Current load: CPU=22.8%, RAM=35.5%
[INFO] Training features: CPU=0.600 (target), RAM=0.355 (actual), Prompt=0.062
[INFO] Predicted score: 15.234s
```

This shows:
- Currently at Load Point 1 of 81
- Currently at Iteration 1 of 243 total
- CPU target = 60% (used for training)
- RAM actual = 35.5% (used for training)
