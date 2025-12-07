#!/bin/bash
# build_tools.sh - Build monitoring and trigger tools

echo "========================================="
echo "Building Mesh Network Tools"
echo "========================================="
echo ""

# Create build directory
mkdir -p build-tools

echo "Building monitor_live..."
g++ -std=c++17 -pthread -O2 -o build-tools/monitor_live ../monitoring_tools/monitor_live.cpp

if [ $? -ne 0 ]; then
    echo "✗ Failed to build monitor_live"
    exit 1
fi

echo "✓ monitor_live built"

echo ""
echo "Building trigger_orchestrator..."
g++ -std=c++17 -O2 -o build-tools/trigger_orchestrator ../monitoring_tools/trigger_orchestrator.cpp

if [ $? -ne 0 ]; then
    echo "✗ Failed to build trigger_orchestrator"
    exit 1
fi

echo "✓ trigger_orchestrator built"

echo ""
echo "========================================="
echo "✓ All Tools Built Successfully"
echo "========================================="
echo ""
echo "Executables in build-tools/:"
echo "  - monitor_live           Monitor all connected devices"
echo "  - trigger_orchestrator   Trigger orchestration on any device"
echo ""
echo "Usage:"
echo "  ./build-tools/monitor_live"
echo "  ./build-tools/trigger_orchestrator 0 \"Your prompt\""
echo ""