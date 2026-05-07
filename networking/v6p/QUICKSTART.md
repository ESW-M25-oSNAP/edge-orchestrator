# 🚀 Quick Start - Port Configuration Deployment

## TL;DR - Fast Track

```bash
# 1. Navigate to v6p directory
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p

# 2. Create config files (see below)
mkdir -p /tmp/mesh_configs
cd /tmp/mesh_configs
# Create phone1_config.json, phone2_config.json, etc. (templates in example_configs/)

# 3. Run automated deployment script
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p
./rebuild_and_deploy.sh

# 4. Test
adb -s <PHONE1_SERIAL> shell "cd /data/local/tmp/mesh_network && ./orchestrator device_config.json 'Test' 50"
```

---

## 📋 Complete Step-by-Step

### Step 1: Build Binaries

```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/build_system
./build_android.sh
```

**Output Location**: `build_system/build-android/`
- `mesh_node` - Mesh node daemon
- `orchestrator` - Orchestrator binary  
- `thompson` - ML solver

### Step 2: Create Configs

```bash
mkdir -p /tmp/mesh_configs
cd /tmp/mesh_configs
```

Copy templates from `networking/v6p/example_configs/` and edit with your:
- Device IPs (get with: `adb shell "ip addr show | grep 'inet '"`)
- Device names
- NPU availability
- Port ranges

**Port Assignment:**
- Device 1: 6001-6004
- Device 2: 7001-7004
- Device 3: 8001-8004

### Step 3: Deploy

**Option A: Automated Script (Recommended)**
```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p
./rebuild_and_deploy.sh
```

**Option B: Manual Deployment**
```bash
# Stop all
networking/v6p/deployment_scripts/stop_all.sh

# Deploy binaries
networking/v6p/deployment_scripts/deploy_all.sh

# Deploy configs manually
PHONE1=$(adb devices | grep device | awk 'NR==1{print $1}')
PHONE2=$(adb devices | grep device | awk 'NR==2{print $1}')
PHONE3=$(adb devices | grep device | awk 'NR==3{print $1}')

adb -s "$PHONE1" push /tmp/mesh_configs/phone1_config.json /data/local/tmp/mesh_network/device_config.json
adb -s "$PHONE2" push /tmp/mesh_configs/phone2_config.json /data/local/tmp/mesh_network/device_config.json
adb -s "$PHONE3" push /tmp/mesh_configs/phone3_config.json /data/local/tmp/mesh_network/device_config.json

# Start all
networking/v6p/deployment_scripts/start_all.sh
```

### Step 4: Verify

```bash
# Check processes
networking/v6p/deployment_scripts/status_all.sh

# Check logs for custom ports
adb -s <SERIAL> shell "cat /data/local/tmp/mesh_network/mesh_node.log | grep 'listener started'"
```

**Expected:**
```
[phone1] [INFO] Bid listener started on port 6001
[phone1] [INFO] Exec listener started on port 6004
[phone1] [INFO] Feedback listener started on port 6003
```

### Step 5: Test

```bash
# Get first device serial
PHONE1=$(adb devices | grep device | awk 'NR==1{print $1}')

# Run orchestrator
adb -s "$PHONE1" shell "cd /data/local/tmp/mesh_network && ./orchestrator device_config.json 'What is AI?' 100"
```

---

## 📁 File Structure

```
networking/v6p/
├── build_system/
│   ├── CMakeLists.txt           # Build configuration
│   ├── build_android.sh         # Build script
│   └── build-android/           # Build output (generated)
│       ├── mesh_node
│       ├── orchestrator
│       └── thompson
├── core_implementation/
│   ├── mesh_network.h           # Updated with port config
│   ├── mesh_network.cpp         # Updated with port config
│   ├── orchestrator_main.cpp
│   ├── mesh_node_main.cpp
│   └── thompson_solver.cpp
├── example_configs/             # Config templates
│   ├── device1_config.json
│   ├── device2_config.json
│   ├── device3_config.json
│   └── PORT_CONFIGURATION.md
├── deployment_scripts/
│   ├── deploy_all.sh            # Deploy binaries
│   ├── start_all.sh             # Start all nodes
│   ├── stop_all.sh              # Stop all nodes
│   └── status_all.sh            # Check status
├── rebuild_and_deploy.sh        # NEW: Automated deployment
├── REDEPLOYMENT_GUIDE.md        # Complete instructions
└── PORT_UPDATE_SUMMARY.md       # Technical changes
```

---

## ✅ Verification Checklist

- [ ] Build completes without errors
- [ ] All devices have binaries deployed
- [ ] Config files are valid JSON
- [ ] Each device has unique port range
- [ ] Mesh nodes start without "port in use" errors
- [ ] Logs show custom ports (not 5001-5004)
- [ ] Orchestrator receives bids from peers
- [ ] Full orchestration completes successfully

---

## 🆘 Quick Troubleshooting

**Build fails:**
```bash
export ANDROID_NDK_HOME=/path/to/your/ndk
cd build_system && rm -rf build-android && ./build_android.sh
```

**Port conflicts:**
```bash
# Kill all processes
adb devices | grep device | awk '{print $1}' | while read S; do
    adb -s "$S" shell "pkill -9 mesh_node; pkill -9 orchestrator"
done
```

**No bids received:**
```bash
# Check if peers are running
adb devices | grep device | awk '{print $1}' | while read S; do
    adb -s "$S" shell "ps | grep mesh_node"
done

# Check peer IPs in config
adb -s <SERIAL> shell "cat /data/local/tmp/mesh_network/device_config.json"
```

**Config not loading:**
```bash
# Validate JSON
python3 -m json.tool /tmp/mesh_configs/phone1_config.json

# Re-push config
adb -s <SERIAL> push /tmp/mesh_configs/phone1_config.json /data/local/tmp/mesh_network/device_config.json
```

---

## 📚 Documentation

- **`REDEPLOYMENT_GUIDE.md`** - Detailed deployment instructions
- **`PORT_UPDATE_SUMMARY.md`** - Technical code changes
- **`example_configs/PORT_CONFIGURATION.md`** - Port configuration guide
- **`example_configs/device*.json`** - Config templates

---

## 💡 Tips

1. **Always validate configs** before deploying:
   ```bash
   python3 -m json.tool config.json > /dev/null && echo "Valid" || echo "Invalid"
   ```

2. **Monitor logs in real-time** during tests:
   ```bash
   adb -s <SERIAL> shell "tail -f /data/local/tmp/mesh_network/orchestrator.log"
   ```

3. **Use port ranges** for easy identification:
   - 6xxx = Device 1
   - 7xxx = Device 2
   - 8xxx = Device 3

4. **Document your setup** - keep a spreadsheet of device IPs and port assignments

5. **Test incrementally**:
   - First with 2 devices
   - Then add third device
   - Verify at each step

---

## 🎯 Success Indicators

When everything works correctly:
- ✅ Build completes in ~30 seconds
- ✅ Deployment takes ~1 minute for 3 devices
- ✅ All mesh nodes start within 5 seconds
- ✅ Logs show unique ports per device
- ✅ Orchestration completes in 10-60 seconds depending on device
- ✅ No error messages in logs

---

## 🚀 Next Steps After Deployment

1. **Run performance tests** from `tests/` directory
2. **Monitor training** - Thompson sampling improves over time
3. **Scale up** - add more devices with new port ranges
4. **Optimize** - tune timeout values based on network latency

Good luck! 🎉
