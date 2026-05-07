# Redeployment and Testing Guide

## Complete Step-by-Step Instructions for Port Configuration Update

---

## 📋 Prerequisites

- Access to all devices (phone1, phone2, phone3, etc.)
- ADB installed and working
- Devices on same network with known IP addresses
- Source code updated with port configuration changes

---

## 🔧 Step 1: Recompile on Development Machine

### 1.1 Navigate to source directory
```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/core_implementation
```

### 1.2 Clean previous builds
```bash
make clean
```

### 1.3 Recompile with updated code
```bash
make
```

### 1.4 Verify binaries were created
```bash
ls -lh orchestrator_main mesh_node_main thompson
```

Expected output:
```
-rwxr-xr-x 1 user user 2.1M Feb  9 10:30 orchestrator_main
-rwxr-xr-x 1 user user 1.8M Feb  9 10:30 mesh_node_main
-rwxr-xr-x 1 user user 1.2M Feb  9 10:30 thompson
```

---

## 📱 Step 2: Create Device-Specific Configurations

### 2.1 Determine your device setup

Example 3-device setup:
- **phone1**: 192.168.1.101 (has NPU) - Ports 6001-6004
- **phone2**: 192.168.1.102 (no NPU)  - Ports 7001-7004
- **phone3**: 192.168.1.103 (has NPU) - Ports 8001-8004

### 2.2 Create config files locally

Create `phone1_config.json`:
```bash
cat > /tmp/phone1_config.json << 'EOF'
{
  "device_name": "phone1",
  "has_npu": true,
  "bid_listen_port": 6001,
  "response_listen_port": 6002,
  "feedback_listen_port": 6003,
  "exec_listen_port": 6004,
  "peers": [
    {
      "name": "phone2",
      "ip": "192.168.1.102",
      "bid_port": 7001,
      "response_port": 7002,
      "feedback_port": 7003,
      "exec_port": 7004
    },
    {
      "name": "phone3",
      "ip": "192.168.1.103",
      "bid_port": 8001,
      "response_port": 8002,
      "feedback_port": 8003,
      "exec_port": 8004
    }
  ]
}
EOF
```

Create `phone2_config.json`:
```bash
cat > /tmp/phone2_config.json << 'EOF'
{
  "device_name": "phone2",
  "has_npu": false,
  "bid_listen_port": 7001,
  "response_listen_port": 7002,
  "feedback_listen_port": 7003,
  "exec_listen_port": 7004,
  "peers": [
    {
      "name": "phone1",
      "ip": "192.168.1.101",
      "bid_port": 6001,
      "response_port": 6002,
      "feedback_port": 6003,
      "exec_port": 6004
    },
    {
      "name": "phone3",
      "ip": "192.168.1.103",
      "bid_port": 8001,
      "response_port": 8002,
      "feedback_port": 8003,
      "exec_port": 8004
    }
  ]
}
EOF
```

Create `phone3_config.json`:
```bash
cat > /tmp/phone3_config.json << 'EOF'
{
  "device_name": "phone3",
  "has_npu": true,
  "bid_listen_port": 8001,
  "response_listen_port": 8002,
  "feedback_listen_port": 8003,
  "exec_listen_port": 8004,
  "peers": [
    {
      "name": "phone1",
      "ip": "192.168.1.101",
      "bid_port": 6001,
      "response_port": 6002,
      "feedback_port": 6003,
      "exec_port": 6004
    },
    {
      "name": "phone2",
      "ip": "192.168.1.102",
      "bid_port": 7001,
      "response_port": 7002,
      "feedback_port": 7003,
      "exec_port": 7004
    }
  ]
}
EOF
```

---

## 📤 Step 3: Deploy to Phone 1

### 3.1 Connect to phone1
```bash
# List connected devices
adb devices

# If multiple devices, use specific serial
export PHONE1_SERIAL="<phone1_serial_number>"
alias adb1="adb -s $PHONE1_SERIAL"
```

### 3.2 Stop any running processes
```bash
adb1 shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main"
```

### 3.3 Push updated binaries
```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/core_implementation

adb1 push orchestrator_main /data/local/tmp/mesh_network/
adb1 push mesh_node_main /data/local/tmp/mesh_network/
adb1 push thompson /data/local/tmp/
```

### 3.4 Push configuration
```bash
adb1 push /tmp/phone1_config.json /data/local/tmp/mesh_network/device_config.json
```

### 3.5 Set permissions
```bash
adb1 shell "chmod +x /data/local/tmp/mesh_network/orchestrator_main"
adb1 shell "chmod +x /data/local/tmp/mesh_network/mesh_node_main"
adb1 shell "chmod +x /data/local/tmp/thompson"
```

### 3.6 Verify deployment
```bash
adb1 shell "ls -lh /data/local/tmp/mesh_network/"
```

