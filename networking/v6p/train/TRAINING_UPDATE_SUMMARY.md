# Training Script Update: Hybrid CPU/RAM Approach

## Date: February 4, 2026

## Summary of Changes

Modified `train_thompson_sampler.py` to use **TARGET CPU** but **ACTUAL RAM** for Thompson Sampler training.

---

## What Changed

### 1. Feature Normalization (Lines ~571-579)

**Before:**
```python
cpu_norm = cpu_actual / 100.0 if cpu_actual > 0 else cpu_target / 100.0
ram_norm = ram_actual / 100.0 if ram_actual > 0 else ram_target / 100.0
```

**After:**
```python
# Use TARGET CPU (for consistency with original data collection)
# Use ACTUAL RAM (more accurate representation)
cpu_norm = cpu_target / 100.0
ram_norm = ram_actual / 100.0 if ram_actual > 0 else ram_target / 100.0

log_info(f"Training features: CPU={cpu_norm:.3f} (target), RAM={ram_norm:.3f} (actual), Prompt={prompt_norm:.3f}")
```

### 2. Script Documentation (Lines ~1-16)

Added explanation in docstring:
```python
TRAINING METHODOLOGY (Updated Feb 2026):
- Uses TARGET CPU load for Thompson features (consistent with initialization data)
- Uses ACTUAL RAM load for Thompson features (more accurate representation)
- Both load generators use target values to set system load
- This hybrid approach balances consistency with accuracy
```

---

## Rationale

### Why TARGET CPU?
- Original initialization data used target CPU values
- CPU load generators are imperfect (40% target → 13% actual)
- Maintains consistency with 2804+4651 training observations

### Why ACTUAL RAM?
- RAM load generators are more accurate (60% target → 65-75% actual)
- RAM usage directly affects model performance
- Better correlation with inference latency

---

## Example Output

### Console Log
```
[INFO] Current load: CPU=13.2%, RAM=68.5%
[INFO] Training features: CPU=0.400 (target), RAM=0.685 (actual), Prompt=0.120
```

### CSV Output
```csv
iteration,cpu_load_target,ram_load_target,cpu_load_actual,ram_load_actual,...
1,40,60,13.2,68.5,...
```

**Thompson uses:** cpu_norm=0.40 (target), ram_norm=0.685 (actual)

---

## Load Generation (Unchanged)

Load generators still use **targets** for both:
```python
loadgen_proc, ramload_proc = start_load(device, cpu_target, ram_target)
# Both use target values
```

---

## Benefits

✅ **Consistency**: CPU features match initialization data  
✅ **Accuracy**: RAM features reflect real system state  
✅ **Practical**: Leverages strengths of each load generator  
✅ **Visibility**: CSV logs both targets and actuals for analysis  

---

## Testing

```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p

# Test run
python3 train/train_thompson_sampler.py \
  --cpu-start 40 --cpu-end 40 --cpu-step 1 \
  --ram-start 60 --ram-end 60 --ram-step 1 \
  --output test_hybrid.csv

# Verify log shows correct methodology
grep "Training features" output.log
# Expected: CPU=0.400 (target), RAM=0.6xx (actual)
```

---

## Files Modified

1. ✅ `/networking/v6p/train/train_thompson_sampler.py`
   - Updated feature normalization (lines ~571-579)
   - Added methodology documentation (lines ~12-16)
   - Added training features log message

2. ✅ `/networking/v6p/train/HYBRID_TRAINING_METHODOLOGY.md`
   - Comprehensive documentation
   - Rationale and comparison with alternatives
   - Validation steps

3. ✅ `/networking/v6p/train/TRAINING_UPDATE_SUMMARY.md` (this file)
   - Quick reference

---

## Next Steps

1. **Test the changes**
   ```bash
   python3 train/train_thompson_sampler.py --cpu-start 40 --cpu-end 40 --cpu-step 1 \
     --ram-start 60 --ram-end 60 --ram-step 1 --output test.csv
   ```

2. **Check console output**
   - Look for "Training features: CPU=0.400 (target), RAM=0.xxx (actual)"

3. **Verify CSV**
   - Both targets and actuals logged
   - Training uses target CPU, actual RAM

4. **Full training run**
   ```bash
   python3 train/train_thompson_sampler.py \
     --cpu-start 10 --cpu-end 90 --cpu-step 10 \
     --ram-start 10 --ram-end 90 --ram-step 10 \
     --output thompson_hybrid_training.csv
   ```

---

## Summary

🎯 **KEY CHANGE**: Training now uses **TARGET CPU** + **ACTUAL RAM**

This hybrid approach provides the best balance between:
- Historical consistency (CPU)
- Measurement accuracy (RAM)  
- Practical effectiveness (leveraging what works)

The Thompson Sampler will learn relationships that are:
- Consistent with initialization for CPU
- More accurate for RAM
- Better at predicting real-world performance
