# ===========================================================================
# stop_all.sh - Stop mesh nodes on all connected devices
# ===========================================================================

#!/bin/bash
# Stop all mesh nodes

echo "========================================="
echo "Stopping Mesh Nodes"
echo "========================================="
echo ""

DEVICES=$(adb devices | grep -w "device" | awk '{print $1}')
DEVICE_COUNT=$(echo "$DEVICES" | wc -w | tr -d ' ')

if [ "$DEVICE_COUNT" -eq 0 ]; then
    echo "No devices connected"
    exit 0
fi

get_device_name() {
    local SERIAL=$1
    local NAME=$(adb -s "$SERIAL" shell "cat /data/local/tmp/mesh_network/device_config.json 2>/dev/null | grep device_name" | grep -o '"device_name"[[:space:]]*:[[:space:]]*"[^"]*"' | sed 's/.*"\([^"]*\)".*/\1/')
    if [ -n "$NAME" ]; then
        echo "$NAME"
    else
        echo "Device-$SERIAL"
    fi
}

for SERIAL in $DEVICES; do
    DEVICE_NAME=$(get_device_name "$SERIAL")
    echo "Stopping $DEVICE_NAME..."
    adb -s "$SERIAL" shell "pkill mesh_node; pkill orchestrator" 2>/dev/null
    sleep 0.5
done

echo ""
echo "✓ All mesh nodes stopped"
echo ""
