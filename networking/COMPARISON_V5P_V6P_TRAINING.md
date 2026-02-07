# Comparison: v5p train.sh vs v6p train_thompson_sampler.py

## Date: February 5, 2026

## Overview

Both scripts train the Thompson Sampler, but they use **fundamentally different approaches**:

| Script | Type | When | How |
|--------|------|------|-----|
| **v5p train.sh** | **Offline (Batch)** | Before deployment | Processes historical CSV data |
| **v6p train_thompson_sampler.py** | **Online (Interactive)** | During/after deployment | Runs live experiments on device |

---

## 1. Core Difference: Offline vs Online

### v5p train.sh (Offline Batch Training)

**Purpose:** Initialize Thompson Sampler from **historical data**

```
Historical CSV → Compute A & b → Save matrices → Deploy
```

**Process:**
1. Read existing CSV file (e.g., `dataset.csv` with 2913 rows)
2. Compute A and b matrices from all data at once
3. Save to `linucb_A.dat` and `linucb_B.dat`
4. Copy files to device
5. **Done - no further interaction**

**Key characteristic:** All data already collected, just **initializing** the model

---

### v6p train_thompson_sampler.py (Online Interactive Training)

**Purpose:** **Actively train** Thompson Sampler through live experiments

```
Set Load → Run Inference → Observe Result → Update A & b → Repeat
```

**Process:**
1. For each (CPU, RAM) load point:
   - Start load generators
   - Run SLM inference with prompts
   - Measure actual TTFT and TPS
   - Call `thompson train` command to update A & b
   - Repeat for next load point
2. **Continuously updates** matrices on device
3. Logs all results to CSV

**Key characteristic:** **Generates new data** and updates model in real-time

---

## 2. Mathematical Operations

### v5p train.sh: Batch Matrix Computation

```bash
# Initialize
A = I (4×4 identity)
b = 0 (4-vector)

# Process ALL data at once
for each row in CSV:
    x = [1, cpu_load, ram_load, plen]
    y = tokens × speed
    
    A += x × x^T  # Accumulate
    b += x × y    # Accumulate

# Save final matrices
save(A) → linucb_A.dat
save(b) → linucb_B.dat
```

**Result:** Final A and b after processing all 2913 observations

**Formula:**
$$A_{\text{final}} = I + \sum_{i=1}^{2913} x_i x_i^T$$
$$b_{\text{final}} = \sum_{i=1}^{2913} x_i y_i$$

---

### v6p train_thompson_sampler.py: Incremental Updates

```python
# A and b already on device (from v5p initialization or previous training)

for each load_point in [(cpu, ram), ...]:
    # 1. Set load
    start_load_generators(cpu_target, ram_target)
    
    # 2. Get prediction (uses current A, b)
    predicted_score = thompson_predict(cpu_norm, ram_norm, prompt_norm, tokens)
    
    # 3. Run inference
    actual_ttft, actual_tps = run_slm(prompt)
    
    # 4. Update matrices on device
    thompson_train(cpu_norm, ram_norm, prompt_norm, actual_ttft, actual_tps)
    #              ↑ This calls C++ code that does:
    #              A += x × x^T
    #              b += x × y
```

**Result:** A and b updated incrementally with each new observation

**Formula (after N new observations):**
$$A_{\text{new}} = A_{\text{old}} + \sum_{i=1}^{N} x_i x_i^T$$
$$b_{\text{new}} = b_{\text{old}} + \sum_{i=1}^{N} x_i y_i$$

---

## 3. Feature Vectors (x)

### v5p train.sh
```bash
x = [1, cpu_load, ram_load, prompt_length]
```
- Direct column values from CSV
- No normalization (raw values like cpu_load=40)

