#!/bin/bash

# =============================================================================
# Start Mesh Nodes Script
# =============================================================================

# CONFIGURE THESE VARIABLES
DEVICE2="YOUR_DEVICE2_SERIAL"  # Replace with actual serial
DEVICE3="YOUR_DEVICE3_SERIAL"

# Colors
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m'

echo -e "${YELLOW}=== Starting Mesh Nodes ===${NC}"
echo ""

start_mesh_node() {
    local DEVICE=$1
    local NAME=$2
    
    echo -e "Starting mesh node on $NAME ($DEVICE)..."
    
    # Check if device is connected
    if ! adb devices | grep -q "$DEVICE"; then
        echo -e "${RED}✗ Device $DEVICE not connected!${NC}"
        return 1
    fi
    
    # Kill existing mesh node
    adb -s $DEVICE shell "pkill -9 mesh_node_main 2>/dev/null || true"
    sleep 1
    
    # Start mesh node in background
    adb -s $DEVICE shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && nohup ./mesh_node_main /data/local/tmp/mesh_network/device_config.json > mesh_node.log 2>&1 &" &
    
    sleep 2
    
    # Verify it's running
    PROC_CHECK=$(adb -s $DEVICE shell "ps | grep mesh_node_main | grep -v grep")
    if [ -z "$PROC_CHECK" ]; then
        echo -e "${RED}✗ Failed to start mesh node on $NAME${NC}"
        echo "Check logs: adb -s $DEVICE shell 'cat /data/local/tmp/mesh_network/mesh_node.log'"
        return 1
    fi
    
    echo -e "${GREEN}✓ Mesh node started on $NAME${NC}"
    
    # Show first few log lines
    sleep 1
    echo "Log excerpt:"
    adb -s $DEVICE shell "tail -5 /data/local/tmp/mesh_network/orchestrator.log 2>/dev/null || echo '  (no log yet)'"
    echo ""
}

# Start nodes
start_mesh_node "$DEVICE2" "Device 2"
start_mesh_node "$DEVICE3" "Device 3"

echo ""
echo -e "${GREEN}=== Mesh Nodes Started ===${NC}"
echo ""
echo "Verify they're running:"
echo "  adb -s $DEVICE2 shell 'ps | grep mesh_node_main'"
echo "  adb -s $DEVICE3 shell 'ps | grep mesh_node_main'"
echo ""
echo "Check logs:"
echo "  adb -s $DEVICE2 shell 'tail -20 /data/local/tmp/mesh_network/orchestrator.log'"
echo "  adb -s $DEVICE3 shell 'tail -20 /data/local/tmp/mesh_network/orchestrator.log'"
echo ""
echo "Check port binding:"
echo "  adb -s $DEVICE2 shell 'netstat -tulpn | grep mesh_node_main'"
echo "  adb -s $DEVICE3 shell 'netstat -tulpn | grep mesh_node_main'"
