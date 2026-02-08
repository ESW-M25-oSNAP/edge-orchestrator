# Redeployment and Testing Guide

## Complete Redeployment Instructions

### Prerequisites
- ADB installed and devices connected
- All devices accessible via ADB
- Network connectivity between devices established

---

## Step 1: Prepare Configuration Files

### 1.1 Create Device-Specific Configs

**For Device 1 (e.g., phone1):**
```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/example_configs
```

Edit or verify `device1_config.json`:
```json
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
      "ip": "192.168.1.XXX",
      "bid_port": 7001,
      "response_port": 7002,
      "feedback_port": 7003,
      "exec_port": 7004
    },
    {
      "name": "phone3",
      "ip": "192.168.1.XXX",
      "bid_port": 8001,
      "response_port": 8002,
      "feedback_port": 8003,
      "exec_port": 8004
    }
  ]
}
```

**Important**: Replace `192.168.1.XXX` with actual device IPs!

### 1.2 Get Device IP Addresses

For each device, find its IP:
```bash
# For Device 1 (phone1)
adb -s DEVICE1_SERIAL shell ip addr show wlan0 | grep "inet " | awk '{print $2}' | cut -d/ -f1

# For Device 2 (phone2)
adb -s DEVICE2_SERIAL shell ip addr show wlan0 | grep "inet " | awk '{print $2}' | cut -d/ -f1

# For Device 3 (phone3)
adb -s DEVICE3_SERIAL shell ip addr show wlan0 | grep "inet " | awk '{print $2}' | cut -d/ -f1
```

Update all config files with these IPs.

---

## Step 2: Recompile Binaries

### 2.1 Clean and Rebuild
```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/core_implementation

# Clean old builds
make clean

# Rebuild everything
make
```

### 2.2 Verify Compilation
Check that all binaries were created:
```bash
ls -lh orchestrator_main mesh_node_main thompson
```

Expected output:
```
-rwxr-xr-x 1 user user 2.3M Feb 8 12:00 orchestrator_main
-rwxr-xr-x 1 user user 2.1M Feb 8 12:00 mesh_node_main
-rwxr-xr-x 1 user user 1.8M Feb 8 12:00 thompson
```

---

## Step 3: Deploy to Devices

### 3.1 Set Device Serial Numbers
```bash
# Get connected devices
adb devices -l

# Set environment variables for easier management
export DEVICE1="SERIAL_NUMBER_1"
export DEVICE2="SERIAL_NUMBER_2"
export DEVICE3="SERIAL_NUMBER_3"
```

### 3.2 Push Binaries to Each Device

**Device 1 (phone1):**
```bash
cd /home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/core_implementation

# Push binaries
adb -s $DEVICE1 push orchestrator_main /data/local/tmp/mesh_network/
adb -s $DEVICE1 push mesh_node_main /data/local/tmp/mesh_network/
adb -s $DEVICE1 push thompson /data/local/tmp/

# Push config
adb -s $DEVICE1 push ../example_configs/device1_config.json /data/local/tmp/mesh_network/device_config.json

# Set permissions
adb -s $DEVICE1 shell chmod +x /data/local/tmp/mesh_network/orchestrator_main
adb -s $DEVICE1 shell chmod +x /data/local/tmp/mesh_network/mesh_node_main
adb -s $DEVICE1 shell chmod +x /data/local/tmp/thompson
```

**Device 2 (phone2):**
```bash
# Push binaries
adb -s $DEVICE2 push orchestrator_main /data/local/tmp/mesh_network/
adb -s $DEVICE2 push mesh_node_main /data/local/tmp/mesh_network/
adb -s $DEVICE2 push thompson /data/local/tmp/

# Push config (with device2 config!)
adb -s $DEVICE2 push ../example_configs/device2_config.json /data/local/tmp/mesh_network/device_config.json

# Set permissions
adb -s $DEVICE2 shell chmod +x /data/local/tmp/mesh_network/orchestrator_main
adb -s $DEVICE2 shell chmod +x /data/local/tmp/mesh_network/mesh_node_main
adb -s $DEVICE2 shell chmod +x /data/local/tmp/thompson
```

