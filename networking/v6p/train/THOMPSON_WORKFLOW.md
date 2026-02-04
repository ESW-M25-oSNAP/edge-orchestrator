# Thompson Sampling Training Workflow - Complete Explanation

## Overview
This document explains the **exact workflow** of the Thompson Sampling training system, covering both the Python training script and the C++ Thompson solver binary.

---

## System Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    Host Machine (Linux)                      │
│                                                              │
│  ┌────────────────────────────────────────────────────────┐ │
│  │     train_thompson_sampler.py (Python Script)          │ │
│  │     - Orchestrates training loop                       │ │
│  │     - Manages load generators                          │ │
│  │     - Collects metrics                                 │ │
│  │     - Logs CSV data                                    │ │
│  └─────────────────┬──────────────────────────────────────┘ │
│                    │ ADB Commands                            │
└────────────────────┼─────────────────────────────────────────┘
                     │
                     ▼
┌─────────────────────────────────────────────────────────────┐
│              Android Device (Edge Device)                    │
│                                                              │
│  ┌────────────────┐  ┌────────────────┐  ┌──────────────┐  │
│  │ thompson       │  │ llama-cli      │  │ loadgen      │  │
│  │ (C++ Binary)   │  │ (Inference)    │  │ ramload      │  │
│  └────────────────┘  └────────────────┘  └──────────────┘  │
│         │                    │                    │          │
│         └────────────────────┴────────────────────┘          │
│                              │                               │
│      ┌───────────────────────┴────────────────────┐         │
│      │   /data/local/tmp/thompson_state.dat       │         │
│      │   (Persistent Bayesian State)              │         │
│      └────────────────────────────────────────────┘         │
└─────────────────────────────────────────────────────────────┘
```

---

## Part 1: Thompson Solver C++ Implementation

### File: `thompson_solver.cpp`

### A. Data Structures

```cpp
struct ThompsonSampler {
    double A_ttft[4][4];      // Precision matrix for TTFT prediction
    double A_ss[4][4];        // Precision matrix for TPS (Speed) prediction
    double b_ttft[4];         // Reward accumulator for TTFT
    double b_ss[4];           // Reward accumulator for TPS
    double variance_scale;    // v² for Thompson Sampling variance
};
```

**What each component means:**
- **A matrices**: Accumulate `x * x^T` (precision/covariance inverse)
- **b vectors**: Accumulate `y * x` (weighted observations)
- **θ_MAP = A^-1 * b**: Maximum a posteriori estimate (mean of posterior)
- **Covariance = A^-1**: Uncertainty of the estimate

### B. Warm Start Initialization

```cpp
// Pre-trained from Ridge Regression on 289 data points
double A_ttft_init[4][4] = { /* matrix values */ };
double b_ttft_init[4] = { /* vector values */ };
```

**Purpose:** Start with reasonable priors instead of random guessing. The solver already "knows" approximate relationships from initial training data.

### C. Context Vector (Feature Engineering)

```cpp
// For a given state:
double x[4] = {
    1.0,                    // Bias term (intercept)
    cpu / 100.0,            // CPU load normalized [0, 1]
    ram / 100.0,            // RAM load normalized [0, 1]
    prompt_len / 1000.0     // Prompt length normalized
};
```

**Linear Model:** `y = θ₀ + θ₁·cpu + θ₂·ram + θ₃·prompt_len`

### D. Thompson Sampling Algorithm

#### **Score Mode** (Prediction with Exploration)

```
1. Load current state from /data/local/tmp/thompson_state.dat
2. Build context vector: x = [1, cpu/100, ram/100, prompt_len/1000]
3. Compute A^-1 (matrix inversion)
4. Compute θ_MAP_ttft = A_ttft^-1 * b_ttft
5. Compute θ_MAP_ss = A_ss^-1 * b_ss
6. Cholesky decomposition: L such that L*L^T = v²*A^-1
7. Sample z ~ N(0, I) (4 random standard normals)
8. θ_sample_ttft = θ_MAP_ttft + L * z  ← Thompson Sampling!
9. θ_sample_ss = θ_MAP_ss + L * z
10. predicted_ttft = θ_sample_ttft^T * x
11. predicted_tps = θ_sample_ss^T * x
12. Return score = ttft + (pred_tokens / tps)
```

**Key Insight:** Each time you call `score`, you get a **different prediction** due to random sampling from the posterior distribution. This implements exploration vs exploitation tradeoff.

#### **Train Mode** (Bayesian Update)

```
1. Load current state
2. Build context vector: x = [1, cpu/100, ram/100, prompt_len/1000]
3. Update precision matrices:
   A_ttft += x * x^T
   A_ss += x * x^T
4. Update reward accumulators:
   b_ttft += actual_ttft * x
   b_ss += actual_tps * x
