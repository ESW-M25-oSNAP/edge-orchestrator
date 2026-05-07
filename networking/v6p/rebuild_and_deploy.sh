#!/bin/bash
# ===========================================================================
# rebuild_and_deploy.sh - Complete rebuild and deployment with port config
# ===========================================================================

set -e

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

echo -e "${BLUE}╔════════════════════════════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║   Mesh Network - Rebuild & Deploy with Port Configuration      ║${NC}"
echo -e "${BLUE}╚════════════════════════════════════════════════════════════════╝${NC}"
echo ""

# Get script directory
SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
BUILD_DIR="$SCRIPT_DIR/build_system"
DEPLOY_SCRIPTS="$SCRIPT_DIR/deployment_scripts"

# ===========================================================================
# Step 1: Build Binaries
# ===========================================================================
echo -e "${YELLOW}[1/6]${NC} Building Android binaries with CMake..."

cd "$BUILD_DIR"

if [ ! -f "build_android.sh" ]; then
    echo -e "${RED}✗ build_android.sh not found${NC}"
    exit 1
fi

./build_android.sh

if [ $? -ne 0 ]; then
    echo -e "${RED}✗ Build failed${NC}"
    exit 1
fi

echo -e "${GREEN}✓ Build complete${NC}"
echo ""

# ===========================================================================
# Step 2: Detect Connected Devices
# ===========================================================================
echo -e "${YELLOW}[2/6]${NC} Detecting connected devices..."