**Device 3 (phone3):**
```bash
# Push binaries
adb -s $DEVICE3 push orchestrator_main /data/local/tmp/mesh_network/
adb -s $DEVICE3 push mesh_node_main /data/local/tmp/mesh_network/
adb -s $DEVICE3 push thompson /data/local/tmp/

# Push config (with device3 config!)
adb -s $DEVICE3 push ../example_configs/device3_config.json /data/local/tmp/mesh_network/device_config.json

# Set permissions
adb -s $DEVICE3 shell chmod +x /data/local/tmp/mesh_network/orchestrator_main
adb -s $DEVICE3 shell chmod +x /data/local/tmp/mesh_network/mesh_node_main
adb -s $DEVICE3 shell chmod +x /data/local/tmp/thompson
```

### 3.3 Automated Deployment Script

Create a deployment script to make this easier:

```bash
nano deploy_all.sh
```

Paste this content:
```bash
#!/bin/bash

# Device serial numbers
DEVICE1="YOUR_DEVICE1_SERIAL"
DEVICE2="YOUR_DEVICE2_SERIAL"
DEVICE3="YOUR_DEVICE3_SERIAL"

CORE_DIR="/home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/core_implementation"
CONFIG_DIR="/home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/example_configs"

echo "=== Building binaries ==="
cd $CORE_DIR
make clean && make

if [ $? -ne 0 ]; then
    echo "Build failed!"
    exit 1
fi

deploy_to_device() {
    local DEVICE=$1
    local CONFIG=$2
    local NAME=$3
    
    echo "=== Deploying to $NAME ($DEVICE) ==="
    
    # Kill existing processes
    adb -s $DEVICE shell "pkill -9 orchestrator_main || true"
    adb -s $DEVICE shell "pkill -9 mesh_node_main || true"
    
    # Create directories
    adb -s $DEVICE shell "mkdir -p /data/local/tmp/mesh_network"
    
    # Push binaries
    adb -s $DEVICE push orchestrator_main /data/local/tmp/mesh_network/
    adb -s $DEVICE push mesh_node_main /data/local/tmp/mesh_network/
    adb -s $DEVICE push thompson /data/local/tmp/
    
    # Push config
    adb -s $DEVICE push $CONFIG_DIR/$CONFIG /data/local/tmp/mesh_network/device_config.json
    
    # Set permissions
    adb -s $DEVICE shell "chmod +x /data/local/tmp/mesh_network/orchestrator_main"
    adb -s $DEVICE shell "chmod +x /data/local/tmp/mesh_network/mesh_node_main"
    adb -s $DEVICE shell "chmod +x /data/local/tmp/thompson"
    
    # Reset NPU flag
    adb -s $DEVICE shell "echo 'true' > /data/local/tmp/mesh_network/npu_free.flag"
    
    echo "✓ $NAME deployed successfully"
}

deploy_to_device $DEVICE1 "device1_config.json" "Device1"
deploy_to_device $DEVICE2 "device2_config.json" "Device2"
deploy_to_device $DEVICE3 "device3_config.json" "Device3"

echo ""
echo "=== Deployment Complete ==="
echo "Next steps:"
echo "1. Start mesh nodes: ./start_mesh_nodes.sh"
echo "2. Run orchestrator: ./run_orchestrator.sh"
```

Make it executable:
```bash
chmod +x deploy_all.sh
```

---

## Step 4: Start Mesh Nodes

### 4.1 Manual Start (Separate Terminals)

**Terminal 1 - Device 2 (phone2):**
```bash
adb -s $DEVICE2 shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && ./mesh_node_main /data/local/tmp/mesh_network/device_config.json"
```

**Terminal 2 - Device 3 (phone3):**
```bash
adb -s $DEVICE3 shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && ./mesh_node_main /data/local/tmp/mesh_network/device_config.json"
```

### 4.2 Automated Start Script

