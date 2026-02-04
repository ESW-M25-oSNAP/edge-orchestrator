# Training Methodology: Hybrid CPU/RAM Approach

## Date: February 4, 2026

## Overview

Modified `train_thompson_sampler.py` to use a **hybrid approach** for Thompson Sampler training:
- **TARGET CPU load** for Thompson features
- **ACTUAL RAM load** for Thompson features

---

## Rationale

### Why Use TARGET CPU?

1. **Consistency with Initialization Data**
   - Original data collection (final2.csv, jan2026 datasets) used TARGET CPU values
   - Thompson initialization matrices were trained on TARGET CPU values
   - Using targets maintains consistency with existing training data

2. **Load Generator Limitations**
   - CPU load generators are imperfect (often achieve 30-50% of target)
   - Example: Target 40% → Actual 13-15%
   - Using actuals would create significant distribution mismatch with initialization

3. **Historical Precedent**
   - Original `host_harness_final.py` only logged target values (n1, n2)
   - No actual CPU measurement in original methodology

### Why Use ACTUAL RAM?

1. **Better Accuracy**
   - RAM load generators are MORE accurate than CPU generators
   - Example: Target 60% → Actual 65-75% (close match)
   - Typical error: ±10-15% (acceptable)

2. **More Predictable**
   - Memory allocation is deterministic
   - Less affected by system scheduler and background processes
   - More stable measurements

3. **Improved Model Quality**
   - Actual RAM better represents true system state during inference
   - RAM usage directly impacts available memory for model execution
   - More meaningful feature for performance prediction

---

## Implementation Details

### Code Changes

**Before (Used actual for both):**
```python
cpu_norm = cpu_actual / 100.0 if cpu_actual > 0 else cpu_target / 100.0
ram_norm = ram_actual / 100.0 if ram_actual > 0 else ram_target / 100.0
```

**After (Hybrid approach):**
```python
# Use TARGET CPU (for consistency with original data collection)
# Use ACTUAL RAM (more accurate representation)
cpu_norm = cpu_target / 100.0
ram_norm = ram_actual / 100.0 if ram_actual > 0 else ram_target / 100.0

log_info(f"Training features: CPU={cpu_norm:.3f} (target), RAM={ram_norm:.3f} (actual), Prompt={prompt_norm:.3f}")
```

### Feature Vector for Thompson Sampler

**Thompson Prediction:**
```python
predicted_score = thompson_predict(device, cpu_norm, ram_norm, prompt_norm, max_tokens)
# Where:
# cpu_norm = cpu_target / 100.0          ← TARGET
# ram_norm = ram_actual / 100.0          ← ACTUAL
# prompt_norm = min(prompt_len / 500, 1.0)
```

**Thompson Feedback:**
```python
thompson_feedback(device, cpu_norm, ram_norm, prompt_norm, actual_ttft, actual_tps)
# Same normalized features used for both prediction and feedback
```

---

## CSV Output

The CSV still logs BOTH target and actual values for reference:

```csv
iteration, cpu_load_target, ram_load_target, cpu_load_actual, ram_load_actual, ...
1,         40,              60,              13.2,             68.5,            ...
```

But Thompson training uses:
- `cpu_norm = 40 / 100.0 = 0.40` (target)
- `ram_norm = 68.5 / 100.0 = 0.685` (actual)

---

## Console Output

### New Log Message

```
[INFO] Current load: CPU=13.2%, RAM=68.5%
[INFO] Training features: CPU=0.400 (target), RAM=0.685 (actual), Prompt=0.120
```

This makes it clear which values are being used for training.

---

## Comparison with Alternatives

### Option A: Both Targets (Original Methodology)
```python
cpu_norm = cpu_target / 100.0
ram_norm = ram_target / 100.0
```
✅ Fully consistent with initialization data  
❌ Ignores actual system state  
❌ RAM accuracy wasted  