DEVICES=$(adb devices | grep -w "device" | awk '{print $1}')
DEVICE_ARRAY=($DEVICES)
NUM_DEVICES=${#DEVICE_ARRAY[@]}

if [ "$NUM_DEVICES" -eq 0 ]; then
    echo -e "${RED}✗ No devices connected${NC}"
    exit 1
fi

echo -e "${GREEN}✓ Found ${NUM_DEVICES} device(s)${NC}"
for i in "${!DEVICE_ARRAY[@]}"; do
    echo "  [$i] ${DEVICE_ARRAY[$i]}"
done
echo ""

# ===========================================================================
# Step 3: Generate Configs (if they don't exist)
# ===========================================================================
echo -e "${YELLOW}[3/6]${NC} Checking for device configurations..."

CONFIG_DIR="/tmp/mesh_configs"
mkdir -p "$CONFIG_DIR"

# Check if configs already exist
CONFIGS_EXIST=false
if [ -f "$CONFIG_DIR/phone1_config.json" ] && [ -f "$CONFIG_DIR/phone2_config.json" ]; then
    CONFIGS_EXIST=true
fi

if [ "$CONFIGS_EXIST" = true ]; then
    echo -e "${GREEN}✓ Using existing configs from ${CONFIG_DIR}${NC}"
    echo ""
    
    read -p "Do you want to use existing configs? (y/n): " USE_EXISTING
    if [[ ! "$USE_EXISTING" =~ ^[Yy]$ ]]; then
        echo ""
        echo "Please manually create config files in ${CONFIG_DIR}/"
        echo "See example_configs/ for templates"
        exit 1
    fi
else
    echo -e "${YELLOW}⚠️  Config files not found${NC}"
    echo ""
    echo "You need to create device configuration files first."
    echo ""
    echo "Create config files in: ${CONFIG_DIR}/"
    echo "  - phone1_config.json (ports 6001-6004)"
    echo "  - phone2_config.json (ports 7001-7004)"
    echo "  - phone3_config.json (ports 8001-8004, if needed)"
    echo ""
    echo "See: networking/v6p/example_configs/ for templates"
    echo ""
    
    read -p "Have you created the config files? (y/n): " CONFIGS_READY
    if [[ ! "$CONFIGS_READY" =~ ^[Yy]$ ]]; then
        echo ""
        echo "Exiting. Please create config files and run again."
        exit 1
    fi
fi

echo ""

# ===========================================================================
# Step 4: Stop All Running Processes
# ===========================================================================
echo -e "${YELLOW}[4/6]${NC} Stopping all running processes..."

for SERIAL in "${DEVICE_ARRAY[@]}"; do
    echo "  Stopping processes on $SERIAL..."
    adb -s "$SERIAL" shell "pkill -9 mesh_node; pkill -9 orchestrator" 2>/dev/null || true
done

sleep 1
echo -e "${GREEN}✓ Processes stopped${NC}"
echo ""

# ===========================================================================
# Step 5: Deploy Binaries and Configs
# ===========================================================================
echo -e "${YELLOW}[5/6]${NC} Deploying to all devices..."

MESH_DIR="/data/local/tmp/mesh_network"
BUILD_OUTPUT="$BUILD_DIR/build-android"

for i in "${!DEVICE_ARRAY[@]}"; do
    SERIAL="${DEVICE_ARRAY[$i]}"
    DEVICE_NUM=$((i + 1))
    CONFIG_FILE="$CONFIG_DIR/phone${DEVICE_NUM}_config.json"
    
    echo ""
    echo "  Device ${DEVICE_NUM}/${NUM_DEVICES}: $SERIAL"
    
    # Create directory
    adb -s "$SERIAL" shell "mkdir -p $MESH_DIR" 2>/dev/null
    
    # Push binaries
    echo "    - Pushing binaries..."
    adb -s "$SERIAL" push "$BUILD_OUTPUT/mesh_node" "$MESH_DIR/" > /dev/null 2>&1
    adb -s "$SERIAL" push "$BUILD_OUTPUT/orchestrator" "$MESH_DIR/" > /dev/null 2>&1
    adb -s "$SERIAL" push "$BUILD_OUTPUT/thompson" "/data/local/tmp/" > /dev/null 2>&1
    
    # Set permissions
    adb -s "$SERIAL" shell "chmod +x $MESH_DIR/mesh_node $MESH_DIR/orchestrator /data/local/tmp/thompson" 2>/dev/null
    
    # Push config
    if [ -f "$CONFIG_FILE" ]; then
        echo "    - Pushing config: $(basename $CONFIG_FILE)"
        adb -s "$SERIAL" push "$CONFIG_FILE" "$MESH_DIR/device_config.json" > /dev/null 2>&1
    else
        echo -e "    ${RED}✗ Config not found: $CONFIG_FILE${NC}"
        exit 1
    fi
    
    # Verify deployment
    MESH_NODE_EXISTS=$(adb -s "$SERIAL" shell "test -f $MESH_DIR/mesh_node && echo yes || echo no" | tr -d '\r')
    CONFIG_EXISTS=$(adb -s "$SERIAL" shell "test -f $MESH_DIR/device_config.json && echo yes || echo no" | tr -d '\r')
    
    if [ "$MESH_NODE_EXISTS" = "yes" ] && [ "$CONFIG_EXISTS" = "yes" ]; then
        echo -e "    ${GREEN}✓ Deployment successful${NC}"
    else
        echo -e "    ${RED}✗ Deployment failed${NC}"
        exit 1
    fi
done

echo ""
echo -e "${GREEN}✓ All devices deployed${NC}"
echo ""

# ===========================================================================
# Step 6: Start Mesh Nodes
# ===========================================================================
echo -e "${YELLOW}[6/6]${NC} Starting mesh nodes..."

for i in "${!DEVICE_ARRAY[@]}"; do
    SERIAL="${DEVICE_ARRAY[$i]}"
    DEVICE_NUM=$((i + 1))
    
    echo "  Starting mesh_node on Device ${DEVICE_NUM}..."
    adb -s "$SERIAL" shell "cd $MESH_DIR && nohup ./mesh_node device_config.json > mesh_node_output.log 2>&1 &" 2>/dev/null
done

sleep 3

# Verify processes are running
echo ""
echo "  Verifying mesh nodes..."
ALL_RUNNING=true
for i in "${!DEVICE_ARRAY[@]}"; do
    SERIAL="${DEVICE_ARRAY[$i]}"
    DEVICE_NUM=$((i + 1))
    
    RUNNING=$(adb -s "$SERIAL" shell "ps | grep mesh_node | grep -v grep" 2>/dev/null)
    if [ -n "$RUNNING" ]; then
        echo -e "    Device ${DEVICE_NUM}: ${GREEN}✓ Running${NC}"
    else
        echo -e "    Device ${DEVICE_NUM}: ${RED}✗ Not running${NC}"
        ALL_RUNNING=false
    fi
done

echo ""

# ===========================================================================
# Final Status
# ===========================================================================
if [ "$ALL_RUNNING" = true ]; then
    echo -e "${GREEN}╔════════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${GREEN}║                 ✓ Deployment Successful!                       ║${NC}"
    echo -e "${GREEN}╚════════════════════════════════════════════════════════════════╝${NC}"
    echo ""
    echo "All mesh nodes are running with custom port configurations."
    echo ""
    echo "Next steps:"
    echo "  1. Check logs for port binding:"
    echo "     adb -s ${DEVICE_ARRAY[0]} shell \"cat $MESH_DIR/mesh_node.log | grep 'listener started'\""
    echo ""
    echo "  2. Run a test orchestration:"
    echo "     adb -s ${DEVICE_ARRAY[0]} shell \"cd $MESH_DIR && ./orchestrator device_config.json 'Test prompt' 100\""
    echo ""
    echo "  3. Monitor logs:"
    echo "     adb -s ${DEVICE_ARRAY[0]} shell \"tail -f $MESH_DIR/orchestrator.log\""
    echo ""
else
    echo -e "${YELLOW}╔════════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${YELLOW}║              ⚠️  Deployment Completed with Warnings            ║${NC}"
    echo -e "${YELLOW}╚════════════════════════════════════════════════════════════════╝${NC}"
    echo ""
    echo "Some mesh nodes failed to start. Check device logs:"
    for SERIAL in "${DEVICE_ARRAY[@]}"; do
        echo "  adb -s $SERIAL shell \"cat $MESH_DIR/mesh_node.log\""
    done
    echo ""
fi