### v6p train_thompson_sampler.py
```python
# Uses TARGET CPU + ACTUAL RAM (hybrid approach)
cpu_norm = cpu_target / 100.0        # e.g., 40/100 = 0.40
ram_norm = ram_actual / 100.0        # e.g., 68.5/100 = 0.685
prompt_norm = min(plen / 500.0, 1.0) # e.g., 124/500 = 0.248

x = [1.0, cpu_norm, ram_norm, prompt_norm]
```
- Normalized to [0, 1] range
- Hybrid: target CPU, actual RAM
- Prompt normalized by 500 chars (capped at 1.0)

**Key difference:** v6p uses **normalized** features, v5p uses **raw** values

---

## 4. Output/Reward (y)

### v5p train.sh
```bash
y = tokens × stream_speed_tps
```
- Directly from CSV columns
- Example: 90 × 2.017 = 181.53

### v6p train_thompson_sampler.py
```python
# Thompson uses TTFT and TPS separately in the train command
thompson_train(cpu_norm, ram_norm, prompt_norm, actual_ttft, actual_tps)
```
- Passes TTFT and TPS to C++ solver
- C++ code internally computes the Thompson score
- More flexible representation

---

## 5. Execution Flow

### v5p train.sh (Simple Sequential)

```
┌─────────────────┐
│ Read CSV file   │
│ (2913 rows)     │
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Process line by │
│ line in bash    │
│ (accumulate     │
│  A and b)       │
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Write A.dat     │
│ Write b.dat     │
└─────────────────┘

Time: ~1-2 minutes
```

---

### v6p train_thompson_sampler.py (Complex Interactive)

```
┌──────────────────────┐
│ Read prompt list     │
│ (3 prompts)          │
└──────────┬───────────┘
           │
           ▼
┌──────────────────────┐
│ Generate load points │
│ (289 combinations)   │
│ RANDOMIZE order      │
└──────────┬───────────┘
           │
    ┌──────▼──────┐
    │ For each    │
    │ load point  │
    └──────┬──────┘
           │
           ├─► Start load generators
           │
           ├─► Wait 1 second
           │
           │   ┌──────────────┐
           │   │ For each     │
           │   │ prompt       │
           │   └──────┬───────┘
           │          │
           │          ├─► Get current CPU/RAM actual
           │          │
           │          ├─► thompson_predict() [Thompson score]
           │          │
           │          ├─► run_slm() [10-30 sec]
           │          │
           │          ├─► thompson_train() [Update A, b]
           │          │
           │          └─► Log to CSV
           │
           └─► Stop load generators
           
           Repeat for all 289 load points

Time: ~3.6-8.4 hours (867 iterations)
```

---

## 6. Data Source

### v5p train.sh

**Input:** Pre-existing CSV file
```csv
cpu_load,ram_load,ram_kb,tokens,prompt_length,ttft_sec,stream_speed_tps
40,60,4050344,90,124,25.067,2.017
90,42,4050344,90,124,25.067,2.017
...
```

**Origin:** Collected earlier by `host_harness_final.py`

**Characteristics:**
- Static data (already exists)
- No device interaction
- Fast processing (just computation)

---

### v6p train_thompson_sampler.py

**Input:** Live device + prompt list

**Data generation:**
1. Script sets CPU/RAM load
2. Runs SLM inference on device
3. Measures real latency
4. **Creates new observations**

**Characteristics:**
- Dynamic data (generated during execution)
- Heavy device interaction (ADB calls, inference)
- Slow (inference takes 10-30 seconds per prompt)

---

## 7. Output Files

### v5p train.sh

**Produces:**
```
linucb_A.dat  (4 lines × 4 numbers = 4×4 matrix)
linucb_B.dat  (4 lines × 1 number = 4-vector)
```

**Example linucb_A.dat:**
```
2914.0 125580.0 116802.0 345627.0
125580.0 7654321.0 5432109.0 12345678.0
116802.0 5432109.0 6789012.0 11234567.0
345627.0 12345678.0 11234567.0 45678901.0
```

**Purpose:** Initial knowledge to copy to device

---

### v6p train_thompson_sampler.py

**Produces:**
```
thompson_trainer_v1.csv (867 rows × 22 columns)
```