---

## 📤 Step 4: Deploy to Phone 2

### 4.1 Connect to phone2
```bash
export PHONE2_SERIAL="<phone2_serial_number>"
alias adb2="adb -s $PHONE2_SERIAL"
```

### 4.2 Stop any running processes
```bash
adb2 shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main"
```

### 4.3 Push binaries and config
```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/core_implementation

adb2 push orchestrator_main /data/local/tmp/mesh_network/
adb2 push mesh_node_main /data/local/tmp/mesh_network/
adb2 push thompson /data/local/tmp/
adb2 push /tmp/phone2_config.json /data/local/tmp/mesh_network/device_config.json
```

### 4.4 Set permissions
```bash
adb2 shell "chmod +x /data/local/tmp/mesh_network/orchestrator_main"
adb2 shell "chmod +x /data/local/tmp/mesh_network/mesh_node_main"
adb2 shell "chmod +x /data/local/tmp/thompson"
```

---

## 📤 Step 5: Deploy to Phone 3

### 5.1 Connect to phone3
```bash
export PHONE3_SERIAL="<phone3_serial_number>"
alias adb3="adb -s $PHONE3_SERIAL"
```

### 5.2 Stop, push, and set permissions (same as above)
```bash
adb3 shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main"

cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/core_implementation
adb3 push orchestrator_main /data/local/tmp/mesh_network/
adb3 push mesh_node_main /data/local/tmp/mesh_network/
adb3 push thompson /data/local/tmp/
adb3 push /tmp/phone3_config.json /data/local/tmp/mesh_network/device_config.json

adb3 shell "chmod +x /data/local/tmp/mesh_network/orchestrator_main"
adb3 shell "chmod +x /data/local/tmp/mesh_network/mesh_node_main"
adb3 shell "chmod +x /data/local/tmp/thompson"
```

---

## ✅ Step 6: Verification Tests

### 6.1 Test Configuration Loading

#### Test Phone1
```bash
adb1 shell "cd /data/local/tmp/mesh_network && ./mesh_node_main device_config.json" &
sleep 2
adb1 shell "cat /data/local/tmp/mesh_network/mesh_node.log | tail -20"
```

Expected output should include:
```
Bid listener started on port 6001
Exec listener started on port 6004
Feedback listener started on port 6003
```

Stop it:
```bash
adb1 shell "pkill mesh_node_main"
```

#### Test Phone2
```bash
adb2 shell "cd /data/local/tmp/mesh_network && ./mesh_node_main device_config.json" &
sleep 2
adb2 shell "cat /data/local/tmp/mesh_network/mesh_node.log | tail -20"
```

Expected:
```
Bid listener started on port 7001
Exec listener started on port 7004
Feedback listener started on port 7003
```

Stop it:
```bash
adb2 shell "pkill mesh_node_main"
```

### 6.2 Test Port Binding (No Conflicts)

```bash
# Start all mesh nodes simultaneously
adb1 shell "cd /data/local/tmp/mesh_network && nohup ./mesh_node_main device_config.json > /dev/null 2>&1 &"
adb2 shell "cd /data/local/tmp/mesh_network && nohup ./mesh_node_main device_config.json > /dev/null 2>&1 &"
adb3 shell "cd /data/local/tmp/mesh_network && nohup ./mesh_node_main device_config.json > /dev/null 2>&1 &"

# Wait a moment
sleep 3

# Check if all are running (no port conflicts)
adb1 shell "ps | grep mesh_node_main"
adb2 shell "ps | grep mesh_node_main"
adb3 shell "ps | grep mesh_node_main"

# Check logs for errors
adb1 shell "cat /data/local/tmp/mesh_network/mesh_node.log | grep -i error"
adb2 shell "cat /data/local/tmp/mesh_network/mesh_node.log | grep -i error"
adb3 shell "cat /data/local/tmp/mesh_network/mesh_node.log | grep -i error"
```

**Success**: All three processes running, no "port already in use" errors

### 6.3 Test Network Connectivity

From your development machine, test if ports are reachable:

```bash
# Test phone1 ports
nc -zv 192.168.1.101 6001 6002 6003 6004

# Test phone2 ports
nc -zv 192.168.1.102 7001 7002 7003 7004

# Test phone3 ports
nc -zv 192.168.1.103 8001 8002 8003 8004
```

If connections fail, check firewall/iptables on devices.

---

## 🚀 Step 7: Integration Test

### 7.1 Ensure all mesh nodes are running

