#!/bin/bash

# =============================================================================
# Check Status Script - Verify all devices are running properly
# =============================================================================

# CONFIGURE THESE VARIABLES
DEVICE1="YOUR_DEVICE1_SERIAL"
DEVICE2="YOUR_DEVICE2_SERIAL"
DEVICE3="YOUR_DEVICE3_SERIAL"

# Colors
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
BLUE='\033[0;34m'
NC='\033[0m'

echo -e "${YELLOW}=== Edge Orchestrator Status Check ===${NC}"
echo ""

check_device() {
    local DEVICE=$1
    local NAME=$2
    local EXPECTED_PORTS=$3
    
    echo -e "${BLUE}=== $NAME ($DEVICE) ===${NC}"
    
    # Check if device is connected
    if ! adb devices | grep -q "$DEVICE"; then
        echo -e "${RED}✗ Device not connected${NC}"
        echo ""
        return
    fi
    echo -e "${GREEN}✓ Device connected${NC}"
    
    # Check IP address
    IP=$(adb -s $DEVICE shell "ip addr show wlan0 2>/dev/null | grep 'inet ' | awk '{print \$2}' | cut -d/ -f1" | tr -d '\r')
    if [ -z "$IP" ]; then
        echo -e "${RED}✗ No IP address found${NC}"
    else
        echo -e "${GREEN}✓ IP Address: $IP${NC}"
    fi
    
    # Check if mesh_node_main is running
    PROC=$(adb -s $DEVICE shell "ps | grep mesh_node_main | grep -v grep" | tr -d '\r')
    if [ -z "$PROC" ]; then
        echo -e "${YELLOW}○ mesh_node_main not running${NC}"
    else
        PID=$(echo "$PROC" | awk '{print $2}')
        echo -e "${GREEN}✓ mesh_node_main running (PID: $PID)${NC}"
    fi
    
    # Check port bindings
    echo "Port bindings:"
    PORTS=$(adb -s $DEVICE shell "netstat -tulpn 2>/dev/null | grep -E '$EXPECTED_PORTS'" | tr -d '\r')
    if [ -z "$PORTS" ]; then
        echo -e "${RED}  ✗ No ports bound${NC}"
    else
        echo "$PORTS" | while read line; do
            PORT=$(echo "$line" | awk '{print $4}' | cut -d: -f2)
            echo -e "  ${GREEN}✓ Port $PORT listening${NC}"
        done
    fi
    
    # Check recent log activity
    LOG_LINES=$(adb -s $DEVICE shell "wc -l /data/local/tmp/mesh_network/orchestrator.log 2>/dev/null" | awk '{print $1}' | tr -d '\r')
    if [ -z "$LOG_LINES" ] || [ "$LOG_LINES" = "0" ]; then
        echo -e "${YELLOW}○ No log file or empty${NC}"
    else
        echo -e "${GREEN}✓ Log file exists ($LOG_LINES lines)${NC}"
        echo "Last log entry:"
        LAST_LOG=$(adb -s $DEVICE shell "tail -1 /data/local/tmp/mesh_network/orchestrator.log 2>/dev/null" | tr -d '\r')
        echo "  $LAST_LOG"
    fi
    
    # Check NPU flag
    NPU_FLAG=$(adb -s $DEVICE shell "cat /data/local/tmp/mesh_network/npu_free.flag 2>/dev/null" | tr -d '\r')
    if [ "$NPU_FLAG" = "true" ]; then
        echo -e "${GREEN}✓ NPU available${NC}"
    elif [ "$NPU_FLAG" = "false" ]; then
        echo -e "${YELLOW}○ NPU busy${NC}"
    else
        echo -e "${RED}✗ NPU flag not set${NC}"
    fi
    
    echo ""
}

# Check all devices
check_device "$DEVICE1" "Device 1" "6001|6002|6003|6004"
check_device "$DEVICE2" "Device 2" "7001|7002|7003|7004"
check_device "$DEVICE3" "Device 3" "8001|8002|8003|8004"

echo -e "${YELLOW}=== Connectivity Test ===${NC}"
echo ""

# Test connectivity from Device 1 to peers
if adb devices | grep -q "$DEVICE1"; then
    echo "Testing Device 1 → Device 2 connectivity..."
    DEVICE2_IP=$(adb -s $DEVICE2 shell "ip addr show wlan0 2>/dev/null | grep 'inet ' | awk '{print \$2}' | cut -d/ -f1" | tr -d '\r')
    if [ ! -z "$DEVICE2_IP" ]; then
        NC_RESULT=$(adb -s $DEVICE1 shell "timeout 2 nc -zv $DEVICE2_IP 7001 2>&1" | grep -i "succeeded" | tr -d '\r')
        if [ ! -z "$NC_RESULT" ]; then
            echo -e "${GREEN}✓ Can connect to Device 2 port 7001${NC}"
        else
            echo -e "${RED}✗ Cannot connect to Device 2 port 7001${NC}"
        fi
    fi
    
    echo ""
    echo "Testing Device 1 → Device 3 connectivity..."
    DEVICE3_IP=$(adb -s $DEVICE3 shell "ip addr show wlan0 2>/dev/null | grep 'inet ' | awk '{print \$2}' | cut -d/ -f1" | tr -d '\r')
    if [ ! -z "$DEVICE3_IP" ]; then
        NC_RESULT=$(adb -s $DEVICE1 shell "timeout 2 nc -zv $DEVICE3_IP 8001 2>&1" | grep -i "succeeded" | tr -d '\r')
        if [ ! -z "$NC_RESULT" ]; then
            echo -e "${GREEN}✓ Can connect to Device 3 port 8001${NC}"
        else
            echo -e "${RED}✗ Cannot connect to Device 3 port 8001${NC}"
        fi
    fi
fi

echo ""
echo -e "${YELLOW}=== Status Check Complete ===${NC}"
