#!/bin/bash
# ===========================================================================
# start_all.sh - Start mesh nodes with Library Path Fix
# ===========================================================================

# 1. Define locations
STORAGE_DIR="/data/local/tmp/mesh_network"
EXEC_DIR="/data/local/tmp/mesh_network"
# 2. Define where your .so file lives (You said /data/local/tmp/)
LIB_PATH="/data/local/tmp"

echo "========================================="
echo "Starting Mesh Nodes"
echo "========================================="
echo ""

DEVICES=$(adb devices | grep -w "device" | awk '{print $1}')

for SERIAL in $DEVICES; do
    echo "Processing $SERIAL..."
    
    # Kill old processes
    adb -s "$SERIAL" shell "pkill mesh_node" 2>/dev/null
    
    # Prepare Execution Directory
    adb -s "$SERIAL" shell "mkdir -p $EXEC_DIR"
    
    # Copy files from Storage (SD Card) to Exec (Tmp)
    # We ignore errors on config copy to check later, but binaries must copy
    adb -s "$SERIAL" shell "cp $STORAGE_DIR/mesh_node $EXEC_DIR/"
    adb -s "$SERIAL" shell "cp $STORAGE_DIR/orchestrator $EXEC_DIR/" 2>/dev/null
    adb -s "$SERIAL" shell "cp $STORAGE_DIR/device_config.json $EXEC_DIR/" 2>/dev/null
    
    # Make executable
    adb -s "$SERIAL" shell "chmod +x $EXEC_DIR/mesh_node"
    
    # --- THE FIX IS HERE ---
    # We export LD_LIBRARY_PATH before running ./mesh_node
    CMD="export LD_LIBRARY_PATH=$LIB_PATH:\$LD_LIBRARY_PATH && cd $EXEC_DIR && ./mesh_node device_config.json > $STORAGE_DIR/mesh_node.log 2>&1 &"
    
    adb -s "$SERIAL" shell "$CMD" &
    
    sleep 1
    
    # Verification
    RUNNING=$(adb -s "$SERIAL" shell "pgrep mesh_node" 2>/dev/null | tr -d '\r')
    if [ -n "$RUNNING" ]; then
        echo "  ✓ Started (PID: $RUNNING)"
    else
        echo "  ✗ Failed to start. Checking log:"
        adb -s "$SERIAL" shell "cat $STORAGE_DIR/mesh_node.log" | head -n 2
    fi
    echo ""
done

echo "========================================="
echo "✓ All Mesh Nodes Started"
echo "========================================="
echo ""
echo "To monitor: ./build-tools/monitor_live"
echo "To stop:    ./stop_all.sh"
echo ""