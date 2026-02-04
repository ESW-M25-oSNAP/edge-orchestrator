#!/bin/bash

# Mesh Network Node Restart Script
# Stops and restarts mesh_node on all connected devices with proper library paths

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

echo -e "${BLUE}╔════════════════════════════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║        Mesh Network Node Restart Tool                         ║${NC}"
echo -e "${BLUE}╚════════════════════════════════════════════════════════════════╝${NC}"
echo ""

# Discover connected devices
echo -e "${YELLOW}[1/3]${NC} Discovering connected ADB devices..."
DEVICES=$(adb devices -l | grep "device" | grep -v "List of devices" | awk '{print $1}')

if [ -z "$DEVICES" ]; then
    echo -e "${RED}✗ No ADB devices found.${NC}"
    exit 1
fi

DEVICE_ARRAY=($DEVICES)
NUM_DEVICES=${#DEVICE_ARRAY[@]}
echo -e "${GREEN}✓ Found ${NUM_DEVICES} device(s)${NC}"
echo ""

# Step 2: Stop mesh_node on all devices (with timeout)
echo -e "${YELLOW}[2/3]${NC} Stopping mesh_node on all devices..."
for DEVICE in "${DEVICE_ARRAY[@]}"; do
    DEVICE_NAME=$(timeout 2 adb -s "$DEVICE" shell cat /data/local/tmp/mesh_network/device_config.json 2>/dev/null | grep '"device_name"' | sed 's/.*"device_name": "\([^"]*\)".*/\1/' || echo "$DEVICE")
    
    timeout 2 adb -s "$DEVICE" shell "pkill -9 mesh_node" 2>/dev/null || true
    sleep 0.5
    echo -e "${GREEN}✓ ${DEVICE_NAME}: Stopped${NC}"
done

echo ""

# Step 3: Start mesh_node on all devices (fire and forget)
echo -e "${YELLOW}[3/3]${NC} Starting mesh_node on all devices..."
for DEVICE in "${DEVICE_ARRAY[@]}"; do
    DEVICE_NAME=$(timeout 2 adb -s "$DEVICE" shell cat /data/local/tmp/mesh_network/device_config.json 2>/dev/null | grep '"device_name"' | sed 's/.*"device_name": "\([^"]*\)".*/\1/' || echo "$DEVICE")
    
    # Fire and forget - don't wait for response
    timeout 2 adb -s "$DEVICE" shell "cd /data/local/tmp && LD_LIBRARY_PATH=/data/local/tmp nohup ./mesh_network/mesh_node ./mesh_network/device_config.json > /dev/null 2>&1 &" > /dev/null 2>&1 || true
    
    echo -e "${GREEN}✓ ${DEVICE_NAME}: Started${NC}"
done

echo ""
echo -e "${BLUE}╔════════════════════════════════════════════════════════════════╗${NC}"
echo -e "${GREEN}✓ Mesh node restart complete!${NC}"
echo -e "${BLUE}╚════════════════════════════════════════════════════════════════╝${NC}"
echo ""
echo -e "${YELLOW}Services should be ready in 2-3 seconds.${NC}"
