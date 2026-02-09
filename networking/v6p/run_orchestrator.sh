#!/bin/bash

# =============================================================================
# Run Orchestrator Script
# =============================================================================

# CONFIGURE THIS VARIABLE
DEVICE1="YOUR_DEVICE1_SERIAL"  # The orchestrator device

# Default prompt
PROMPT="${1:-What is artificial intelligence?}"
PROMPT_LENGTH="${2:-100}"

# Colors
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

echo -e "${YELLOW}=== Running Orchestrator ===${NC}"
echo -e "${BLUE}Device:${NC} $DEVICE1"
echo -e "${BLUE}Prompt:${NC} $PROMPT"
echo -e "${BLUE}Length:${NC} $PROMPT_LENGTH"
echo ""

# Check if device is connected
if ! adb devices | grep -q "$DEVICE1"; then
    echo -e "${RED}✗ Device $DEVICE1 not connected!${NC}"
    exit 1
fi

# Run orchestrator
adb -s $DEVICE1 shell "cd /data/local/tmp/mesh_network && export LD_LIBRARY_PATH=/data/local/tmp:\$LD_LIBRARY_PATH && ./orchestrator_main /data/local/tmp/mesh_network/device_config.json '$PROMPT' $PROMPT_LENGTH"

echo ""
echo -e "${GREEN}=== Orchestration Complete ===${NC}"
echo ""
echo "View full log:"
echo "  adb -s $DEVICE1 shell 'cat /data/local/tmp/mesh_network/orchestrator.log'"