5. Save updated state to disk
```

**Key Insight:** This is **Recursive Least Squares (RLS)**. Each observation refines the posterior distribution. As more data arrives, predictions converge to true values.

### E. Mathematical Foundation

**Bayesian Linear Regression:**
```
Prior:     θ ~ N(θ₀, Σ₀)
Likelihood: y | θ, x ~ N(θ^T x, σ²)
Posterior:  θ | D ~ N(θ_MAP, A^-1)

where:
  A = Σ₀^-1 + Σ(x_i * x_i^T) / σ²
  b = Σ₀^-1 * θ₀ + Σ(y_i * x_i) / σ²
  θ_MAP = A^-1 * b
```

**Thompson Sampling:**
Instead of always picking the action with highest expected reward (greedy), sample from the posterior:
```
θ_sample ~ N(θ_MAP, v² * A^-1)
action = argmax(θ_sample^T * x)
```

This naturally balances exploration (high uncertainty → large variance → diverse samples) and exploitation (low uncertainty → small variance → converge to best).

---

## Part 2: Python Training Script Workflow

### File: `train_thompson_sampler.py`

### A. Initialization Phase

```python
1. Parse command-line arguments:
   - Device ID (default: RZCT90P1WAK)
   - CPU range: 1-100%, step 6 → [1, 7, 13, 19, ..., 97]
   - RAM range: 1-100%, step 6 → [1, 7, 13, 19, ..., 97]
   - Prompt file: RQ2/prompt_list.txt

2. Load prompts:
   - Read file
   - Split by 'ENDOFPROMPT' delimiter
   - Expected: 3 prompts for RQ2 testing

3. Initialize CSV file:
   - 20 columns for comprehensive tracking
   - Headers: iteration, loads, predictions, actuals, errors, etc.

4. Generate load point grid:
   - CPU: 17 points [1, 7, 13, ..., 97]
   - RAM: 17 points [1, 7, 13, ..., 97]
   - Total: 17 × 17 = 289 load points

5. Randomize load point order:
   - Prevents systematic bias
   - Mimics real-world variability
```

### B. Main Training Loop Structure

```
FOR each load_point in randomized_load_points:  ← OUTER LOOP (289 iterations)
    
    1. Start load generators:
       - loadgen {cpu_pct} 8 &      (CPU stress)
       - ramload {ram_pct} &        (RAM stress)
    
    2. Wait 3 seconds for load stabilization
    
    3. FOR each prompt in prompts:  ← INNER LOOP (3 prompts)
        
        a. Calculate max_tokens:
           - Prompt 1: 100 tokens
           - Prompt 2: 150 tokens
           - Prompt 3: 200 tokens
        
        b. Measure actual load:
           - Read /proc/stat for CPU%
           - Read /proc/meminfo for RAM%
        
        c. Normalize features:
           - cpu_norm = cpu% / 100.0
           - ram_norm = ram% / 100.0
           - prompt_norm = len(prompt) / 1000.0
        
        d. **PREDICT** (Thompson score):
           ┌───────────────────────────────────────┐
           │ adb shell "thompson score             │
           │   {cpu_norm} {ram_norm} {prompt_norm}"│
           └───────────────────────────────────────┘
           → Returns: predicted_ttft, predicted_tps
        
        e. **EXECUTE** (Run inference):
           ┌───────────────────────────────────────┐
           │ adb shell "cd llama.cpp &&            │
           │   ./llama-cli -m model.gguf           │
           │   -p '{prompt}'                       │
           │   -n {max_tokens}                     │
           │   --no-cnv"                           │
           └───────────────────────────────────────┘
           → Generates: stats.txt with perf metrics
        
        f. **PARSE** metrics from stats.txt:
           - TTFT (Time to First Token)
           - TPS (Tokens Per Second)
           - Total tokens generated
        
        g. **COMPARE** prediction vs actual:
           - ttft_error = predicted_ttft - actual_ttft
           - tps_error = predicted_tps - actual_tps
           - ttft_abs_error = |ttft_error|
           - tps_abs_error = |tps_error|
        
        h. **TRAIN** (Thompson feedback):
           ┌───────────────────────────────────────┐
           │ adb shell "thompson train             │
           │   {cpu_norm} {ram_norm} {prompt_norm} │
           │   {actual_ttft} {actual_tps}"         │
           └───────────────────────────────────────┘
           → Updates: A matrices, b vectors in state file
        
        i. **LOG** to CSV:
           - All 20 columns including predictions, actuals, errors
        
        j. Wait 2 seconds before next prompt
    
    4. Stop load generators:
       - pkill -9 loadgen
       - pkill -9 ramload
    
    5. Wait 2 seconds before next load point

END FOR
```

### C. Detailed Workflow for Single Iteration

```
ITERATION #42: CPU=25%, RAM=43%, Prompt #2 (150 tokens)
═══════════════════════════════════════════════════════