Create `start_mesh_nodes.sh`:
```bash
#!/bin/bash

DEVICE2="YOUR_DEVICE2_SERIAL"
DEVICE3="YOUR_DEVICE3_SERIAL"

echo "=== Starting Mesh Nodes ==="

# Start Device 2 in background
echo "Starting mesh node on Device 2..."
adb -s $DEVICE2 shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && nohup ./mesh_node_main /data/local/tmp/mesh_network/device_config.json > mesh_node.log 2>&1 &"

sleep 2

# Start Device 3 in background
echo "Starting mesh node on Device 3..."
adb -s $DEVICE3 shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && nohup ./mesh_node_main /data/local/tmp/mesh_network/device_config.json > mesh_node.log 2>&1 &"

echo ""
echo "✓ Mesh nodes started"
echo ""
echo "Verify they're running:"
echo "  adb -s $DEVICE2 shell ps | grep mesh_node_main"
echo "  adb -s $DEVICE3 shell ps | grep mesh_node_main"
```

Make it executable:
```bash
chmod +x start_mesh_nodes.sh
./start_mesh_nodes.sh
```

### 4.3 Verify Mesh Nodes Are Running

Check processes:
```bash
adb -s $DEVICE2 shell "ps | grep mesh_node_main"
adb -s $DEVICE3 shell "ps | grep mesh_node_main"
```

Check logs:
```bash
# Device 2 logs
adb -s $DEVICE2 shell "cat /data/local/tmp/mesh_network/orchestrator.log"

# Device 3 logs
adb -s $DEVICE3 shell "cat /data/local/tmp/mesh_network/orchestrator.log"
```

Expected log output:
```
2026-02-08 12:34:56 [phone2] [INFO] Bid listener started on port 7001
2026-02-08 12:34:56 [phone2] [INFO] Exec listener started on port 7004
2026-02-08 12:34:56 [phone2] [INFO] Feedback listener started on port 7003
```

### 4.4 Verify Port Binding

Check that ports are listening:
```bash
# Device 2
adb -s $DEVICE2 shell "netstat -tulpn | grep -E '7001|7002|7003|7004'"

# Device 3
adb -s $DEVICE3 shell "netstat -tulpn | grep -E '8001|8002|8003|8004'"
```

Expected output:
```
tcp        0      0 0.0.0.0:7001            0.0.0.0:*               LISTEN      12345/mesh_node_main
tcp        0      0 0.0.0.0:7003            0.0.0.0:*               LISTEN      12345/mesh_node_main
tcp        0      0 0.0.0.0:7004            0.0.0.0:*               LISTEN      12345/mesh_node_main
```

---

## Step 5: Test Connectivity

### 5.1 Test Network Connectivity

From Device 1, test connectivity to peers:
```bash
# Test Device 2
adb -s $DEVICE1 shell "nc -zv 192.168.1.XXX 7001"
adb -s $DEVICE1 shell "nc -zv 192.168.1.XXX 7004"

# Test Device 3
adb -s $DEVICE1 shell "nc -zv 192.168.1.XXX 8001"
adb -s $DEVICE1 shell "nc -zv 192.168.1.XXX 8004"
```

Expected output:
```
Connection to 192.168.1.XXX 7001 port [tcp/*] succeeded!
```

If connection fails:
- Check firewall rules
- Verify IP addresses are correct
- Ensure devices are on the same network

---

## Step 6: Run Orchestrator Test

### 6.1 Simple Test (Single Prompt)

Run orchestrator on Device 1:
```bash
adb -s $DEVICE1 shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && ./orchestrator_main /data/local/tmp/mesh_network/device_config.json 'What is AI?' 100"
```

### 6.2 Monitor the Orchestration

Watch the output for:

**✅ Configuration Loading:**
```
[phone1] [INFO] Bid listener started on port 6001
[phone1] [INFO] Exec listener started on port 6004
[phone1] [INFO] Feedback listener started on port 6003
```

**✅ Broadcast Phase:**
```
[phone1] [INFO] Broadcasting bid requests to 2 peer(s)
[phone1] [INFO] ✓ Bid request sent to phone2 (192.168.1.XXX:7001)
[phone1] [INFO] ✓ Bid request sent to phone3 (192.168.1.XXX:8001)
```

