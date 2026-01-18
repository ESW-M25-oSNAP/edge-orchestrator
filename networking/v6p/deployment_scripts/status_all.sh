#!/bin/bash
# status_all.sh - Check status of mesh nodes on all devices

MESH_DIR="/data/local/tmp/mesh_network"

echo "========================================="
echo "Mesh Network Status"
echo "========================================="
echo ""

DEVICES=$(adb devices | grep -w "device" | awk '{print $1}')
DEVICE_COUNT=$(echo "$DEVICES" | wc -w)

if [ "$DEVICE_COUNT" -eq 0 ]; then
    echo "No devices connected"
    exit 0
fi

check_device() {
    local SERIAL=$1
    local INDEX=$2
    
    echo "[$INDEX] Device: $SERIAL"
    
    # Check if mesh_node is running
    PID=$(adb -s "$SERIAL" shell "pgrep mesh_node" 2>/dev/null | tr -d '\r')
    
    if [ -n "$PID" ]; then
        echo "  Status: ✓ Running (PID: $PID)"
    else
        echo "  Status: ✗ Not running"
    fi
    
    # Check NPU flag
    NPU_FLAG=$(adb -s "$SERIAL" shell "cat $MESH_DIR/npu_free.flag 2>/dev/null" | tr -d '\r')
    if [ -n "$NPU_FLAG" ]; then
        echo "  NPU Free: $NPU_FLAG"
    else
        echo "  NPU Free: unknown"
    fi
    
    # Check log file size
    LOG_SIZE=$(adb -s "$SERIAL" shell "ls -lh $MESH_DIR/mesh_node.log 2>/dev/null | awk '{print \$5}'" | tr -d '\r')
    if [ -n "$LOG_SIZE" ]; then
        echo "  Log Size: $LOG_SIZE"
    else
        echo "  Log Size: no log file"
    fi
    
    # Check device config
    if adb -s "$SERIAL" shell "[ -f $MESH_DIR/device_config.json ]" 2>/dev/null; then
        DEVICE_NAME=$(adb -s "$SERIAL" shell "grep device_name $MESH_DIR/device_config.json 2>/dev/null" | sed 's/.*: "\(.*\)".*/\1/' | tr -d '\r')
        if [ -n "$DEVICE_NAME" ]; then
            echo "  Device Name: $DEVICE_NAME"
        fi
    fi
    
    echo ""
}

i=0
for device in $DEVICES; do
    check_device "$device" "$i"
    i=$((i+1))
done

echo "========================================="
echo ""