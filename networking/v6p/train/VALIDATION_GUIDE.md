# Thompson Sampler Training with Prediction Validation

## What Changed

The training script now **validates Thompson Sampler predictions** to measure training effectiveness:

### New Features

1. **Randomized Load Points** - Visits CPU/RAM combinations in random order (like original host_harness)
2. **Prediction Before Inference** - Gets Thompson predictions BEFORE running the model
3. **Error Tracking** - Calculates and logs prediction errors (predicted - actual)
4. **Convergence Analysis** - Enables you to see if model improves over time

## Training Flow

```
For each RANDOMIZED (CPU%, RAM%) load point:
    1. Start load generators
    2. For each prompt:
        a. Normalize features (cpu, ram, prompt_length)
        b. ⭐ PREDICT: thompson score → predicted_ttft, predicted_tps
        c. RUN: llama-cli → actual_ttft, actual_tps
        d. CALCULATE: error = predicted - actual
        e. TRAIN: thompson train → update matrices
        f. LOG: all metrics + errors to CSV
    3. Stop load generators
```

## Output CSV Columns

| Column | Description | Example |
|--------|-------------|---------|
| `iteration` | Sequential number (1-867) | 42 |
| `cpu_load_target` | Target CPU % | 25 |
| `ram_load_target` | Target RAM % | 43 |
| `cpu_load_actual` | Measured CPU % | 26.34 |
| `ram_load_actual` | Measured RAM % | 45.21 |
| `prompt_number` | Prompt index (1-3) | 2 |
| `max_tokens` | Token limit | 150 |
| `prompt_length` | Prompt characters | 487 |
| `prompt_preview` | First 50 chars | "Act as..." |
| **`predicted_ttft`** | ⭐ Thompson prediction (sec) | 2.456 |
| **`predicted_tps`** | ⭐ Thompson prediction (tok/s) | 12.50 |
| **`actual_ttft`** | Measured TTFT (sec) | 2.621 |
| **`actual_tps`** | Measured TPS (tok/s) | 11.34 |
| `tokens` | Generated tokens | 147 |
| **`ttft_error`** | ⭐ Prediction error (sec) | -0.165 |
| **`tps_error`** | ⭐ Prediction error (tok/s) | 1.16 |
| `cpu_norm` | Normalized CPU (0-1) | 0.2634 |
| `ram_norm` | Normalized RAM (0-1) | 0.4521 |
| `prompt_norm` | Normalized prompt | 0.974 |
| `feedback_success` | Training OK? | Yes |

### Error Interpretation

- **Negative TTFT error**: Model **underestimated** (predicted faster than actual)
- **Positive TTFT error**: Model **overestimated** (predicted slower than actual)
- **Goal**: Errors should **decrease** over training iterations

## Usage Examples

### Quick Test (1 random load point, 3 prompts)
```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/train

python3 train_thompson_sampler.py \
  --cpu-start 10 --cpu-end 10 --cpu-step 20 \
  --ram-start 10 --ram-end 10 --ram-step 20 \
  --output validation_test.csv
```
- **Iterations**: 1 × 3 = 3
- **Duration**: ~5-10 minutes
- **Purpose**: Verify prediction/training logic works

### Medium Coverage (25 random points, 75 iterations)
```bash
python3 train_thompson_sampler.py \
  --cpu-start 1 --cpu-end 50 --cpu-step 12 \
  --ram-start 1 --ram-end 50 --ram-step 12 \
  --output validation_medium.csv
```
- **Iterations**: 25 × 3 = 75
- **Duration**: ~2-3 hours
- **Purpose**: See initial convergence trends

### Full Training (289 random points, 867 iterations)
```bash
nohup python3 train_thompson_sampler.py \
  --cpu-start 1 --cpu-end 100 --cpu-step 6 \
  --ram-start 1 --ram-end 100 --ram-step 6 \
  --output validation_full.csv \
  > training.log 2>&1 &

# Monitor progress
tail -f training.log
```
- **Iterations**: 289 × 3 = 867
- **Duration**: ~15-20 hours
- **Purpose**: Production training with full convergence analysis

## Analyzing Results

### Load CSV in Python
```python
import pandas as pd
import matplotlib.pyplot as plt

df = pd.read_csv('validation_full.csv')

# Remove failed rows
df = df[df['actual_ttft'] != 'FAILED']
df['actual_ttft'] = df['actual_ttft'].astype(float)
df['ttft_error'] = df['ttft_error'].astype(float)
df['iteration'] = df['iteration'].astype(int)
```

### Plot Error Convergence
```python
# Absolute error over time
plt.figure(figsize=(12, 6))
plt.subplot(1, 2, 1)
plt.plot(df['iteration'], df['ttft_error'].abs())
plt.xlabel('Iteration')
plt.ylabel('Absolute TTFT Error (sec)')
plt.title('Thompson Sampler TTFT Prediction Error Over Training')
plt.grid(True)

plt.subplot(1, 2, 2)
plt.plot(df['iteration'], df['tps_error'].abs())
plt.xlabel('Iteration')
plt.ylabel('Absolute TPS Error (tok/s)')
plt.title('Thompson Sampler TPS Prediction Error Over Training')
plt.grid(True)

plt.tight_layout()
plt.savefig('thompson_convergence.png')
```