**✅ Response Collection:**
```
[phone1] [INFO] [ORCH] Listening for bid responses on port 6002 (expecting 2 peer bid(s))
[phone1] [INFO] [ORCH] Received bid from phone2 | Score: 2.35 | Tokens: 250 | NPU: No
[phone1] [INFO] [ORCH] Received bid from phone3 | Score: 1.87 | Tokens: 250 | NPU: Free
```

**✅ Winner Selection:**
```
[BIDS] BID ANALYSIS (Thompson Sampling):
------------------------------------------------------------------
  Device: phone1 | Latency Score: 2.450 | Tokens: 250 | NPU: Yes [SELF]
  Device: phone2 | Latency Score: 2.350 | Tokens: 250 | NPU: No
  Device: phone3 | Latency Score: 1.870 | Tokens: 250 | NPU: Yes (Free)
------------------------------------------------------------------
[WINNER] phone3 (latency score: 0.000s)
```

**✅ Execution:**
```
✓ Winner: phone3 (NPU)
✓ Prompt sent to NPU device at 192.168.1.XXX:8004
```

### 6.3 Check Mesh Node Logs

On Device 2 (phone2):
```bash
adb -s $DEVICE2 shell "tail -50 /data/local/tmp/mesh_network/orchestrator.log"
```

Expected:
```
[phone2] [INFO] Received bid request from phone1
[phone2] [INFO] [BID] Calculated score: 2.35 | CPU: 25.0% | RAM: 43.0% | Tokens: 250 | NPU: Busy
[phone2] [INFO] Bid sent successfully to 192.168.1.XXX:6002
```

On Device 3 (phone3):
```bash
adb -s $DEVICE3 shell "tail -50 /data/local/tmp/mesh_network/orchestrator.log"
```

Expected:
```
[phone3] [INFO] Received bid request from phone1
[phone3] [INFO] [BID] Calculated score: 1.87 | CPU: 19.0% | RAM: 31.0% | Tokens: 250 | NPU: Free
[phone3] [INFO] Bid sent successfully to 192.168.1.XXX:6002
[phone3] [INFO] Executing prompt in NPU mode (Validation Mode)
[phone3] [INFO] [NPU EXEC] ✓ Execution completed
```

---

## Step 7: Advanced Testing

### 7.1 Multi-Node Validation Test

This tests ALL devices executing the prompt:
```bash
adb -s $DEVICE1 shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && ./orchestrator_main /data/local/tmp/mesh_network/device_config.json 'Explain quantum computing' 150"
```

You should see validation results for all nodes:
```
=== STARTING MULTI-NODE VALIDATION ===

[VALIDATION_RESULT] Node: phone1
  Predicted Score (sampled): 2.450s
  Actual Full Latency:     2.783s
  Error Margin:            0.333s

[VALIDATION_RESULT] Node: phone2
  Predicted Score (sampled): 2.350s
  Actual Full Latency:     2.512s
  Error Margin:            0.162s

[VALIDATION_RESULT] Node: phone3
  Predicted Score (sampled): 1.870s
  Actual Full Latency:     1.934s
  Error Margin:            0.064s
```

### 7.2 Port Conflict Test

Verify no port conflicts by checking all ports are unique:
```bash
# Get all listening ports across all devices
echo "=== Device 1 Ports ==="
adb -s $DEVICE1 shell "netstat -tulpn | grep -E '6001|6002|6003|6004'"

echo "=== Device 2 Ports ==="
adb -s $DEVICE2 shell "netstat -tulpn | grep -E '7001|7002|7003|7004'"

echo "=== Device 3 Ports ==="
adb -s $DEVICE3 shell "netstat -tulpn | grep -E '8001|8002|8003|8004'"
```

Each device should have unique ports - no overlap!

### 7.3 Stress Test (Multiple Prompts)