```bash
# Start/restart all mesh nodes
adb1 shell "pkill mesh_node_main; cd /data/local/tmp/mesh_network && nohup ./mesh_node_main device_config.json > /dev/null 2>&1 &"
adb2 shell "pkill mesh_node_main; cd /data/local/tmp/mesh_network && nohup ./mesh_node_main device_config.json > /dev/null 2>&1 &"
adb3 shell "pkill mesh_node_main; cd /data/local/tmp/mesh_network && nohup ./mesh_node_main device_config.json > /dev/null 2>&1 &"

sleep 3
```

### 7.2 Run orchestrator from phone1

```bash
adb1 shell "cd /data/local/tmp/mesh_network && ./orchestrator_main device_config.json 'What is artificial intelligence?' 100"
```

### 7.3 Monitor logs during execution

In separate terminals:

```bash
# Terminal 1 - Phone1 logs
adb1 shell "tail -f /data/local/tmp/mesh_network/orchestrator.log"

# Terminal 2 - Phone2 logs  
adb2 shell "tail -f /data/local/tmp/mesh_network/mesh_node.log"

# Terminal 3 - Phone3 logs
adb3 shell "tail -f /data/local/tmp/mesh_network/mesh_node.log"
```

### 7.4 Expected Output Sequence

**Phone1 (Orchestrator) Log:**
```
[phone1] [INFO] Broadcasting bid requests to 2 peer(s)
[phone1] [INFO] ✓ Bid request sent to phone2 (192.168.1.102:7001)
[phone1] [INFO] ✓ Bid request sent to phone3 (192.168.1.103:8001)
[phone1] [INFO] [ORCH] Listening for bid responses on port 6002
[phone1] [INFO] [ORCH] Received bid from phone2 | Score: 3.45 | Tokens: 250
[phone1] [INFO] [ORCH] Received bid from phone3 | Score: 2.10 | Tokens: 250
[phone1] [INFO] ✓ Winner: phone3 (score: 2.10)
```

**Phone2 (Mesh Node) Log:**
```
[phone2] [INFO] Received bid request from phone1
[phone2] [INFO] [BID] Calculated score: 3.45 | CPU: 25% | RAM: 60% | Tokens: 250
[phone2] [INFO] Bid sent successfully to 192.168.1.101:6002
```

**Phone3 (Mesh Node) Log:**
```
[phone3] [INFO] Received bid request from phone1
[phone3] [INFO] [BID] Calculated score: 2.10 | CPU: 15% | RAM: 40% | Tokens: 250
[phone3] [INFO] Bid sent successfully to 192.168.1.101:6002
[phone3] [INFO] Executing prompt in CPU mode (Validation Mode)
```

### 7.5 Verify Port Communication

Check that specific ports were used:
```bash
# On phone1, check orchestrator.log for port confirmations
adb1 shell "grep -E 'port [0-9]+' /data/local/tmp/mesh_network/orchestrator.log"
```

Should show custom ports (6001-6004, 7001-7004, 8001-8004), NOT default 5001-5004.

---

## 🔍 Step 8: Troubleshooting Tests

### Test 1: Port Conflict Detection

Try to start a second mesh_node_main on phone1 (should fail):
```bash
adb1 shell "cd /data/local/tmp/mesh_network && ./mesh_node_main device_config.json 2>&1 | head -10"
```

Expected error:
```
ERROR: Failed to start bid listener on port 6001
```

### Test 2: Cross-Device Communication

Test if phone1 can connect to phone2's ports:
```bash
adb1 shell "echo 'TEST' | nc 192.168.1.102 7001 -w 1"
```

### Test 3: Orchestration from Different Device

Run orchestrator from phone2:
```bash
adb2 shell "cd /data/local/tmp/mesh_network && ./orchestrator_main device_config.json 'Test from phone2' 50"
```

Check phone2 listens on 7002 and connects to phone1:6001 and phone3:8001.

---

## 📊 Step 9: Performance Verification

### Run Multiple Tests

```bash
# Test 1: Short prompt
adb1 shell "cd /data/local/tmp/mesh_network && ./orchestrator_main device_config.json 'Hello' 20"

# Test 2: Medium prompt
adb1 shell "cd /data/local/tmp/mesh_network && ./orchestrator_main device_config.json 'Explain quantum computing' 100"

# Test 3: Long prompt
adb1 shell "cd /data/local/tmp/mesh_network && ./orchestrator_main device_config.json 'Write a detailed essay about machine learning applications' 200"
```

### Check for Port Reuse

After each test, verify ports are properly released:
```bash
adb1 shell "netstat -tulpn 2>/dev/null | grep -E '(6001|6002|6003|6004)'"
```

---

## ✨ Success Criteria

✅ All binaries deployed successfully to all devices  
✅ All devices load config files without errors  
✅ Each device binds to its unique port range  
✅ No "port already in use" errors  
✅ Mesh nodes can receive bid requests on custom ports  
✅ Orchestrator receives bid responses on custom port  
✅ Execution requests reach correct device ports  
✅ Logs show custom port numbers (not 5001-5004)  
✅ Multiple orchestration runs complete successfully  
✅ Devices can orchestrate from any node in mesh  

