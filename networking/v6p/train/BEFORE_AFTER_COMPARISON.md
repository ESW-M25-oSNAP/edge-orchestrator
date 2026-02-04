# Visual Comparison: Before vs After

## Training Feature Selection

### BEFORE (Used Actuals for Both)
```python
# Normalize features for Thompson Sampler
cpu_norm = cpu_actual / 100.0 if cpu_actual > 0 else cpu_target / 100.0
ram_norm = ram_actual / 100.0 if ram_actual > 0 else ram_target / 100.0
prompt_length = len(prompt)
prompt_norm = min(prompt_length / 500.0, 1.0)
```

**Example:**
- Target: CPU=40%, RAM=60%
- Actual: CPU=13.2%, RAM=68.5%
- **Training features:** cpu_norm=0.132 (actual), ram_norm=0.685 (actual)

❌ **Problem:** CPU feature (0.132) very different from target (0.40)
❌ **Issue:** Inconsistent with initialization data which used targets


### AFTER (Hybrid: Target CPU + Actual RAM)
```python
# Normalize features for Thompson Sampler
# Use TARGET CPU (for consistency with original data collection)
# Use ACTUAL RAM (more accurate representation)
cpu_norm = cpu_target / 100.0
ram_norm = ram_actual / 100.0 if ram_actual > 0 else ram_target / 100.0
prompt_length = len(prompt)
prompt_norm = min(prompt_length / 500.0, 1.0)

log_info(f"Training features: CPU={cpu_norm:.3f} (target), RAM={ram_norm:.3f} (actual), Prompt={prompt_norm:.3f}")
```

**Example:**
- Target: CPU=40%, RAM=60%
- Actual: CPU=13.2%, RAM=68.5%
- **Training features:** cpu_norm=0.400 (target), ram_norm=0.685 (actual)

✅ **Solution:** CPU feature (0.400) matches target, consistent with init data
✅ **Benefit:** RAM feature (0.685) more accurate than target (0.600)

---

## Console Output Comparison

### BEFORE
```
[INFO] Current load: CPU=13.2%, RAM=68.5%
[INFO] Predicted score: 15.234s
```

### AFTER
```
[INFO] Current load: CPU=13.2%, RAM=68.5%
[INFO] Training features: CPU=0.400 (target), RAM=0.685 (actual), Prompt=0.120
[INFO] Predicted score: 15.234s
```

**New line clearly shows which values are used for training!**

---

## Feature Distribution Comparison

### Scenario: Target CPU=40%, varying actual CPU

| Actual CPU | Before (cpu_norm) | After (cpu_norm) | Match Init? |
|------------|-------------------|------------------|-------------|
| 10.5%      | 0.105            | 0.400           | ✅ Yes      |
| 13.2%      | 0.132            | 0.400           | ✅ Yes      |
| 25.7%      | 0.257            | 0.400           | ✅ Yes      |
| 35.4%      | 0.354            | 0.400           | ✅ Yes      |

**Before:** Wide variation (0.105 to 0.354) - inconsistent with init data
**After:** Constant (0.400) - matches initialization data exactly!

### Scenario: Target RAM=60%, varying actual RAM

| Actual RAM | Before (ram_norm) | After (ram_norm) | More Accurate? |
|------------|-------------------|------------------|----------------|
| 58.2%      | 0.582            | 0.582           | ✅ Yes         |
| 65.3%      | 0.653            | 0.653           | ✅ Yes         |
| 72.1%      | 0.721            | 0.721           | ✅ Yes         |
| 78.9%      | 0.789            | 0.789           | ✅ Yes         |

**Before:** Used actuals (good)
**After:** Still uses actuals (maintained accuracy!)

---

## Thompson Sampler Input/Output

### BEFORE
```python
# Prediction
predicted_score = thompson_predict(device, 0.132, 0.685, 0.120, 150)
#                                          ↑      ↑
#                                      actual  actual

# Feedback
thompson_feedback(device, 0.132, 0.685, 0.120, ttft, tps)
#                         ↑      ↑
#                     actual  actual
```

### AFTER
```python
# Prediction
predicted_score = thompson_predict(device, 0.400, 0.685, 0.120, 150)
#                                          ↑      ↑
#                                      target  actual

# Feedback
thompson_feedback(device, 0.400, 0.685, 0.120, ttft, tps)
#                         ↑      ↑
#                     target  actual
```

---

## CSV Output (No Change)

Both versions log the same CSV data:

```csv
iteration,cpu_load_target,ram_load_target,cpu_load_actual,ram_load_actual,...
1,40,60,13.2,68.5,...
```

**The difference is WHICH values are used for training:**
- **Before:** Used columns 4-5 (cpu_actual, ram_actual) for both
- **After:** Uses column 2 (cpu_target) and column 5 (ram_actual)

---

## Why This Matters: Initialization Data Consistency

### Original Initialization Data (final2.csv, jan2026)

```csv
cpu_load,ram_load,ram_kb,tokens,prompt_length,ttft_sec,stream_speed_tps
40,60,4050344,90,124,25.067,2.017
```

**These are TARGET values (not actuals)!**

Thompson initialization matrices learned:
```
features = [1.0, 0.40, 0.60, 0.248]  ← CPU=0.40 (target), RAM=0.60 (target)
```

### BEFORE (Inconsistent)
```python
features = [1.0, 0.132, 0.685, 0.120]  ← CPU=0.132 (actual), RAM=0.685 (actual)
```
❌ **Mismatch:** CPU feature very different from initialization!

### AFTER (Consistent)
```python
features = [1.0, 0.400, 0.685, 0.120]  ← CPU=0.400 (target), RAM=0.685 (actual)
```
✅ **Match:** CPU feature consistent with initialization!
✅ **Improvement:** RAM feature more accurate than initialization!

---

## Load Generator Behavior (Unchanged)

Both versions use the same load generation:

```python
loadgen_proc, ramload_proc = start_load(device, cpu_target, ram_target)
#                                               ↑           ↑
#                                           target      target
```

**No change to how system load is set - only which values are used for training!**

---

## Summary Table

| Aspect | Before | After | Better? |
|--------|--------|-------|---------|
| **CPU Training Feature** | Actual (e.g., 0.132) | Target (e.g., 0.400) | ✅ More consistent |
| **RAM Training Feature** | Actual (e.g., 0.685) | Actual (e.g., 0.685) | ✅ Still accurate |
| **Init Data Match (CPU)** | ❌ Poor (13% vs 40%) | ✅ Perfect (40% vs 40%) | ✅ Much better |
| **Init Data Match (RAM)** | ~Good (69% vs 60%) | ~Good (69% vs 60%) | ✅ Same |
| **Load Generation** | Uses targets | Uses targets | ✅ Same |
| **CSV Logging** | Logs both | Logs both | ✅ Same |
| **Console Clarity** | No indication | Shows "(target)" "(actual)" | ✅ Much clearer |

---

## Bottom Line

### Before
- ❌ CPU features inconsistent with initialization (0.13 vs 0.40)
- ✅ RAM features accurate
- ❌ No clarity on which values used

### After
- ✅ CPU features consistent with initialization (0.40 vs 0.40)
- ✅ RAM features accurate
- ✅ Clear logging of which values used

**Result:** Best of both worlds! 🎯
