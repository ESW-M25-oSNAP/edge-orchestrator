#!/bin/bash

# Mesh Network Device Configuration Script
# Automatically discovers connected devices, configures peer relationships, and deploys configs

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Temporary directory for config files
TMP_CONFIG_DIR="/tmp/mesh_configs"
mkdir -p "$TMP_CONFIG_DIR"

echo -e "${BLUE}╔════════════════════════════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║        Mesh Network Device Configuration Tool                  ║${NC}"
echo -e "${BLUE}╚════════════════════════════════════════════════════════════════╝${NC}"
echo ""

# Step 1: Discover connected devices
echo -e "${YELLOW}[1/4]${NC} Discovering connected ADB devices..."
DEVICES=$(adb devices -l | grep "device" | grep -v "List of devices" | awk '{print $1}')

if [ -z "$DEVICES" ]; then
    echo -e "${RED}✗ No ADB devices found. Please connect devices and try again.${NC}"
    exit 1
fi

DEVICE_ARRAY=($DEVICES)
NUM_DEVICES=${#DEVICE_ARRAY[@]}

echo -e "${GREEN}✓ Found ${NUM_DEVICES} device(s)${NC}"
echo ""

# Step 2: Gather device information
echo -e "${YELLOW}[2/4]${NC} Gathering device information..."
declare -A DEVICE_IPS
declare -A DEVICE_NAMES
declare -A DEVICE_HAS_NPU

for i in "${!DEVICE_ARRAY[@]}"; do
    DEVICE="${DEVICE_ARRAY[$i]}"
    DEVICE_NUM=$((i + 1))
    
    echo -e "\n${BLUE}Device ${DEVICE_NUM}/${NUM_DEVICES}: ${DEVICE}${NC}"
    
    # Get IP address (non-loopback)
    IP=$(adb -s "$DEVICE" shell "ifconfig 2>/dev/null | grep -A1 'inet ' | grep 'inet addr' | grep -v '127.0.0.1' | head -1 | sed 's/.*inet addr:\([^ ]*\).*/\1/'" 2>/dev/null || echo "")
    
    if [ -z "$IP" ]; then
        # Fallback: try ip addr show
        IP=$(adb -s "$DEVICE" shell "ip addr show 2>/dev/null | grep 'inet ' | grep -v 'inet6' | grep -v '127.0.0.1' | head -1 | sed 's/.*inet \([^ ]*\)\/.*/\1/'" 2>/dev/null || echo "")
    fi
    
    if [ -z "$IP" ]; then
        echo -e "${RED}✗ Could not determine IP address${NC}"
        exit 1
    fi
    
    echo -e "${GREEN}  IP Address: ${IP}${NC}"
    DEVICE_IPS[$DEVICE]=$IP
    
    # Prompt for device name (with timeout for non-interactive mode)
    echo -n "  Enter device name (e.g., DeviceA, DeviceB): "
    read -t 5 DEVICE_NAME || DEVICE_NAME=""
    
    if [ -z "$DEVICE_NAME" ]; then
        DEVICE_NAME="Device$((i + 1))"
    fi
    echo -e "${GREEN}${DEVICE_NAME}${NC}"
    DEVICE_NAMES[$DEVICE]=$DEVICE_NAME
    
    # Prompt for NPU availability (with timeout for non-interactive mode)
    echo -n "  Does this device have NPU? (y/n): "
    read -t 5 HAS_NPU || HAS_NPU="n"
    
    if [[ "$HAS_NPU" =~ ^[Yy]$ ]]; then
        DEVICE_HAS_NPU[$DEVICE]="true"
        echo -e "${GREEN}Yes${NC}"
    else
        DEVICE_HAS_NPU[$DEVICE]="false"
        echo -e "${GREEN}No${NC}"
    fi
done

echo -e "\n${GREEN}✓ Device information gathered${NC}"
echo ""

# Step 3: Generate configuration files
echo -e "${YELLOW}[3/4]${NC} Generating configuration files..."

for DEVICE in "${!DEVICE_NAMES[@]}"; do
    DEVICE_NAME="${DEVICE_NAMES[$DEVICE]}"
    DEVICE_IP="${DEVICE_IPS[$DEVICE]}"
    DEVICE_NPU="${DEVICE_HAS_NPU[$DEVICE]}"
    
    # Start building the JSON config
    CONFIG_FILE="$TMP_CONFIG_DIR/${DEVICE_NAME}_config.json"
    
    cat > "$CONFIG_FILE" << EOF
{
  "device_name": "${DEVICE_NAME}",
  "listen_port": 5000,
  "has_npu": ${DEVICE_NPU},
  "peers": [
EOF
    
    # Add all other devices as peers
    FIRST_PEER=true
    for OTHER_DEVICE in "${!DEVICE_NAMES[@]}"; do
        if [ "$DEVICE" != "$OTHER_DEVICE" ]; then
            OTHER_NAME="${DEVICE_NAMES[$OTHER_DEVICE]}"
            OTHER_IP="${DEVICE_IPS[$OTHER_DEVICE]}"
            
            if [ "$FIRST_PEER" = false ]; then
                echo "," >> "$CONFIG_FILE"
            fi
            
            cat >> "$CONFIG_FILE" << EOF
    {
      "name": "${OTHER_NAME}",
      "ip": "${OTHER_IP}",
      "port": 5000
    }
EOF
            FIRST_PEER=false
        fi
    done
    
    cat >> "$CONFIG_FILE" << EOF

  ]
}
EOF
    
    echo -e "${GREEN}✓ Generated config for ${DEVICE_NAME}${NC}"
done

echo ""

# Step 4: Deploy configuration files to devices
echo -e "${YELLOW}[4/4]${NC} Deploying configuration files to devices..."

for DEVICE in "${!DEVICE_NAMES[@]}"; do
    DEVICE_NAME="${DEVICE_NAMES[$DEVICE]}"
    CONFIG_FILE="$TMP_CONFIG_DIR/${DEVICE_NAME}_config.json"
    
    # Push to device
    adb -s "$DEVICE" push "$CONFIG_FILE" /data/local/tmp/mesh_network/device_config.json > /dev/null 2>&1
    
    if [ $? -eq 0 ]; then
        echo -e "${GREEN}✓ Deployed config to ${DEVICE_NAME} (${DEVICE})${NC}"
    else
        echo -e "${RED}✗ Failed to deploy config to ${DEVICE_NAME}${NC}"
    fi
    
    # Verify the deployment
    DEPLOYED_NAME=$(adb -s "$DEVICE" shell cat /data/local/tmp/mesh_network/device_config.json 2>/dev/null | grep '"device_name"' | sed 's/.*"device_name": "\([^"]*\)".*/\1/')
    if [ "$DEPLOYED_NAME" = "$DEVICE_NAME" ]; then
        echo -e "  ${GREEN}Verified: device_name = ${DEPLOYED_NAME}${NC}"
    fi
done

echo ""
echo -e "${BLUE}╔════════════════════════════════════════════════════════════════╗${NC}"
echo -e "${GREEN}✓ Configuration Complete!${NC}"
echo -e "${BLUE}╚════════════════════════════════════════════════════════════════╝${NC}"
echo ""

# Display summary
echo -e "${YELLOW}Configuration Summary:${NC}"
echo ""
for DEVICE in "${!DEVICE_NAMES[@]}"; do
    DEVICE_NAME="${DEVICE_NAMES[$DEVICE]}"
    DEVICE_IP="${DEVICE_IPS[$DEVICE]}"
    DEVICE_NPU="${DEVICE_HAS_NPU[$DEVICE]}"
    NUM_PEERS=$((NUM_DEVICES - 1))
    
    echo -e "  ${BLUE}${DEVICE_NAME}${NC}"
    echo -e "    Serial: ${DEVICE}"
    echo -e "    IP: ${DEVICE_IP}"
    echo -e "    NPU: ${DEVICE_NPU}"
    echo -e "    Peers: ${NUM_PEERS}"
    echo ""
done

# Optional: Restart mesh_node services
echo -e "${YELLOW}Next steps:${NC}"
echo "1. Restart mesh_node on all devices"
echo "2. Run orchestrator tests"
echo ""
echo -e "${BLUE}To restart mesh_node services, run:${NC}"
echo "  ./restart_mesh_nodes.sh"
echo ""

# Cleanup
rm -rf "$TMP_CONFIG_DIR"

echo -e "${GREEN}Done!${NC}"