**Columns:**
```csv
iteration,cpu_load_target,ram_load_target,cpu_load_actual,ram_load_actual,
prompt_number,max_tokens,prompt_length,prompt_preview,predicted_score,
actual_ttft,actual_tps,tokens,calculated_latency,actual_latency,
calc_minus_pred,actual_minus_calc,actual_minus_pred,
cpu_norm,ram_norm,prompt_norm,feedback_success
```

**Purpose:** 
- Training log
- Analysis of prediction accuracy
- Both targets and actuals logged

**Side effect:** Updates A and b matrices **on device** (not saved to local files)

---

## 8. Thompson Sampler Interaction

### v5p train.sh

**Device interaction:** NONE during training

**Workflow:**
```
1. Run train.sh on host computer
2. Manually copy linucb_A.dat and linucb_B.dat to device
3. Thompson binary loads these at startup
```

**Result:** Device has **pre-initialized** A and b

---

### v6p train_thompson_sampler.py

**Device interaction:** CONTINUOUS

**Commands used:**

1. **Prediction (before inference):**
```bash
adb shell "thompson score <cpu> <ram> <plen> <tokens>"
# Returns: predicted latency score
# Uses current A^-1 b to predict
```

2. **Training (after inference):**
```bash
adb shell "thompson train <cpu> <ram> <plen> <ttft> <tps>"
# Updates: A += x×x^T, b += x×y
# No return value (just updates internal state)
```

**Result:** Device's A and b are **continuously updated** with each observation

---

## 9. Use Cases

### v5p train.sh - Best For:

✅ **Initial deployment** - Create warm-start from historical data  
✅ **Quick initialization** - Process 2913 points in ~1 minute  
✅ **Reproducible** - Same input → same output  
✅ **No device needed** - Pure computation  
✅ **Batch updates** - Update from large dataset at once  

**Typical scenario:**
> "We collected 3000 data points last week. Let's use them to initialize Thompson before deploying to production."

---

### v6p train_thompson_sampler.py - Best For:

✅ **Active training** - Systematically explore state space  
✅ **Continuous learning** - Update model with new observations  
✅ **Validation** - Verify model predictions vs reality  
✅ **Coverage** - Test all CPU/RAM combinations  
✅ **Real conditions** - Train under actual device behavior  

**Typical scenario:**
> "Thompson is already deployed with initialization. Now let's systematically train it across all load conditions to improve accuracy."

---

## 10. Mathematical Equivalence

### Both Compute the Same Thing!

**v5p (batch):**
$$A = I + \sum_{i=1}^{2913} x_i x_i^T$$
$$b = \sum_{i=1}^{2913} x_i y_i$$

**v6p (online):**
$$A_{\text{new}} = A_{\text{init}} + \sum_{i=1}^{867} x_i x_i^T$$
$$b_{\text{new}} = b_{\text{init}} + \sum_{i=1}^{867} x_i y_i$$

Where $A_{\text{init}}$ and $b_{\text{init}}$ likely came from v5p!

**Key insight:** v6p **continues** where v5p left off!

---

## 11. Typical Workflow

### Combined Usage (Recommended)

```
┌──────────────────────────────────────────────────────────┐
│ STEP 1: Offline Initialization (v5p)                    │
├──────────────────────────────────────────────────────────┤
│                                                          │
│  1. Collect historical data (host_harness)              │
│     → dataset.csv (2913 observations)                   │
│                                                          │
│  2. Run train.sh                                        │
│     → linucb_A.dat, linucb_B.dat                        │
│                                                          │
│  3. Deploy to device                                    │
│     → Thompson starts with warm initialization          │
│                                                          │
│  Time: ~2 minutes                                       │
└──────────────────────────────────────────────────────────┘
                           │
                           ▼
┌──────────────────────────────────────────────────────────┐
│ STEP 2: Online Refinement (v6p)                         │
├──────────────────────────────────────────────────────────┤
│                                                          │
│  1. Run train_thompson_sampler.py                       │
│     → Systematically test all load conditions           │
│     → Updates A, b on device incrementally              │
│     → Logs predictions vs actuals                       │
│                                                          │
│  2. Analyze results                                     │
│     → Check prediction accuracy                         │
│     → Identify problem areas                            │
│                                                          │
│  3. Continue training as needed                         │
│     → Can run multiple times                            │
│     → Each run refines the model further                │
│                                                          │
│  Time: ~4-8 hours per run                               │
└──────────────────────────────────────────────────────────┘
```

