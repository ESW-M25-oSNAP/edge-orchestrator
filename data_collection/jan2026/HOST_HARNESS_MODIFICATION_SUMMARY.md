# Host Harness Modification Summary

## Date: February 4, 2026

## File Modified
`/home/avani/ESW/edgeorchestrator/edge-orchestrator/data_collection/jan2026/host_harness_final.py`

---

## What Changed

### ✅ Added 2 New Functions

1. **`get_actual_cpu_usage(device)`** (Lines ~97-130)
   - Measures actual CPU usage by sampling `/proc/stat` twice with 500ms delay
   - Returns percentage as float (e.g., 45.3) or -1.0 on error

2. **`get_actual_ram_usage(device)`** (Lines ~132-155)
   - Calculates RAM usage from `/proc/meminfo` (MemTotal - MemAvailable)
   - Returns percentage as float (e.g., 67.8) or -1.0 on error

### ✅ Updated CSV Format

**Before (7 columns):**
```
cpu_load, ram_load, ram_kb, tokens, prompt_length, ttft_sec, stream_speed_tps
```

**After (9 columns):**
```
cpu_load_target, ram_load_target, cpu_load_actual, ram_load_actual, ram_kb, tokens, prompt_length, ttft_sec, stream_speed_tps
```

### ✅ Enhanced Data Collection

**Before:**
```python
ram_kb = get_ram_available_kb(DEVICE_ID)
# ... run SLM ...
writer.writerow([n1, n2, ram_kb, toks, len(prompt), ttft, speed])
print(f"Logged: CPU={n1}, RAM={n2}, Tokens={toks}, TTFT={ttft:.2f}, Speed={speed:.2f}")
```

**After:**
```python
ram_kb = get_ram_available_kb(DEVICE_ID)
cpu_actual = get_actual_cpu_usage(DEVICE_ID)
ram_actual = get_actual_ram_usage(DEVICE_ID)

print(f"Target Load: CPU={n1}%, RAM={n2}%")
print(f"Actual Load: CPU={cpu_actual}%, RAM={ram_actual}%")

# ... run SLM ...
writer.writerow([n1, n2, cpu_actual, ram_actual, ram_kb, toks, len(prompt), ttft, speed])
print(f"Logged: CPU_target={n1}, CPU_actual={cpu_actual}, RAM_target={n2}, RAM_actual={ram_actual}")
print(f"        Tokens={toks}, TTFT={ttft:.2f}, Speed={speed:.2f}")
```

---

## Example Output

### Console Output
```
Prompt 1/10: 'What is the capital of France?'
----------------------------------------
Collecting device metrics...
Target Load: CPU=40%, RAM=30%
Actual Load: CPU=13.5%, RAM=38.2%
RAM Available: 4,050,344 KB
Prompt Length: 31 chars
Running SLM...
Logged: CPU_target=40, CPU_actual=13.5, RAM_target=30, RAM_actual=38.2
        Tokens=42, TTFT=12.34, Speed=1.85
```

### CSV Output
```csv
cpu_load_target,ram_load_target,cpu_load_actual,ram_load_actual,ram_kb,tokens,prompt_length,ttft_sec,stream_speed_tps
40,30,13.5,38.2,4050344,42,31,12.34,1.85
50,60,18.7,65.3,3890234,55,28,15.67,2.12
```

---

## Why This Matters

### 1. **Validation**
You can now see if load generators are working as intended:
- Target: CPU=40% → Actual: CPU=13.5% (underperforming)
- Target: RAM=60% → Actual: RAM=65.3% (close)

### 2. **Analysis**
You can analyze:
- Do actual loads affect performance more than targets?
- How accurate are the load generators?
- Should training use targets or actuals?

### 3. **Reference**
Original data collection used only targets. Now you have both for comparison:
- Targets: What you asked for
- Actuals: What you got

---

## Performance Impact

- **CPU measurement**: ~500ms per prompt (due to 500ms sampling delay)
- **RAM measurement**: ~50ms per prompt
- **Total overhead**: ~550ms per prompt

This is negligible compared to SLM inference time (typically 5-20 seconds).

---

## Testing

To test the modified script:

```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/data_collection/jan2026

# Make sure device is connected
adb devices

# Edit OUTPUT_FILE to avoid overwriting existing data
# Change line 16: OUTPUT_FILE = "dataset-test-actual.csv"

# Run for a quick test with limited prompts
./host_harness_final.py
```

Then check the CSV:
```bash
head -5 dataset-test-actual.csv
```

You should see:
```csv
cpu_load_target,ram_load_target,cpu_load_actual,ram_load_actual,ram_kb,tokens,prompt_length,ttft_sec,stream_speed_tps
0,0,5.2,12.3,4050344,41,20,7.828,0.816
...
```

---

## Notes

- Original data (dataset-1.csv through dataset-8.csv) only has targets
- New data will have both targets and actuals
- Column names changed for clarity (`cpu_load` → `cpu_load_target`)
- Scripts that read old CSVs may need column name updates

---

## Next Steps

If you want to modify other host_harness files:
- `data_collection/1dev/host_harness_final.py`
- `data_collection/2dev/host_harness_final.py`
- `data_collection/3dev/host_harness_final.py`

The same changes can be applied to maintain consistency across all data collection scripts.

---

## Summary

✅ **3 functions**: 1 existing (`get_ram_available_kb`) + 2 new (`get_actual_cpu_usage`, `get_actual_ram_usage`)  
✅ **9 CSV columns**: 4 load columns (2 targets + 2 actuals) + 5 existing columns  
✅ **Enhanced logging**: Shows target vs actual in console output  
✅ **Minimal overhead**: ~550ms per prompt (negligible)  
✅ **Error handling**: Returns -1.0 on measurement failure  

You now have complete visibility into load generator behavior! 🎉
