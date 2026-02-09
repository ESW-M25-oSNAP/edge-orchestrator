# Port Configuration Update - Summary

## Problem
Multiple devices running on the same network (or host) were experiencing port conflicts because all devices were hardcoded to use the same ports (5001-5004).

## Solution
Implemented configurable per-device port assignment through JSON configuration files.

## Changes Made

### 1. Header File (`mesh_network.h`)

#### Updated `PeerInfo` struct:
```cpp
struct PeerInfo {
    std::string name;
    std::string ip;
    int bid_port;           // Port for bid requests (default 5001)
    int response_port;      // Port for bid responses (default 5002)
    int feedback_port;      // Port for feedback (default 5003)
    int exec_port;          // Port for execution (default 5004)
};
```

#### Updated `DeviceConfig` class:
```cpp
class DeviceConfig {
public:
    std::string device_name;
    bool has_npu;
    std::vector<PeerInfo> peers;
    
    // Listening ports for this device
    int bid_listen_port;        // Port to listen for bid requests (default 5001)
    int response_listen_port;   // Port to listen for bid responses (default 5002)
    int feedback_listen_port;   // Port to listen for feedback (default 5003)
    int exec_listen_port;       // Port to listen for execution requests (default 5004)
    
    bool load_from_file(const std::string& filepath);
};
```

#### Updated `BidListener::send_bid_response` signature:
```cpp
bool send_bid_response(const std::string& orchestrator_ip, int port, const BidResponse& response);
```

### 2. Implementation File (`mesh_network.cpp`)

#### Added JSON integer parser:
```cpp
int get_int(const std::string& json, const std::string& key, int default_val = 0)
```

#### Updated `DeviceConfig::load_from_file()`:
- Reads device's own listening ports from config
- Reads peer connection ports from peer entries
- Falls back to defaults (5001-5004) if not specified

#### Updated listeners to use configurable ports:
- `BidListener::listener_loop()` - uses `config_.bid_listen_port`
- `BidListener::exec_listener_loop()` - uses `config_.exec_listen_port`
- `FeedbackListener::listener_loop()` - uses `config_.feedback_listen_port`

#### Updated outbound connections to use peer ports:
- `Orchestrator::broadcast_bid_requests()` - uses `peer.bid_port`
- `Orchestrator::collect_bid_responses()` - uses `config_.response_listen_port`
- `Orchestrator::execute_on_npu_device()` - uses `peer.exec_port`
- `Orchestrator::execute_remote_validation()` - uses `peer.exec_port`
- `Orchestrator::send_feedback()` - uses `peer.feedback_port`
- `BidListener::send_bid_response()` - uses orchestrator's response port
- `BidListener::handle_bid_request()` - looks up orchestrator's response port

## Configuration Format

### Your Device's Config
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

### Peer Entry
```json
{
  "name": "device2",
  "ip": "192.168.1.102",
  "bid_port": 7001,
  "response_port": 7002,
  "feedback_port": 7003,
  "exec_port": 7004
}
```

## Port Assignment Table

| Device   | Bid Listen | Response Listen | Feedback Listen | Exec Listen |
|----------|------------|-----------------|-----------------|-------------|
| Device 1 | 6001       | 6002            | 6003            | 6004        |
| Device 2 | 7001       | 7002            | 7003            | 7004        |
| Device 3 | 8001       | 8002            | 8003            | 8004        |

## Communication Flow Example

When Device 1 orchestrates a prompt:

1. **Bid Request**: Device1 → Device2:7001 (Device2's bid_listen_port)
2. **Bid Response**: Device2 → Device1:6002 (Device1's response_listen_port)
3. **Winner Selection**: Device1 selects winner
4. **Execution**: Device1 → Device2:7004 (Device2's exec_listen_port)
5. **Feedback**: Device1 → Device2:7003 (Device2's feedback_listen_port)

## Benefits

✅ **No Port Conflicts**: Each device uses unique ports
✅ **Flexible Deployment**: Run multiple devices on same host
✅ **Backward Compatible**: Defaults to 5001-5004 if not specified
✅ **Better Debugging**: Port numbers identify which device is communicating
✅ **Scalable**: Easy to add more devices with unique port ranges

## Testing

### 1. Verify Configuration Loading
```bash
./orchestrator_main device1_config.json "test" 2>&1 | grep "listener started"
```
Expected output:
```
Bid listener started on port 6001
Exec listener started on port 6004
Feedback listener started on port 6003
```

### 2. Test Connectivity
```bash
# On Device 2, check if listening
netstat -tulpn | grep -E "(7001|7002|7003|7004)"

# From Device 1, test connection
nc -zv 192.168.1.102 7001
```

### 3. Full Integration Test
```bash
# Terminal 1 (Device 2)
./mesh_node_main device2_config.json

# Terminal 2 (Device 1)
./orchestrator_main device1_config.json "What is AI?"
```

## Migration Guide

### If using old config format:
```json
{
  "device_name": "mydevice",
  "has_npu": true,
  "peers": [
    {
      "name": "peer1",
      "ip": "192.168.1.100"
    }
  ]
}
```

### Add these fields:
```json
{
  "device_name": "mydevice",
  "has_npu": true,
  "bid_listen_port": 6001,
  "response_listen_port": 6002,
  "feedback_listen_port": 6003,
  "exec_listen_port": 6004,
  "peers": [
    {
      "name": "peer1",
      "ip": "192.168.1.100",
      "bid_port": 5001,
      "response_port": 5002,
      "feedback_port": 5003,
      "exec_port": 5004
    }
  ]
}
```

## Files Modified

1. `mesh_network.h` - Updated data structures
2. `mesh_network.cpp` - Updated all port references
3. `example_configs/device1_config.json` - Example configuration
4. `example_configs/device2_config.json` - Example configuration
5. `example_configs/device3_config.json` - Example configuration
6. `example_configs/PORT_CONFIGURATION.md` - Detailed guide

## Next Steps

1. **Update your existing config files** with port assignments
2. **Recompile** the binaries:
   ```bash
   cd networking/v6p/core_implementation
   make clean
   make
   ```
3. **Test with two devices** to verify port configuration works
4. **Document your port assignments** for future reference
