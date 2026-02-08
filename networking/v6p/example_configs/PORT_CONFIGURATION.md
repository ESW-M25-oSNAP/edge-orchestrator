# Port Configuration Guide

## Overview
This system now supports configurable ports to avoid port conflicts when running multiple devices in a mesh network.

## Port Types

Each device needs **4 dedicated ports** for communication:

1. **`bid_listen_port`**: Port where this device listens for bid requests from orchestrators
2. **`response_listen_port`**: Port where this device (as orchestrator) listens for bid responses
3. **`feedback_listen_port`**: Port where this device listens for training feedback
4. **`exec_listen_port`**: Port where this device listens for execution requests

## Configuration Structure

### Device Configuration (Your Device)
```json
{
  "device_name": "device1",
  "has_npu": true,
  "bid_listen_port": 6001,
  "response_listen_port": 6002,
  "feedback_listen_port": 6003,
  "exec_listen_port": 6004,
  "peers": [...]
}
```

### Peer Configuration (Other Devices)
For each peer, specify the ports **they** are listening on:
```json
{
  "name": "device2",
  "ip": "192.168.1.102",
  "bid_port": 7001,       // device2's bid_listen_port
  "response_port": 7002,  // device2's response_listen_port
  "feedback_port": 7003,  // device2's feedback_listen_port
  "exec_port": 7004       // device2's exec_listen_port
}
```

## Port Assignment Strategy

### Option 1: Non-Overlapping Port Ranges (Recommended)
Assign each device a unique port range:
- **Device 1**: 6001-6004
- **Device 2**: 7001-7004
- **Device 3**: 8001-8004
- **Device N**: (5000+N*1000) to (5000+N*1000+3)

### Option 2: Sequential Ports
If you have limited devices:
- **Device 1**: 5001-5004
- **Device 2**: 5005-5008
- **Device 3**: 5009-5012

## Example 3-Device Setup

### Device 1 (`device1_config.json`)
```json
{
  "device_name": "device1",
  "has_npu": true,
  "bid_listen_port": 6001,
  "response_listen_port": 6002,
  "feedback_listen_port": 6003,
  "exec_listen_port": 6004,
  "peers": [
    {
      "name": "device2",
      "ip": "192.168.1.102",
      "bid_port": 7001,
      "response_port": 7002,
      "feedback_port": 7003,
      "exec_port": 7004
    }
  ]
}
```

### Device 2 (`device2_config.json`)
```json
{
  "device_name": "device2",
  "has_npu": false,
  "bid_listen_port": 7001,
  "response_listen_port": 7002,
  "feedback_listen_port": 7003,
  "exec_listen_port": 7004,
  "peers": [
    {
      "name": "device1",
      "ip": "192.168.1.101",
      "bid_port": 6001,
      "response_port": 6002,
      "feedback_port": 6003,
      "exec_port": 6004
    }
  ]
}
```

## Default Behavior

If ports are **not specified** in the config, the system will use defaults:
- `bid_listen_port`: 5001
- `response_listen_port`: 5002
- `feedback_listen_port`: 5003
- `exec_listen_port`: 5004

**Warning**: Using defaults will cause port conflicts if multiple devices run on the same host!

## Communication Flow

### When Device1 orchestrates a prompt:

1. **Broadcast Phase**: Device1 sends bid requests to:
   - `device2:7001` (device2's bid_listen_port)
   
2. **Response Phase**: Device1 listens on:
   - `device1:6002` (its own response_listen_port)
   
3. **Execution Phase**: Device1 sends execution to winner:
   - `device2:7004` (device2's exec_listen_port)
   
4. **Feedback Phase**: Device1 sends training feedback to:
   - `device2:7003` (device2's feedback_listen_port)

## Troubleshooting

### Port Already in Use
```
ERROR: Failed to bind listener on port 6001
```
**Solution**: Change the port number in your config file or kill the process using that port.

### Connection Timeout
```
ERROR: Validation failed: Connection timeout to device2 at 192.168.1.102:7004
```
**Solution**: 
- Check if device2 is running and listening on port 7004
- Verify firewall rules allow traffic on that port
- Confirm IP address is correct

### No Bids Received
**Check**:
- Are peer ports correctly configured?
- Is the peer device running with `mesh_node_main`?
- Can devices reach each other (ping test)?

## Firewall Rules (Android/Linux)

If using Android devices, ensure ports are accessible:
```bash
# On each device, allow incoming connections
adb shell iptables -I INPUT -p tcp --dport 6001:6004 -j ACCEPT
```

## Testing Port Configuration

1. Start mesh nodes on each device:
```bash
# Device 1
./mesh_node_main device1_config.json

# Device 2  
./mesh_node_main device2_config.json
```

2. Run orchestrator on Device 1:
```bash
./orchestrator_main device1_config.json "Test prompt"
```

3. Check logs for port binding confirmations:
```
[device1] [INFO] Bid listener started on port 6001
[device1] [INFO] Exec listener started on port 6004
[device1] [INFO] Feedback listener started on port 6003
```

## Best Practices

1. **Document your port assignments** - keep a master spreadsheet
2. **Use port ranges** - makes it easy to identify which device is communicating
3. **Avoid privileged ports** (< 1024) - requires root access
4. **Test connectivity** - use `nc` or `telnet` to verify ports are accessible
5. **Consistent naming** - match device names in all peer configurations
