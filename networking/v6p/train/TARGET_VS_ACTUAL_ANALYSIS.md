# Analysis: Target vs Actual Load Values in Data Collection

## Date: February 4, 2026

## Investigation Summary

You asked whether `host_harness_final.py` captured actual CPU/RAM values or just targets. 

### **Finding: host_harness ONLY logged TARGET values, NOT actual measurements**

---

## Evidence from host_harness_final.py

### Data Logging Code (Line 290)
```python
writer.writerow([n1, n2, ram_kb, toks, len(prompt), ttft, speed])
```

### CSV Header (Line 210)
```python
writer.writerow(['cpu_load', 'ram_load', 'ram_kb', 'tokens', 'prompt_length', 'ttft_sec', 'stream_speed_tps'])
```

### What They Logged:
- `cpu_load` = **n1** (target CPU %, e.g., 50)
- `ram_load` = **n2** (target RAM %, e.g., 60)
- `ram_kb` = Available RAM in KB (not % used)
- ❌ **NO actual CPU usage measurement**
- ❌ **NO actual RAM % used measurement**

---

## Load Generator Invocation (Lines 253-260)

```python
loadgen_proc = subprocess.Popen(
    f"adb -s {DEVICE_ID} shell 'cd /data/local/tmp/cppllama-bundle && chmod +x loadgen && ./loadgen {n1} 8 &'",
    shell=True,
    stdout=subprocess.DEVNULL,
    stderr=subprocess.DEVNULL
)
ramload_proc = subprocess.Popen(
    f"adb -s {DEVICE_ID} shell 'cd /data/local/tmp/cppllama-bundle && chmod +x ramload && ./ramload {n2} 8 &'",
    shell=True,
    stdout=subprocess.DEVNULL,
    stderr=subprocess.DEVNULL
)

# Only 1 second stabilization
print("Waiting 1 second for load stabilization...")
time.sleep(1)
```

### Key Points:
1. Started load generators with target values
2. Waited only **1 second** for stabilization
3. **Never checked** if actual load matched target
4. Immediately proceeded with inference
5. Logged target values as if they were actual

---

## Dataset Analysis

### Example from final2.csv (4651 observations):
```csv
cpu_load,ram_load,ram_kb,tokens,prompt_length,ttft_sec,stream_speed_tps
90,42,4050344,90,124,25.067,2.017
90,50,1617176,41,20,18.789,1.102
22,58,1440736,41,20,12.599,2.005
```

**All "cpu_load" and "ram_load" values are nice round numbers** (10, 14, 22, 26, 30, etc.) - these are clearly the **configured targets**, not measured actuals!

### Example from jan2026/dataset-1.csv (2804 observations):
```csv
cpu_load,ram_load,ram_kb,tokens,prompt_length,ttft_sec,stream_speed_tps
100,68,2595268,41,20,7.828,0.816
```

Same pattern - round target values.

---

## Implications for Your Training Script

### What This Means:
1. **The original data was collected WITHOUT verifying actual load matched targets**
2. **All Thompson Sampler initialization matrices were trained on TARGET values, not actuals**
3. **Your approach of measuring actual values is MORE ACCURATE than the original!**

### Options:

#### **Option 1: Match Original Methodology (Recommended for Consistency)**
```python
def start_load(device, cpu_pct, ram_pct):
    # Start load generators
    loadgen_proc = subprocess.Popen(...)
    ramload_proc = subprocess.Popen(...)
    
    # Wait 1 second (match original)
    time.sleep(1)
    
    # Return immediately - DO NOT wait for target convergence
    return loadgen_proc, ramload_proc

# In main loop:
# Log TARGET values, not actual measurements
writer.writerow([
    iteration,
    cpu_target,  # ← Use target, not cpu_actual
    ram_target,  # ← Use target, not ram_actual
    ...
])
```

**Pros:**
- Matches original training data methodology
- Thompson matrices were initialized assuming targets ≈ actuals
- Your new training data will be consistent with initialization

**Cons:**
- Less accurate representation of reality
- Load generators may not achieve targets

#### **Option 2: Keep Your Improved Approach**
```python
# Wait for actual load to stabilize near target
wait_for_load_stabilization(device, cpu_target, ram_target, 
                            tolerance=20, max_wait=30)

# Log ACTUAL measured values
writer.writerow([
    iteration,
    cpu_target,
    ram_target,
    cpu_actual,  # ← Real measurement
    ram_actual,  # ← Real measurement
    ...
])
```

**Pros:**
- More scientifically accurate
- Better reflects actual device state during inference
- Can analyze target vs actual discrepancies

**Cons:**
- Inconsistent with initialization data
- May need to retrain initialization matrices with actual values

---

## Recommendation

### **Use Option 1 (Match Original) for Initial Training**

Since your Thompson matrices were initialized from data that used target values, your training should also use target values for consistency. The model was trained to expect:
- Features: `[1.0, cpu_target/100, ram_target/100, prompt_len/1000]`

If you suddenly provide actual values that differ significantly from targets, the model's predictions may be less accurate.

### **Code Changes Needed:**

1. **Remove stabilization check** (or make it optional)
2. **Log target values** instead of actual values in normalized features
3. **Keep 1-second wait** (match original timing)

### **Example:**
```python
# Normalize using TARGETS (not actuals)
cpu_norm = cpu_target / 100.0
ram_norm = ram_target / 100.0
prompt_norm = min(len(prompt) / 500.0, 1.0)

# Get Thompson prediction using targets
predicted_score = thompson_predict(device, cpu_norm, ram_norm, prompt_norm, max_tokens)

# Run inference
perf = run_slm_and_time(device, prompt, max_tokens)

# Train using targets (matching initialization data)
thompson_feedback(device, cpu_norm, ram_norm, prompt_norm, actual_ttft, actual_tps)
```

---

## Future Work (Optional)

If you want to improve accuracy later:
1. Collect data with **actual** CPU/RAM measurements
2. Retrain initialization matrices using actual values
3. Update Thompson Sampler to expect actual features

But for now, **match the original methodology** for consistency with your initialization data.

---

## Conclusion

✅ **host_harness did NOT capture actual CPU/RAM - only targets**  
✅ **Your training should match this to be consistent**  
✅ **Remove stabilization check or make it log targets**

This explains why there were discrepancies - the load generators are imperfect, but the original data ignored this by just logging targets!
