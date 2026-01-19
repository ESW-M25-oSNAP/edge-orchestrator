# ===========================================================================
# deploy_all.sh - Deploy mesh network to all connected devices
# ===========================================================================

#!/bin/bash
# Deploy complete mesh network system to all connected devices dynamically

MESH_DIR="/data/local/tmp/mesh_network"
BUILD_DIR="../build_system/build-android"

echo "========================================="
echo "Dynamic Mesh Network Deployment"
echo "========================================="
echo ""

# Check if build exists
if [ ! -d "$BUILD_DIR" ]; then
    echo "Error: Build directory not found"
    echo "Run ./build_android.sh first"
    exit 1
fi

# Get all connected devices
echo "Detecting connected devices..."
DEVICES=$(adb devices | grep -w "device" | awk '{print $1}')
DEVICE_COUNT=$(echo "$DEVICES" | wc -w | tr -d ' ')

if [ "$DEVICE_COUNT" -eq 0 ]; then
    echo "Error: No devices connected"
    exit 1
fi

echo "Found $DEVICE_COUNT device(s)"
echo ""

# Function to get device name from config
get_device_name() {
    local SERIAL=$1
    local NAME=$(adb -s "$SERIAL" shell "cat /data/local/tmp/mesh_network/device_config.json 2>/dev/null | grep device_name" | grep -o '"device_name"[[:space:]]*:[[:space:]]*"[^"]*"' | sed 's/.*"\([^"]*\)".*/\1/')
    if [ -n "$NAME" ]; then
        echo "$NAME"
    else
        echo "Device-$SERIAL"
    fi
}

# Deploy to each device
i=0
for SERIAL in $DEVICES; do
    DEVICE_NAME=$(get_device_name "$SERIAL")
    
    echo "[$i] Deploying to $DEVICE_NAME ($SERIAL)..."
    
    # Create directory structure
    adb -s "$SERIAL" shell "mkdir -p $MESH_DIR" 2>/dev/null
    
    # Push executables
    adb -s "$SERIAL" push "$BUILD_DIR/mesh_node" "$MESH_DIR/" > /dev/null 2>&1
    adb -s "$SERIAL" push "$BUILD_DIR/orchestrator" "$MESH_DIR/" > /dev/null 2>&1
    adb -s "$SERIAL" push "$BUILD_DIR/thompson" "$MESH_DIR/" > /dev/null 2>&1
    
    # Set permissions
    adb -s "$SERIAL" shell "chmod +x $MESH_DIR/mesh_node" 2>/dev/null
    adb -s "$SERIAL" shell "chmod +x $MESH_DIR/orchestrator" 2>/dev/null
    adb -s "$SERIAL" shell "chmod +x $MESH_DIR/thompson" 2>/dev/null
    
    # Check if thompson exists
    thompson_EXISTS=$(adb -s "$SERIAL" shell "test -f /data/local/tmp/thompson && echo yes || echo no" | tr -d '\r')
    
    if [ "$thompson_EXISTS" = "no" ]; then
        echo "  ⚠️  Warning: thompson binary not found"
    else
        echo "  ✓ thompson found"
    fi
    
    echo "  ✓ Deployed to $DEVICE_NAME"
    echo ""
    
    i=$((i+1))
done

echo "========================================="
echo "✓ Deployment Complete"
echo "========================================="
echo ""
echo "Deployed to $DEVICE_COUNT device(s)"
echo ""
echo "Next steps:"
echo "  1. Start mesh nodes:  ./start_all.sh"
echo "  2. Monitor devices:   ./build-tools/monitor_live"
echo "  3. Trigger test:      ./build-tools/trigger_orchestrator 0 \"Test prompt\""
echo ""