Step 1: Load Generation
├─ Start: loadgen 25 8 & 
├─ Start: ramload 43 &
└─ Wait: 3 seconds

Step 2: Load Measurement
├─ CPU actual: 24.8%
├─ RAM actual: 42.1%
└─ Normalize: cpu_norm=0.248, ram_norm=0.421, prompt_norm=0.123

Step 3: Prediction (Thompson Sampling)
├─ Command: thompson score 0.248 0.421 0.123
├─ Internal:
│  ├─ Load state: A_ttft, A_ss, b_ttft, b_ss
│  ├─ Compute θ_MAP_ttft = A_ttft^-1 * b_ttft
│  ├─ Sample: θ_sample ~ N(θ_MAP, v²*A^-1)
│  ├─ Predict: ttft = θ_sample^T * x
│  └─ Predict: tps = θ_sample^T * x
└─ Output: predicted_ttft=2.451s, predicted_tps=45.2 tok/s

Step 4: Inference Execution
├─ Command: llama-cli -m model.gguf -p "prompt text" -n 150 --no-cnv
├─ Duration: ~8.3 seconds
└─ Output: stats.txt generated

Step 5: Metric Parsing
├─ Parse stats.txt:
│  ├─ prompt eval time = 2301 ms / 123 tokens (18.7 ms/tok)
│  ├─ eval time = 6058 ms / 150 tokens (40.4 ms/tok)
│  └─ TTFT = 2.301s, TPS = 47.3 tok/s
└─ Extract: actual_ttft=2.301s, actual_tps=47.3, tokens=150

Step 6: Error Calculation
├─ ttft_error = 2.451 - 2.301 = 0.150s (overestimated)
├─ tps_error = 45.2 - 47.3 = -2.1 tok/s (underestimated)
├─ ttft_abs_error = |0.150| = 0.150s
└─ tps_abs_error = |-2.1| = 2.1 tok/s

Step 7: Training Update (Bayesian Feedback)
├─ Command: thompson train 0.248 0.421 0.123 2.301 47.3
├─ Internal:
│  ├─ A_ttft += x * x^T  (4×4 matrix update)
│  ├─ A_ss += x * x^T
│  ├─ b_ttft += 2.301 * x  (4-vector update)
│  ├─ b_ss += 47.3 * x
│  └─ Save state to /data/local/tmp/thompson_state.dat
└─ Result: Posterior refined with new observation

Step 8: CSV Logging
└─ Write row: [42, 25, 43, 24.8, 42.1, 2, 150, 123, "prompt...",
               2.451, 45.2, 2.301, 47.3, 150, 0.150, -2.1, 0.150, 2.1,
               0.248, 0.421, 0.123, "Yes"]

Step 9: Cleanup
├─ Wait: 2 seconds
└─ Continue to next prompt
```

---

## Part 3: Key Workflow Characteristics

### A. Randomization Strategy

**Why randomize load points?**
1. **Avoid systematic bias:** If we always test low→high CPU, early training might overfit to low-CPU patterns
2. **Simulate real-world:** Production loads are unpredictable
3. **Better exploration:** Thompson Sampling benefits from diverse training data early on

### B. Prediction-Before-Execution Pattern

**Critical for validation:**
```
OLD WORKFLOW (just training):
Execute → Measure → Train

NEW WORKFLOW (with validation):
Predict → Execute → Measure → Compare → Train
```

This enables tracking whether Thompson is **actually learning** by comparing predictions to reality over time.

### C. Error Tracking Design

**Signed Error** (`predicted - actual`):
- Positive: Overestimation (Thompson thinks device is slower than it is)
- Negative: Underestimation (Thompson thinks device is faster than it is)
- Shows **bias direction**

**Absolute Error** (`|predicted - actual|`):
- Always positive
- Measures **prediction accuracy magnitude**
- Should **decrease over time** as training converges

### D. CSV Data Structure (20 Columns)

```
| Column             | Purpose                              |
|--------------------|--------------------------------------|
| iteration          | Training progress counter            |
| cpu_load_target    | Requested CPU% from loop            |
| ram_load_target    | Requested RAM% from loop            |
| cpu_load_actual    | Measured CPU% from device           |
| ram_load_actual    | Measured RAM% from device           |
| prompt_number      | Which prompt (1, 2, or 3)           |
| max_tokens         | Token limit (100, 150, 200)         |
| prompt_length      | Character count of prompt           |
| prompt_preview     | First 50 chars for reference        |
| predicted_ttft     | Thompson's TTFT prediction          |
| predicted_tps      | Thompson's TPS prediction           |
| actual_ttft        | Measured TTFT from stats.txt        |
| actual_tps         | Measured TPS from stats.txt         |
| tokens             | Actually generated tokens           |
| ttft_error         | predicted_ttft - actual_ttft        |
| tps_error          | predicted_tps - actual_tps          |
| ttft_abs_error     | |ttft_error|                        |
| tps_abs_error      | |tps_error|                         |
| cpu_norm           | cpu_actual/100 (Thompson input)     |
| ram_norm           | ram_actual/100 (Thompson input)     |
| prompt_norm        | prompt_length/1000 (Thompson input) |
| feedback_success   | Whether train command succeeded     |
```

---

## Part 4: Mathematical Convergence

### Expected Behavior Over Training

```
Early Training (Iterations 1-100):
├─ High variance in predictions
├─ Large absolute errors (e.g., 1-2 seconds TTFT error)
├─ A matrices still accumulating information
└─ Exploration dominates (high sampling variance)

