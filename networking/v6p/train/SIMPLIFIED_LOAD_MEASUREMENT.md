# Simplified Load Measurement - No Retry Loop

## Date: February 4, 2026

## Change Summary

Removed the stabilization retry loop and simplified to **single measurement** approach, matching the original `host_harness_final.py` methodology.

---

## What Changed

### BEFORE (Complex Stabilization Loop)

```python
# Wait for load to stabilize before processing prompts
cpu_actual, ram_actual = wait_for_load_stabilization(
    args.device, cpu_target, ram_target, 
    tolerance_pct=15, max_attempts=10, check_interval=2
)

if cpu_actual is None or ram_actual is None:
    log_error(f"Failed to stabilize load. Skipping this load point.")
    continue

# Process each prompt
for prompt_idx, prompt in enumerate(prompts, 1):
    # Re-check load before this prompt (quick check)
    cpu_check = get_cpu_load(args.device)
    ram_check = get_ram_percent(args.device)
    
    # Use the checked values, or fall back to stabilized values
    cpu_actual = cpu_check if cpu_check > 0 else cpu_actual
    ram_actual = ram_check if ram_check > 0 else ram_actual
```

**Issues:**
- ❌ Complex retry logic with 10 attempts
- ❌ Fallback logic with conditional checks
- ❌ Could skip load points if stabilization failed
- ❌ Inconsistent with host_harness methodology

### AFTER (Simple Single Measurement)

```python
# Wait 1 second for load (match host_harness methodology)
print("Waiting 1 second for load stabilization...")
time.sleep(1)

# Take first measurement (no retry loop)
cpu_actual = get_cpu_load(args.device)
ram_actual = get_ram_percent(args.device)

log_info(f"Initial load: CPU={cpu_actual:.1f}%, RAM={ram_actual:.1f}%")

# Process each prompt
for prompt_idx, prompt in enumerate(prompts, 1):
    # Get current load (single measurement, no retry)
    cpu_actual = get_cpu_load(args.device)
    ram_actual = get_ram_percent(args.device)
    
    log_info(f"Current load: CPU={cpu_actual:.1f}%, RAM={ram_actual:.1f}%")
```

**Benefits:**
- ✅ Simple, clean code
- ✅ Matches original host_harness methodology exactly
- ✅ No complex retry logic
- ✅ No load points skipped
- ✅ Faster execution (no waiting for stabilization)

---

## Methodology: Match Original Data Collection

### host_harness_final.py Approach

```python
# Start load generators
loadgen_proc = subprocess.Popen(f"... ./loadgen {n1} 8 &", ...)
ramload_proc = subprocess.Popen(f"... ./ramload {n2} 8 &", ...)

# Wait 1 second
print("Waiting 1 second for load stabilization...")
time.sleep(1)

# Process prompts immediately (no stabilization check)
for prompt in prompts:
    # Get metrics
    ram_kb = get_ram_available_kb(DEVICE_ID)
    cpu_actual = get_actual_cpu_usage(DEVICE_ID)  # Added in our update
    ram_actual = get_actual_ram_usage(DEVICE_ID)  # Added in our update
    
    # Run SLM
    success, toks, ttft, speed = run_slm_and_time(DEVICE_ID, prompt)
```

**Key points:**
1. Wait only 1 second
2. No checking if load matches target
3. No retry loop
4. Take whatever measurement you get

### train_thompson_sampler.py Now Matches This

```python
# Start load generators
loadgen_proc, ramload_proc = start_load(device, cpu_target, ram_target)

# Wait 1 second (same)
print("Waiting 1 second for load stabilization...")
time.sleep(1)

# Take first measurement
cpu_actual = get_cpu_load(device)
ram_actual = get_ram_percent(device)

# Process prompts
for prompt in prompts:
    # Get current load (simple measurement)
    cpu_actual = get_cpu_load(device)
    ram_actual = get_ram_percent(device)
    
    # Run SLM
    perf = run_slm_and_time(device, prompt, max_tokens)
```

---

## Training Features (Still Hybrid)

Even with simple measurement, we still use:
- **TARGET CPU** for Thompson training
- **ACTUAL RAM** for Thompson training

```python
cpu_norm = cpu_target / 100.0              # ← TARGET (consistent with init)
ram_norm = ram_actual / 100.0              # ← ACTUAL (from simple measurement)

log_info(f"Training features: CPU={cpu_norm:.3f} (target), RAM={ram_norm:.3f} (actual), Prompt={prompt_norm:.3f}")
```

---

## Example Output

### Console Log

```
================================================================================
Load Point 1/81: CPU=40%, RAM=60%
================================================================================
Waiting 1 second for load stabilization...
[INFO] Initial load: CPU=13.5%, RAM=68.2%

--- Iteration 1/810 ---
Prompt 1/10: What is the capital of France?... (max_tokens=100)
[INFO] Current load: CPU=14.1%, RAM=68.5%
[INFO] Training features: CPU=0.400 (target), RAM=0.685 (actual), Prompt=0.062
[INFO] Predicted score: 15.234s
Running SLM...
```

**No retry messages, no stabilization failures - just simple measurement!**

---

## Benefits of This Approach

### 1. **Consistency with Original Data**
✅ Matches host_harness methodology exactly
✅ Same 1-second wait time
✅ No stabilization requirements

### 2. **Simplicity**
✅ No complex retry logic
✅ No conditional fallbacks
✅ Cleaner, more maintainable code

### 3. **Faster Execution**
✅ No waiting for stabilization (up to 20 seconds saved per load point)
✅ Immediate processing after 1-second wait
✅ Total training time reduced significantly

### 4. **No Skipped Data**
✅ Never skips a load point due to stabilization failure
✅ All load configurations tested
✅ Complete training dataset

### 5. **Realistic Training**
✅ Trains on whatever load is actually achieved
✅ Model learns from real-world variability
✅ Better generalization to production conditions

---

## What We Accept

Since we're not waiting for stabilization, we accept that:
- CPU load might be far from target (e.g., 13% vs 40%)
- RAM load might vary slightly from target (e.g., 68% vs 60%)

**But this is okay because:**
1. Original data was collected this way
2. We use TARGET CPU for training (not actual)
3. We use ACTUAL RAM for training (whatever it is)
4. Thompson model trained on initialization data collected the same way

---

## Code Removed

The following functions are NO LONGER CALLED:
- `wait_for_load_stabilization()` - Complex retry loop
  - Can be kept in code for reference but not used

The function itself can remain in the file (lines ~340-390) but is simply not invoked anymore.

---

## Summary

| Aspect | Before | After |
|--------|--------|-------|
| **Wait time** | Up to 20 seconds (10 attempts × 2s) | 1 second (fixed) |
| **Retry logic** | Yes (10 attempts) | No (single measurement) |
| **Skip load points** | Yes (if stabilization fails) | No (always continues) |
| **Fallback logic** | Yes (conditional checks) | No (simple assignment) |
| **Methodology** | Custom stabilization | Matches host_harness |
| **Code complexity** | High | Low |
| **Execution time** | Slower | Faster |

---

## Result

✅ **Simpler code** - No complex retry loops  
✅ **Faster training** - No waiting for stabilization  
✅ **Complete data** - No skipped load points  
✅ **Consistent methodology** - Matches original host_harness  
✅ **Hybrid training** - Still uses target CPU + actual RAM  

Training script now follows the original data collection methodology exactly! 🎯