Create a test script:
```bash
#!/bin/bash

DEVICE1="YOUR_DEVICE1_SERIAL"

PROMPTS=(
  "What is machine learning?"
  "Explain neural networks"
  "What is deep learning?"
  "Define artificial intelligence"
  "Explain supervised learning"
)

for prompt in "${PROMPTS[@]}"; do
    echo ""
    echo "==================================="
    echo "Testing: $prompt"
    echo "==================================="
    
    adb -s $DEVICE1 shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && ./orchestrator_main /data/local/tmp/mesh_network/device_config.json '$prompt' 100"
    
    echo ""
    echo "Waiting 5 seconds before next prompt..."
    sleep 5
done

echo ""
echo "=== Stress Test Complete ==="
```

---

## Step 8: Troubleshooting

### Issue: "Failed to bind listener on port XXXX"

**Cause**: Port already in use or process not killed

**Solution:**
```bash
# Kill all mesh processes
adb -s $DEVICE shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main"

# Wait and restart
sleep 2
./start_mesh_nodes.sh
```

### Issue: "Connection timeout to device"

**Cause**: Device not listening or firewall blocking

**Solution:**
```bash
# Check if mesh node is running
adb -s $DEVICE shell "ps | grep mesh_node_main"

# Check if port is listening
adb -s $DEVICE shell "netstat -tulpn | grep XXXX"

# Check network connectivity
adb -s $DEVICE1 shell "ping -c 3 192.168.1.XXX"
```

### Issue: "No peer bids received"

**Cause**: Incorrect IP addresses or ports in config

**Solution:**
```bash
# Verify peer IPs are correct
adb -s $DEVICE2 shell "ip addr show wlan0"

# Verify config has correct IP
adb -s $DEVICE1 shell "cat /data/local/tmp/mesh_network/device_config.json"

# Test direct connection
adb -s $DEVICE1 shell "nc -zv PEER_IP PEER_PORT"
```

### Issue: Port numbers in logs don't match config

**Cause**: Old config cached or not pushed correctly

**Solution:**
```bash
# Re-push config
adb -s $DEVICE push device_config.json /data/local/tmp/mesh_network/device_config.json

# Restart mesh node
adb -s $DEVICE shell "pkill -9 mesh_node_main"
./start_mesh_nodes.sh
```

---

## Step 9: Cleanup

### Stop All Processes
```bash
# Stop all mesh nodes
adb -s $DEVICE1 shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main"
adb -s $DEVICE2 shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main"
adb -s $DEVICE3 shell "pkill -9 orchestrator_main; pkill -9 mesh_node_main"
```

### Clear Logs
```bash
# Clear logs on all devices
adb -s $DEVICE1 shell "rm -f /data/local/tmp/mesh_network/*.log"
adb -s $DEVICE2 shell "rm -f /data/local/tmp/mesh_network/*.log"
adb -s $DEVICE3 shell "rm -f /data/local/tmp/mesh_network/*.log"
```

---

## Success Checklist

- [ ] All devices have unique port ranges configured
- [ ] Binaries compiled successfully
- [ ] Config files updated with correct IPs
- [ ] All binaries and configs deployed to devices
- [ ] Mesh nodes started on all peer devices
- [ ] Port binding confirmed in logs
- [ ] Network connectivity tested between devices
- [ ] Orchestrator runs and receives bids from all peers
- [ ] Winner selection working
- [ ] Execution completes on winning device
- [ ] No port conflict errors in logs

---

## Quick Reference Commands

```bash
# Deploy everything
./deploy_all.sh

# Start mesh nodes
./start_mesh_nodes.sh

# Run test
adb -s $DEVICE1 shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && ./orchestrator_main /data/local/tmp/mesh_network/device_config.json 'Test prompt' 100"

# Check logs
adb -s $DEVICE shell "tail -50 /data/local/tmp/mesh_network/orchestrator.log"

# Stop everything
adb -s $DEVICE1 shell "pkill -9 mesh_node_main"
adb -s $DEVICE2 shell "pkill -9 mesh_node_main"
adb -s $DEVICE3 shell "pkill -9 mesh_node_main"
```