---

## 🛠️ Quick Deployment Script

Save this as `deploy_all.sh`:

```bash
#!/bin/bash

# Quick deployment script for all devices
set -e

PHONE1_SERIAL="<your_phone1_serial>"
PHONE2_SERIAL="<your_phone2_serial>"
PHONE3_SERIAL="<your_phone3_serial>"

echo "=== Compiling binaries ==="
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/core_implementation
make clean && make

echo "=== Stopping all processes ==="
adb -s $PHONE1_SERIAL shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main" || true
adb -s $PHONE2_SERIAL shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main" || true
adb -s $PHONE3_SERIAL shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main" || true

echo "=== Deploying to Phone 1 ==="
adb -s $PHONE1_SERIAL push orchestrator_main /data/local/tmp/mesh_network/
adb -s $PHONE1_SERIAL push mesh_node_main /data/local/tmp/mesh_network/
adb -s $PHONE1_SERIAL push thompson /data/local/tmp/
adb -s $PHONE1_SERIAL push /tmp/phone1_config.json /data/local/tmp/mesh_network/device_config.json
adb -s $PHONE1_SERIAL shell "chmod +x /data/local/tmp/mesh_network/* /data/local/tmp/thompson"

echo "=== Deploying to Phone 2 ==="
adb -s $PHONE2_SERIAL push orchestrator_main /data/local/tmp/mesh_network/
adb -s $PHONE2_SERIAL push mesh_node_main /data/local/tmp/mesh_network/
adb -s $PHONE2_SERIAL push thompson /data/local/tmp/
adb -s $PHONE2_SERIAL push /tmp/phone2_config.json /data/local/tmp/mesh_network/device_config.json
adb -s $PHONE2_SERIAL shell "chmod +x /data/local/tmp/mesh_network/* /data/local/tmp/thompson"

echo "=== Deploying to Phone 3 ==="
adb -s $PHONE3_SERIAL push orchestrator_main /data/local/tmp/mesh_network/
adb -s $PHONE3_SERIAL push mesh_node_main /data/local/tmp/mesh_network/
adb -s $PHONE3_SERIAL push thompson /data/local/tmp/
adb -s $PHONE3_SERIAL push /tmp/phone3_config.json /data/local/tmp/mesh_network/device_config.json
adb -s $PHONE3_SERIAL shell "chmod +x /data/local/tmp/mesh_network/* /data/local/tmp/thompson"

echo "=== Starting mesh nodes ==="
adb -s $PHONE1_SERIAL shell "cd /data/local/tmp/mesh_network && nohup ./mesh_node_main device_config.json > /dev/null 2>&1 &"
adb -s $PHONE2_SERIAL shell "cd /data/local/tmp/mesh_network && nohup ./mesh_node_main device_config.json > /dev/null 2>&1 &"
adb -s $PHONE3_SERIAL shell "cd /data/local/tmp/mesh_network && nohup ./mesh_node_main device_config.json > /dev/null 2>&1 &"

sleep 3

echo "=== Verification ==="
echo "Phone1 processes:"
adb -s $PHONE1_SERIAL shell "ps | grep mesh_node_main"
echo "Phone2 processes:"
adb -s $PHONE2_SERIAL shell "ps | grep mesh_node_main"
echo "Phone3 processes:"
adb -s $PHONE3_SERIAL shell "ps | grep mesh_node_main"

echo ""
echo "✅ Deployment complete!"
echo ""
echo "Test with:"
echo "adb -s $PHONE1_SERIAL shell \"cd /data/local/tmp/mesh_network && ./orchestrator_main device_config.json 'What is AI?' 50\""
```

Make executable and run:
```bash
chmod +x deploy_all.sh
./deploy_all.sh
```

---

## 📝 Notes

- Replace `<phone_serial_number>` with actual device serials from `adb devices`
- Adjust IP addresses to match your network configuration
- Port ranges can be customized as needed
- Ensure devices remain connected during deployment
- Monitor logs actively during first few tests

---

## 🆘 Common Issues

**Issue**: "Failed to bind listener on port XXXX"  
**Solution**: Another process is using that port. Run `pkill mesh_node_main` or choose different port.

**Issue**: "Connection timeout to device"  
**Solution**: Check network connectivity, firewall rules, and verify peer IP addresses in config.

**Issue**: "No bids received"  
**Solution**: Ensure mesh nodes are running before orchestrator starts. Check peer ports in config.

**Issue**: Config not loaded  
**Solution**: Verify JSON syntax is valid. Use `cat device_config.json | python -m json.tool` to validate.

Good luck! 🚀