### Calculate Rolling Mean Error
```python
# Window of 50 iterations
df['ttft_error_rolling'] = df['ttft_error'].abs().rolling(window=50).mean()

# Check if error is decreasing
early_error = df['ttft_error_rolling'].iloc[100]
late_error = df['ttft_error_rolling'].iloc[-100]

improvement = (early_error - late_error) / early_error * 100
print(f"Prediction improvement: {improvement:.1f}%")
```

### Summary Statistics
```python
# Overall performance
print("Thompson Sampler Training Summary")
print("=" * 50)
print(f"Total iterations: {len(df)}")
print(f"Mean absolute TTFT error: {df['ttft_error'].abs().mean():.3f} sec")
print(f"Mean absolute TPS error: {df['tps_error'].abs().mean():.2f} tok/s")
print(f"Median absolute TTFT error: {df['ttft_error'].abs().median():.3f} sec")
print(f"Feedback success rate: {(df['feedback_success'] == 'Yes').mean() * 100:.1f}%")

# Early vs late comparison
early = df.head(100)
late = df.tail(100)

print(f"\nFirst 100 iterations:")
print(f"  Mean TTFT error: {early['ttft_error'].abs().mean():.3f} sec")
print(f"\nLast 100 iterations:")
print(f"  Mean TTFT error: {late['ttft_error'].abs().mean():.3f} sec")
print(f"\nImprovement: {((early['ttft_error'].abs().mean() - late['ttft_error'].abs().mean()) / early['ttft_error'].abs().mean() * 100):.1f}%")
```

## Expected Behavior

### Initial Iterations (1-100)
- **Large errors**: Thompson has minimal training data
- **Predictions**: May be far from actual latency
- **Example**: Predicted 2.0s, Actual 3.5s → Error = -1.5s

### Middle Iterations (100-500)
- **Decreasing errors**: Model learns from feedback
- **Predictions**: Getting closer to reality
- **Example**: Predicted 2.8s, Actual 3.1s → Error = -0.3s

### Late Iterations (500-867)
- **Small errors**: Model well-trained
- **Predictions**: Accurate for most conditions
- **Example**: Predicted 3.05s, Actual 3.08s → Error = -0.03s

## Validation Criteria

✅ **Good Training**: 
- Absolute error decreases over time
- Final error < 20% of initial error
- Feedback success rate > 95%

⚠️ **Poor Training**:
- Errors remain constant or increase
- High variation in predictions
- Frequent feedback failures

## Troubleshooting

### Issue: Predictions always "N/A"
**Cause**: Thompson binary not returning predictions
**Fix**: 
```bash
adb -s RZCT90P1WAK shell "export LD_LIBRARY_PATH=/data/local/tmp:$LD_LIBRARY_PATH && /data/local/tmp/thompson score 0.5 0.5 0.5"
# Should return: "<ttft> <tps>"
```

### Issue: All errors are large and constant
**Cause**: Thompson matrices not being updated
**Fix**: Check feedback success column - should be "Yes"

### Issue: Randomization seems wrong
**Behavior**: This is expected! Load points are visited randomly, not sequentially
**Verify**: Check `cpu_load_target` and `ram_load_target` columns - should jump around

## Sample Output

```
[INFO] Randomized 289 load points for training

================================================================================
Load Point 1/289: CPU=43%, RAM=7%
================================================================================
[INFO] Starting load generators: CPU=43%, RAM=7%
[INFO] Waiting 3s for load stabilization...

--- Iteration 1/867 ---
Prompt 1/3: Act as a Senior HR Data Analyst... (max_tokens=100)
[INFO] Actual load: CPU=44.2%, RAM=8.3%
[INFO] Thompson prediction: TTFT=2.456s, TPS=12.34
[INFO] Running SLM on device (max_tokens=100)...
[INFO]   Return code: 0
[INFO]   Total execution time: 45.23 sec
[SUCCESS] SLM executed successfully in 45.23s
[INFO]   TTFT (final): 2.621 sec
[INFO]   Stream speed: 11.45 tokens/sec
[INFO]   Tokens generated: 98
[INFO] TTFT: Predicted=2.456s, Actual=2.621s, Error=-0.165s
[INFO] TPS:  Predicted=12.34, Actual=11.45, Error=0.89
[SUCCESS] Thompson feedback successful (TTFT=2.621s, TPS=11.45)
[SUCCESS] ✓ Logged iteration 1
```

## Key Takeaways

1. **Randomization ensures robust training** - not biased by sequential patterns
2. **Prediction errors measure learning** - should decrease over time
3. **CSV enables post-analysis** - plot convergence, calculate metrics
4. **Validation is continuous** - every iteration tests predictions

---

**Script**: `train_thompson_sampler.py`  
**Version**: 3.0 (Prediction Validation)  
**Date**: February 4, 2026  
**Status**: ✅ Ready for validation runs
