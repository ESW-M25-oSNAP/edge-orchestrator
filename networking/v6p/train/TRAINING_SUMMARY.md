# Thompson Sampler Training - Summary

## What Was Created

This package provides a complete Thompson Sampler training system for v6p:

### Main Script
- **`train_thompson_sampler.py`** - Primary training script
  - Iterates through CPU/RAM load combinations
  - Runs prompts at each load point
  - Collects actual latency (TTFT, TPS)
  - Performs Thompson Sampler feedback training
  - Logs all results to CSV

### Documentation
- **`THOMPSON_TRAINING_README.md`** - Complete documentation
  - Detailed usage instructions
  - Parameter reference
  - Output format specification
  - Troubleshooting guide
  
- **`QUICK_START_TRAINING.sh`** - Quick start guide
  - Step-by-step getting started
  - Common commands
  - Troubleshooting tips

- **`example_training_runs.sh`** - Example commands
  - Quick test (15 min)
  - Medium coverage (2 hours)
  - Full training (10 hours)
  - Custom scenarios

## Key Features

### 1. Systematic Load Variation
```python
for cpu in [1, 7, 13, ..., 97]:  # Steps of 6%
    for ram in [1, 7, 13, ..., 97]:  # Steps of 6%
        # Start loadgen and ramload
        # Run all prompts
        # Perform feedback training
```

### 2. Real Performance Metrics
- Measures actual TTFT (Time to First Token)
- Measures actual TPS (Tokens Per Second)
- Collects actual CPU/RAM load during execution
- Normalizes features for Thompson Sampler

### 3. Feedback Loop
```bash
thompson train <cpu_norm> <ram_norm> <prompt_norm> <actual_ttft> <actual_tps>
```
Updates Thompson Sampler knowledge matrices on device.

### 4. Comprehensive Logging
CSV output includes:
- Load targets vs actual measurements
- Prompt details
- Performance metrics
- Normalized features
- Feedback success status

## Usage Examples

### Quick Test (Recommended First)
```bash
./train_thompson_sampler.py \
  --cpu-start 10 --cpu-end 50 --cpu-step 20 \
  --ram-start 10 --ram-end 50 --ram-step 20 \
  --output quick_test.csv
```
Duration: ~15 minutes, 27 iterations

### Full Training
```bash
./train_thompson_sampler.py --output full_training.csv
```
Duration: ~10 hours, 867 iterations

### Background Training
```bash
nohup ./train_thompson_sampler.py > training.log 2>&1 &
tail -f training.log
```

## Integration with Existing System

### Based On
- **`host_harness_final.py`** pattern from data_collection/
  - Load variation loop
  - LLM execution
  - Performance parsing
  
### Integrated With
- **Thompson Sampler** (`/data/local/tmp/thompson`)
  - `thompson score` - Get prediction score
  - `thompson train` - Update knowledge matrices
  
- **v6p Mesh Network**
  - Uses same thompson binary as orchestration
  - Training improves real orchestration decisions

### Uses Prompts From
- **RQ2** folder (symlinks to RQ1/prompt_list.txt)
  - HR data analysis
  - Compensation analysis
  - Meeting minutes summarization

## Output Example

```csv
iteration,cpu_load_target,ram_load_target,cpu_load_actual,ram_load_actual,prompt_number,prompt_length,prompt_preview,tokens,ttft_sec,stream_speed_tps,cpu_norm,ram_norm,prompt_norm,feedback_success
1,1,1,3.45,2.78,1,287,Act as a Senior HR Data Analyst...,156,2.345,18.42,0.0345,0.0278,0.574,Yes
2,1,1,3.21,2.89,2,312,Act as a Senior HR Compensation...,178,2.678,17.89,0.0321,0.0289,0.624,Yes
...
```

## Workflow Diagram

```
┌─────────────────────────────────────────────────────────────┐
│                     Training Loop                           │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  for each CPU/RAM load combination:                        │
│                                                             │
│    1. Start loadgen(cpu%) and ramload(ram%)               │
│    2. Wait for stabilization (3s)                         │
│                                                             │
│    for each prompt:                                        │
│                                                             │
│      3. Measure actual CPU/RAM load                       │
│      4. Run llama-cli with prompt                         │
│      5. Parse performance metrics                          │
│         └─> TTFT, TPS, tokens                             │
│                                                             │
│      6. Normalize features                                 │
│         ├─> cpu_norm = cpu_actual / 100                   │
│         ├─> ram_norm = ram_actual / 100                   │
│         └─> prompt_norm = len(prompt) / 500               │
│                                                             │
│      7. Thompson Sampler Feedback                          │
│         └─> thompson train <cpu_norm> <ram_norm>          │
│                            <prompt_norm>                   │
│                            <actual_ttft>                   │
│                            <actual_tps>                    │
│                                                             │
│      8. Log to CSV                                         │
│                                                             │
│    9. Stop load generators                                 │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

## Benefits

### 1. Improved Predictions
Thompson Sampler learns from actual device performance under various load conditions.

### 2. Better Orchestration
More accurate latency predictions → better device selection in mesh network.

### 3. Adaptive Learning
Continuous improvement as more training data is collected.

### 4. Device-Specific
Can train separately for each device, capturing individual characteristics.

## Next Steps

1. **Initial Training**: Run quick test to verify setup
2. **Full Training**: Run overnight for comprehensive coverage
3. **Validation**: Test orchestration with trained matrices
4. **Re-training**: Periodic re-training as workload patterns change
5. **Multi-Device**: Repeat for all devices in mesh network

## Files Location

```
networking/v6p/
├── train_thompson_sampler.py          # Main training script
├── THOMPSON_TRAINING_README.md        # Full documentation
├── QUICK_START_TRAINING.sh            # Quick start guide
├── example_training_runs.sh           # Example commands
└── tests/
    ├── RQ1/
    │   └── prompt_list.txt            # Prompts used for training
    └── RQ2/
        └── prompt_list.txt → ../RQ1/  # Symlink to RQ1 prompts
```

## Technical Details

### Thompson Sampler Interface
```cpp
bool thompsonUCBSolver::train(
    float cpu_norm,      // 0.0-1.0
    float ram_norm,      // 0.0-1.0
    float prompt_norm,   // 0.0-1.0
    float actual_ttft,   // seconds
    float actual_speed   // tokens/sec
)
```

### Feature Normalization
- **CPU**: `cpu_norm = cpu_percent / 100.0`
- **RAM**: `ram_norm = ram_percent / 100.0`
- **Prompt**: `prompt_norm = min(len(prompt) / 500.0, 1.0)`

### Metrics Collected
- **TTFT**: Time to first token (seconds)
- **TPS**: Tokens per second (streaming speed)
- **Tokens**: Total tokens generated
- **Load**: Actual CPU/RAM at execution time

## Credits

Based on:
- `host_harness_final.py` from data_collection/
- Thompson Sampler integration from v6p mesh network
- Prompt patterns from RQ1/RQ2 experiments

Created: February 4, 2026
Version: 1.0