### Option B: Both Actuals
```python
cpu_norm = cpu_actual / 100.0
ram_norm = ram_actual / 100.0
```
✅ Most accurate representation of reality  
❌ Inconsistent with CPU initialization data  
❌ CPU load generator inaccuracy affects training  

### Option C: Hybrid (CHOSEN)
```python
cpu_norm = cpu_target / 100.0      # Target
ram_norm = ram_actual / 100.0      # Actual
```
✅ Consistent with CPU initialization data  
✅ Leverages accurate RAM measurements  
✅ Best compromise between consistency and accuracy  

---

## Expected Impact

### 1. CPU Features
- Distribution matches initialization data
- No bias from load generator inaccuracy
- Thompson model sees familiar CPU feature ranges

### 2. RAM Features
- More accurate than targets
- Better correlation with actual performance
- Model learns from real memory conditions

### 3. Prediction Quality
- Should improve over time as model learns:
  - Target CPU → performance relationships (consistent with init)
  - Actual RAM → performance relationships (more accurate)

---

## Validation

### How to Verify This Works

1. **Check Console Logs**
   ```
   Target Load: CPU=40%, RAM=60%
   Actual Load: CPU=13.2%, RAM=68.5%
   Training features: CPU=0.400 (target), RAM=0.685 (actual), Prompt=0.120
   ```
   - CPU feature (0.400) matches target (40%)
   - RAM feature (0.685) matches actual (68.5%)

2. **Check CSV Output**
   - `cpu_load_target` = 40
   - `cpu_load_actual` = 13.2
   - `ram_load_target` = 60
   - `ram_load_actual` = 68.5
   - Both logged but only target CPU / actual RAM used for training

3. **Monitor Prediction Accuracy**
   - Track `calc_minus_pred`, `actual_minus_pred` errors over iterations
   - Should decrease as Thompson learns correct relationships

---

## Future Considerations

### If CPU Load Generators Improve
If future hardware or load generator improvements achieve better CPU accuracy (e.g., within 10%), consider:
1. Re-collecting initialization data with actual CPU measurements
2. Retraining initialization matrices
3. Switching to actual CPU for training (Option B)

### If RAM Load Generators Degrade
If RAM accuracy becomes poor (e.g., >30% error), consider:
1. Switching to target RAM (Option A)
2. Investigating RAM load generator issues

---

## Testing

### Quick Test Run

```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p

# Small test with one load point
python3 train/train_thompson_sampler.py \
  --cpu-start 40 --cpu-end 40 --cpu-step 1 \
  --ram-start 60 --ram-end 60 --ram-step 1 \
  --output test_hybrid.csv

# Check the log output
grep "Training features" output.log

# Expected: CPU=0.400 (target), RAM=0.6xx (actual, varies)
```

### Verify CSV

```bash
head -2 test_hybrid.csv
```

Expected output:
```csv
iteration,cpu_load_target,ram_load_target,cpu_load_actual,ram_load_actual,...
1,40,60,13.2,68.5,...
```

Where:
- Thompson used: cpu_norm=0.40 (from target), ram_norm=0.685 (from actual)

---

## Documentation Updates

### Files Modified
1. `/networking/v6p/train/train_thompson_sampler.py`
   - Line ~12-20: Added methodology documentation in docstring
   - Line ~565-575: Changed CPU to use target, RAM to use actual
   - Added log message showing which values are used

### New Documentation
1. `HYBRID_TRAINING_METHODOLOGY.md` (this file)
   - Explains rationale
   - Documents implementation
   - Provides validation steps

---

## Summary

✅ **CPU Features**: Use TARGET (consistent with initialization)  
✅ **RAM Features**: Use ACTUAL (more accurate)  
✅ **Load Generation**: Both use targets (unchanged)  
✅ **CSV Logging**: Logs both targets and actuals (complete visibility)  
✅ **Console Output**: Clearly indicates which values are used  

This hybrid approach provides the **best balance** between:
- Historical consistency (CPU targets)
- Measurement accuracy (RAM actuals)
- Practical performance (leveraging what works)

🎯 **Result**: Thompson Sampler gets the best of both worlds!
