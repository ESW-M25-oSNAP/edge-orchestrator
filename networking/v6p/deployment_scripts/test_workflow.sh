# ===========================================================================
# test_workflow.sh - Complete workflow test
# ===========================================================================

#!/bin/bash
# Test complete workflow with multiple prompts

echo "========================================="
echo "Mesh Network Workflow Test"
echo "========================================="
echo ""

# Get devices
DEVICES=$(adb devices | grep -w "device" | awk '{print $1}')
DEVICE_COUNT=$(echo "$DEVICES" | wc -w | tr -d ' ')

if [ "$DEVICE_COUNT" -eq 0 ]; then
    echo "Error: No devices connected"
    exit 1
fi

echo "Testing with $DEVICE_COUNT device(s)"
echo ""

# Test prompts
PROMPTS=(
    "What is artificial intelligence?"
    "Explain quantum computing briefly"
    "What are the benefits of edge computing?"
    "How does machine learning work?"
)

# Run tests
for i in "${!PROMPTS[@]}"; do
    echo "Test $((i+1))/${#PROMPTS[@]}: ${PROMPTS[$i]}"
    
    # Rotate through devices
    DEVICE_INDEX=$((i % DEVICE_COUNT))
    
    ./build-tools/trigger_orchestrator "$DEVICE_INDEX" "${PROMPTS[$i]}"
    
    echo ""
    echo "Waiting 3 seconds before next test..."
    sleep 3
    echo ""
done

echo "========================================="
echo "✓ Workflow Test Complete"
echo "========================================="
echo ""
echo "Check logs with: ./build-tools/monitor_live --no-clear"
echo ""
