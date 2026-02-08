#!/bin/bash

# =============================================================================
# Stop All Processes Script
# =============================================================================

# CONFIGURE THESE VARIABLES
DEVICE1="YOUR_DEVICE1_SERIAL"
DEVICE2="YOUR_DEVICE2_SERIAL"
DEVICE3="YOUR_DEVICE3_SERIAL"

# Colors
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

echo -e "${YELLOW}=== Stopping All Mesh Processes ===${NC}"
echo ""

stop_on_device() {
    local DEVICE=$1
    local NAME=$2
    
    echo "Stopping processes on $NAME ($DEVICE)..."
    
    if ! adb devices | grep -q "$DEVICE"; then
        echo "  Device not connected, skipping"
        return
    fi
    
    adb -s $DEVICE shell "pkill -9 orchestrator_main 2>/dev/null || true"
    adb -s $DEVICE shell "pkill -9 mesh_node_main 2>/dev/null || true"
    
    sleep 1
    
    # Verify they're stopped
    PROC_CHECK=$(adb -s $DEVICE shell "ps | grep -E 'orchestrator_main|mesh_node_main' | grep -v grep")
    if [ -z "$PROC_CHECK" ]; then
        echo -e "${GREEN}✓ All processes stopped on $NAME${NC}"
    else
        echo "  Warning: Some processes may still be running"
    fi
    echo ""
}

stop_on_device "$DEVICE1" "Device 1"
stop_on_device "$DEVICE2" "Device 2"
stop_on_device "$DEVICE3" "Device 3"

echo -e "${GREEN}=== All Processes Stopped ===${NC}"