---

## 12. Key Differences Summary Table

| Aspect | v5p train.sh | v6p train_thompson_sampler.py |
|--------|--------------|------------------------------|
| **Type** | Offline batch | Online interactive |
| **Data source** | Historical CSV | Live device experiments |
| **Device interaction** | None | Continuous (ADB) |
| **Execution time** | ~1-2 minutes | ~4-8 hours |
| **Data points** | 2913 (existing) | 867 (new) |
| **Updates A, b** | Creates initial | Updates incrementally |
| **Output** | linucb_A.dat, linucb_B.dat | thompson_trainer_v1.csv |
| **Reproducible** | 100% (same input) | No (live device varies) |
| **Device needed** | No | Yes (must be connected) |
| **Load generators** | N/A (data already has loads) | Yes (actively sets loads) |
| **Predictions** | No (just training) | Yes (before each inference) |
| **Feature scaling** | Raw values | Normalized [0,1] |
| **When to use** | Initial deployment | Continuous improvement |
| **Can run offline** | Yes | No |
| **Validates model** | No | Yes (logs predictions) |

---

## 13. Code Structure Comparison

### v5p train.sh (Bash - ~200 lines)

```bash
# Simple bash script
# Single file, no dependencies

1. Read CSV
2. Loop through rows
3. Accumulate A += x×x^T, b += x×y
4. Write output files

# Pure computation, no I/O except file read/write
```

**Pros:** Simple, fast, no dependencies  
**Cons:** Limited functionality, no validation

---

### v6p train_thompson_sampler.py (Python - ~700 lines)

```python
# Complex Python application
# Multiple modules, heavy dependencies

1. Parse arguments
2. Initialize CSV output
3. For each load point:
   a. Start load generators (ADB)
   b. For each prompt:
      - Get CPU/RAM actual (ADB)
      - Predict latency (ADB thompson score)
      - Run inference (ADB llama.cpp)
      - Parse performance (ADB pull stats)
      - Train model (ADB thompson train)
      - Log everything to CSV
   c. Stop load generators (ADB)

# Heavy I/O, device management, error handling
```

**Pros:** Full-featured, validation, logging, flexible  
**Cons:** Complex, slow, requires device

---

## 14. When to Use Which?

### Use v5p train.sh when:

✅ You have a CSV file with historical data  
✅ You need to initialize Thompson before deployment  
✅ You want quick processing (minutes not hours)  
✅ You don't have device access  
✅ You want reproducible initialization  

### Use v6p train_thompson_sampler.py when:

✅ Thompson is already deployed with initialization  
✅ You want to systematically explore load space  
✅ You need to validate prediction accuracy  
✅ You want continuous model improvement  
✅ You have time for long training runs  
✅ Device is available for testing  

---

## Summary

### The Big Picture

**v5p train.sh:**
> "Here's 2913 historical observations. Initialize Thompson's A and b matrices so it starts smart."

**v6p train_thompson_sampler.py:**
> "Thompson is running. Let's systematically test it across 289 load conditions, updating its knowledge with 867 new observations."

### Relationship

They're **complementary**, not competitive:
- **v5p** provides the **foundation** (warm start)
- **v6p** provides **refinement** (continuous learning)

Together they implement **lifelong learning**:
1. Bootstrap from historical data (v5p)
2. Refine through active exploration (v6p)
3. Continuously improve with more data

🎯 **Result:** Thompson Sampler that starts smart and gets smarter over time!
