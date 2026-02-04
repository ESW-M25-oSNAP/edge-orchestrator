# Thompson Deployment Fix - February 4, 2026

## Issue
Thompson binary failed to run on device with error:
```
CANNOT LINK EXECUTABLE "data/local/tmp/thompson": library "libc++_shared.so" not found
```

## Root Cause
The Thompson binary requires `libc++_shared.so` (C++ Standard Library) which was not available in `/data/local/tmp/`.

## Solution
Deploy Thompson binary to the llama.cpp directory which already has the required C++ libraries.

### Changes Made

1. **Created deployment script:** `/networking/v6p/build_system/deploy_thompson.sh`
   - Pushes thompson binary to `/data/local/tmp/cppllama-bundle/llama.cpp/`
   - Creates symlink in `/data/local/tmp/` for convenience
   - Uses existing C++ libraries in llama.cpp's `build/bin/` directory

2. **Updated training script:** `/networking/v6p/train/train_thompson_sampler.py`
   - Updated `THOMPSON_BIN` path to full location
   - Updated `thompson_predict()` to use correct LD_LIBRARY_PATH
   - Updated `thompson_feedback()` to use correct LD_LIBRARY_PATH

### Deployment Commands

```bash
# Build the binary
cd networking/v6p/build_system
./build_android.sh

# Deploy to device
./deploy_thompson.sh

# Test
adb shell 'cd /data/local/tmp/cppllama-bundle/llama.cpp && export LD_LIBRARY_PATH=./build/bin:$LD_LIBRARY_PATH && ./thompson score 0.5 0.5 0.200 150'
```

### Test Results

```bash
$ adb shell 'cd /data/local/tmp/cppllama-bundle/llama.cpp && export LD_LIBRARY_PATH=./build/bin:$LD_LIBRARY_PATH && ./thompson score 0.5 0.5 0.200 150'
26.169215
```

✓ Thompson binary working with new jan2026 warm start values!

### File Locations

**On Device:**
- Binary: `/data/local/tmp/cppllama-bundle/llama.cpp/thompson`
- Symlink: `/data/local/tmp/thompson` → `/data/local/tmp/cppllama-bundle/llama.cpp/thompson`
- State file: `/data/local/tmp/thompson_state.dat`
- Libraries: `/data/local/tmp/cppllama-bundle/llama.cpp/build/bin/`

**On Host:**
- Source: `/networking/v6p/core_implementation/thompson_solver.cpp`
- Build dir: `/networking/v6p/build_system/build-android/`
- Deploy script: `/networking/v6p/build_system/deploy_thompson.sh`
- Training script: `/networking/v6p/train/train_thompson_sampler.py`

### Usage in Training Script

The training script now correctly runs Thompson commands with:

```bash
cd /data/local/tmp/cppllama-bundle/llama.cpp
export LD_LIBRARY_PATH=./build/bin:$LD_LIBRARY_PATH
./thompson score <cpu> <ram> <prompt_len>
./thompson train <cpu> <ram> <prompt_len> <ttft> <tps>
```

### Next Steps

Ready for training with new warm start values:

```bash
cd networking/v6p/train
./train_thompson_sampler.py --cpu-start 25 --cpu-end 25 --ram-start 50 --ram-end 50
```

## Status: ✅ RESOLVED

Thompson Sampler deployed successfully with new jan2026 initialization values and working on device.