Mid Training (Iterations 100-400):
├─ Predictions stabilizing
├─ Absolute errors decreasing (e.g., 0.5-1 second)
├─ A matrices becoming well-conditioned
└─ Exploitation increases (lower sampling variance)

Late Training (Iterations 400-867):
├─ Low variance predictions
├─ Small absolute errors (e.g., 0.1-0.3 seconds)
├─ Posterior converged to true parameters
└─ Optimal action selection (minimal exploration)
```

### Validation Metrics

**To judge training effectiveness, plot:**
1. `ttft_abs_error` over iterations → should decrease
2. `tps_abs_error` over iterations → should decrease
3. Rolling mean of absolute errors → smoother downward trend
4. Variance of predictions → should decrease (more confident)

**Python analysis example:**
```python
import pandas as pd
import matplotlib.pyplot as plt

df = pd.read_csv('thompson_training_results.csv')

# Plot convergence
plt.figure(figsize=(12, 4))

plt.subplot(1, 2, 1)
plt.plot(df['ttft_abs_error'].rolling(50).mean())
plt.title('TTFT Prediction Error (50-iteration moving average)')
plt.xlabel('Iteration')
plt.ylabel('Absolute Error (seconds)')

plt.subplot(1, 2, 2)
plt.plot(df['tps_abs_error'].rolling(50).mean())
plt.title('TPS Prediction Error (50-iteration moving average)')
plt.xlabel('Iteration')
plt.ylabel('Absolute Error (tokens/sec)')

plt.tight_layout()
plt.savefig('convergence.png')
```

---

## Part 5: Timing Estimates

### Single Iteration Breakdown

```
1. Load start:                     ~2 seconds
2. Load stabilization:              3 seconds
3. Load measurement:               ~1 second
4. Thompson predict:               ~1 second
5. LLM inference (150 tokens):    ~8 seconds
6. Metric parsing:                 ~1 second
7. Thompson train:                 ~1 second
8. CSV logging:                    <0.1 seconds
9. Inter-prompt delay:              2 seconds
─────────────────────────────────────────────
Total per prompt:                 ~19 seconds
```

### Full Training Run

```
Load points:     289 (17 × 17 grid)
Prompts:         3 per load point
Total runs:      289 × 3 = 867

Time per prompt: ~19 seconds
Total time:      867 × 19 = 16,473 seconds
                 ≈ 4.6 hours
```

**With overhead:** Expect 5-6 hours for complete training run.

---

## Part 6: Troubleshooting Guide

### Common Issues

**Issue 1: "Matrix inversion failed"**
- **Cause:** A matrix is singular (not enough data or collinear features)
- **Solution:** Check warm start initialization, verify diverse training data

**Issue 2: Predictions are always the same**
- **Cause:** variance_scale too small (no exploration)
- **Solution:** Increase VARIANCE_SCALE in thompson_solver.cpp

**Issue 3: CSV has "N/A" for predictions**
- **Cause:** Thompson binary not found or crashed
- **Solution:** Verify `/data/local/tmp/thompson` exists and has execute permissions

**Issue 4: Absolute errors not decreasing**
- **Cause:** Training not actually updating state file
- **Solution:** Check permissions on `/data/local/tmp/thompson_state.dat`

**Issue 5: Load generators interfering**
- **Cause:** Previous loadgen/ramload not killed
- **Solution:** `adb shell "pkill -9 loadgen; pkill -9 ramload"` before script

---

## Summary

The Thompson Sampling training workflow implements a **Bayesian online learning system** that:

1. **Explores** the CPU/RAM/prompt space systematically (289 load points)
2. **Predicts** performance before execution using Thompson Sampling
3. **Executes** LLM inference to get ground truth metrics
4. **Compares** predictions vs actuals to measure learning progress
5. **Trains** the model with Bayesian updates (RLS)
6. **Logs** comprehensive data for post-hoc analysis

The result is a **self-improving predictor** that learns the relationship between system load, prompt characteristics, and LLM performance, enabling intelligent edge orchestration decisions.

