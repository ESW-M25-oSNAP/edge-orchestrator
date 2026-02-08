#!/bin/bash

# =============================================================================
# Deployment Script for Edge Orchestrator v6p
# =============================================================================

# CONFIGURE THESE VARIABLES
DEVICE1="YOUR_DEVICE1_SERIAL"  # Replace with actual serial from 'adb devices'
DEVICE2="YOUR_DEVICE2_SERIAL"
DEVICE3="YOUR_DEVICE3_SERIAL"

CORE_DIR="/home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/core_implementation"
CONFIG_DIR="/home/avani/ESW/edgeorchestrator/edge-orchestrator/networking/v6p/example_configs"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo -e "${YELLOW}=== Edge Orchestrator Deployment Script ===${NC}"
echo ""

# Step 1: Build binaries
echo -e "${YELLOW}Step 1: Building binaries...${NC}"
cd $CORE_DIR
make clean
make

if [ $? -ne 0 ]; then
    echo -e "${RED}✗ Build failed!${NC}"
    exit 1
fi
echo -e "${GREEN}✓ Build successful${NC}"
echo ""

# Function to deploy to a single device
deploy_to_device() {
    local DEVICE=$1
    local CONFIG=$2
    local NAME=$3
    
    echo -e "${YELLOW}Step: Deploying to $NAME ($DEVICE)${NC}"
    
    # Check if device is connected
    if ! adb devices | grep -q "$DEVICE"; then
        echo -e "${RED}✗ Device $DEVICE not connected!${NC}"
        return 1
    fi
    
    # Kill existing processes
    echo "  - Killing existing processes..."
    adb -s $DEVICE shell "pkill -9 orchestrator_main 2>/dev/null || true"
    adb -s $DEVICE shell "pkill -9 mesh_node_main 2>/dev/null || true"
    sleep 1
    
    # Create directories
    echo "  - Creating directories..."
    adb -s $DEVICE shell "mkdir -p /data/local/tmp/mesh_network"
    
    # Push binaries
    echo "  - Pushing binaries..."
    adb -s $DEVICE push orchestrator_main /data/local/tmp/mesh_network/ 2>&1 | grep -v "bytes"
    adb -s $DEVICE push mesh_node_main /data/local/tmp/mesh_network/ 2>&1 | grep -v "bytes"
    adb -s $DEVICE push thompson /data/local/tmp/ 2>&1 | grep -v "bytes"
    
    # Push config
    echo "  - Pushing configuration..."
    adb -s $DEVICE push $CONFIG_DIR/$CONFIG /data/local/tmp/mesh_network/device_config.json 2>&1 | grep -v "bytes"
    
    # Set permissions
    echo "  - Setting permissions..."
    adb -s $DEVICE shell "chmod +x /data/local/tmp/mesh_network/orchestrator_main"
    adb -s $DEVICE shell "chmod +x /data/local/tmp/mesh_network/mesh_node_main"
    adb -s $DEVICE shell "chmod +x /data/local/tmp/thompson"
    
    # Reset NPU flag
    echo "  - Resetting NPU flag..."
    adb -s $DEVICE shell "echo 'true' > /data/local/tmp/mesh_network/npu_free.flag"
    
    # Clear old logs
    echo "  - Clearing old logs..."
    adb -s $DEVICE shell "rm -f /data/local/tmp/mesh_network/*.log"
    
    echo -e "${GREEN}✓ $NAME deployed successfully${NC}"
    echo ""
}

# Deploy to all devices
deploy_to_device "$DEVICE1" "device1_config.json" "Device 1"
deploy_to_device "$DEVICE2" "device2_config.json" "Device 2"
deploy_to_device "$DEVICE3" "device3_config.json" "Device 3"

echo ""
echo -e "${GREEN}=== Deployment Complete ===${NC}"
echo ""
echo "Next steps:"
echo "  1. Start mesh nodes: ./start_mesh_nodes.sh"
echo "  2. Run orchestrator: ./run_orchestrator.sh"
echo ""
echo "Or test immediately:"
echo "  adb -s $DEVICE1 shell 'cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && ./orchestrator_main /data/local/tmp/mesh_network/device_config.json \"What is AI?\" 100'"
