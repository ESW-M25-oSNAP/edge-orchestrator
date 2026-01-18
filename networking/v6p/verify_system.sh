#!/bin/bash
# verify_system.sh - Complete system verification and health check

set -e

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[0;33m'
BLUE='\033[0;34m'
CYAN='\033[0;36m'
RESET='\033[0m'

# Counters
TOTAL_CHECKS=0
PASSED_CHECKS=0
FAILED_CHECKS=0

# Test result functions
pass_test() {
    echo -e "${GREEN}✓${RESET} $1"
    PASSED_CHECKS=$((PASSED_CHECKS + 1))
    TOTAL_CHECKS=$((TOTAL_CHECKS + 1))
}

fail_test() {
    echo -e "${RED}✗${RESET} $1"
    FAILED_CHECKS=$((FAILED_CHECKS + 1))
    TOTAL_CHECKS=$((TOTAL_CHECKS + 1))
}

warn_test() {
    echo -e "${YELLOW}⚠${RESET} $1"
}

info_test() {
    echo -e "${BLUE}ℹ${RESET} $1"
}

section() {
    echo ""
    echo -e "${CYAN}=========================================${RESET}"
    echo -e "${CYAN}$1${RESET}"
    echo -e "${CYAN}=========================================${RESET}"
}

# Main verification
main() {
    echo -e "${CYAN}"
    echo "╔═══════════════════════════════════════╗"
    echo "║   Mesh Network System Verification   ║"
    echo "╔═══════════════════════════════════════╗"
    echo -e "${RESET}"
    
    # 1. Check build environment
    section "1. Build Environment"
    
    if command -v g++ &> /dev/null; then
        GCC_VERSION=$(g++ --version | head -1)
        pass_test "g++ found: $GCC_VERSION"
    else
        fail_test "g++ not found - install: apt-get install g++"
    fi
    
    if command -v cmake &> /dev/null; then
        CMAKE_VERSION=$(cmake --version | head -1)
        pass_test "cmake found: $CMAKE_VERSION"
    else
        warn_test "cmake not found (optional)"
    fi
    
    if [ -n "$ANDROID_NDK_HOME" ]; then
        pass_test "ANDROID_NDK_HOME set: $ANDROID_NDK_HOME"
        if [ -d "$ANDROID_NDK_HOME" ]; then
            pass_test "NDK directory exists"
        else
            fail_test "NDK directory not found"
        fi
    else
        warn_test "ANDROID_NDK_HOME not set (needed for Android builds)"
    fi
    
    # 2. Check source files
    section "2. Source Files"
    
    REQUIRED_FILES=(
        "mesh_network.h"
        "mesh_network.cpp"
        "mesh_node_main.cpp"
        "orchestrator_main.cpp"
        "monitor_live.cpp"
        "trigger_orchestrator.cpp"
    )
    
    for file in "${REQUIRED_FILES[@]}"; do
        if [ -f "$file" ]; then
            pass_test "Source file exists: $file"
        else
            fail_test "Missing source file: $file"
        fi
    done
    
    # 3. Check build scripts
    section "3. Build Scripts"
    
    BUILD_SCRIPTS=(
        "build_tools.sh"
        "build_android.sh"
        "deploy_all.sh"
        "start_all.sh"
        "stop_all.sh"
    )
    
    for script in "${BUILD_SCRIPTS[@]}"; do
        if [ -f "$script" ]; then
            if [ -x "$script" ]; then
                pass_test "Build script ready: $script"
            else
                warn_test "Build script not executable: $script (run: chmod +x $script)"
            fi
        else
            warn_test "Build script missing: $script"
        fi
    done
    
    # 4. Check ADB and devices
    section "4. ADB & Connected Devices"
    
    if command -v adb &> /dev/null; then
        ADB_VERSION=$(adb --version | head -1)
        pass_test "adb found: $ADB_VERSION"
        
        # Get connected devices
        DEVICES=$(adb devices | grep -w "device" | awk '{print $1}')
        DEVICE_COUNT=$(echo "$DEVICES" | wc -w | tr -d ' ')
        
        if [ "$DEVICE_COUNT" -gt 0 ]; then
            pass_test "Found $DEVICE_COUNT connected device(s)"
            
            # Check each device
            i=0
            for SERIAL in $DEVICES; do
                info_test "  Device $i: $SERIAL"
                
                # Check config
                CONFIG_EXISTS=$(adb -s "$SERIAL" shell "test -f /data/local/tmp/mesh_network/device_config.json && echo yes || echo no" | tr -d '\r')
                if [ "$CONFIG_EXISTS" = "yes" ]; then
                    pass_test "    Config file exists"
                    
                    # Get device name
                    DEVICE_NAME=$(adb -s "$SERIAL" shell "cat /data/local/tmp/mesh_network/device_config.json 2>/dev/null | grep device_name" | grep -o '"device_name"[[:space:]]*:[[:space:]]*"[^"]*"' | sed 's/.*"\([^"]*\)".*/\1/')
                    if [ -n "$DEVICE_NAME" ]; then
                        info_test "    Name: $DEVICE_NAME"
                    fi
                else
                    warn_test "    Config file missing"
                fi
                
                # Check multilin
                MULTILIN_EXISTS=$(adb -s "$SERIAL" shell "test -f /data/local/tmp/multilin && echo yes || echo no" | tr -d '\r')
                if [ "$MULTILIN_EXISTS" = "yes" ]; then
                    pass_test "    multilin binary present"
                else
                    warn_test "    multilin binary missing (run: cd device_scripts && ./deploy_multilin.sh)"
                fi
                
                i=$((i+1))
            done
        else
            warn_test "No devices connected (connect devices for full test)"
        fi
    else
        fail_test "adb not found - install Android SDK platform-tools"
    fi
    
    # 5. Try to build monitoring tools
    section "5. Build Test (Monitoring Tools)"
    
    if [ -f "monitor_live.cpp" ] && [ -f "trigger_orchestrator.cpp" ]; then
        echo "Attempting to build monitoring tools..."
        
        mkdir -p build-test 2>/dev/null
        
        if g++ -std=c++17 -pthread -O2 -o build-test/monitor_live monitor_live.cpp 2>/dev/null; then
            pass_test "monitor_live builds successfully"
            
            # Test execution
            if ./build-test/monitor_live --help &> /dev/null; then
                pass_test "monitor_live executes"
            else
                warn_test "monitor_live builds but may have runtime issues"
            fi
        else
            fail_test "monitor_live failed to build"
        fi
        
        if g++ -std=c++17 -O2 -o build-test/trigger_orchestrator trigger_orchestrator.cpp 2>/dev/null; then
            pass_test "trigger_orchestrator builds successfully"
            
            if ./build-test/trigger_orchestrator --help &> /dev/null; then
                pass_test "trigger_orchestrator executes"
            else
                warn_test "trigger_orchestrator builds but may have runtime issues"
            fi
        else
            fail_test "trigger_orchestrator failed to build"
        fi
        
        # Cleanup
        rm -rf build-test
    else
        warn_test "Skipping build test - source files missing"
    fi
    
    # 6. Check existing builds
    section "6. Existing Builds"
    
    if [ -d "build-tools" ]; then
        if [ -f "build-tools/monitor_live" ] && [ -x "build-tools/monitor_live" ]; then
            pass_test "monitor_live binary ready"
        else
            warn_test "monitor_live not built (run: ./build_tools.sh)"
        fi
        
        if [ -f "build-tools/trigger_orchestrator" ] && [ -x "build-tools/trigger_orchestrator" ]; then
            pass_test "trigger_orchestrator binary ready"
        else
            warn_test "trigger_orchestrator not built (run: ./build_tools.sh)"
        fi
    else
        warn_test "build-tools directory not found (run: ./build_tools.sh)"
    fi
    
    if [ -d "build-android" ]; then
        if [ -f "build-android/mesh_node" ]; then
            pass_test "Android mesh_node binary exists"
        else
            warn_test "mesh_node not built for Android"
        fi
        
        if [ -f "build-android/orchestrator" ]; then
            pass_test "Android orchestrator binary exists"
        else
            warn_test "orchestrator not built for Android"
        fi
    else
        warn_test "build-android directory not found (run: ./build_android.sh)"
    fi
    
    # 7. Check deployed binaries on devices
    if [ "$DEVICE_COUNT" -gt 0 ]; then
        section "7. Deployed Binaries on Devices"
        
        for SERIAL in $DEVICES; do
            MESH_NODE_EXISTS=$(adb -s "$SERIAL" shell "test -f /data/local/tmp/mesh_network/mesh_node && echo yes || echo no" | tr -d '\r')
            ORCH_EXISTS=$(adb -s "$SERIAL" shell "test -f /data/local/tmp/mesh_network/orchestrator && echo yes || echo no" | tr -d '\r')
            
            if [ "$MESH_NODE_EXISTS" = "yes" ]; then
                pass_test "mesh_node deployed on $SERIAL"
            else
                warn_test "mesh_node not deployed on $SERIAL"
            fi
            
            if [ "$ORCH_EXISTS" = "yes" ]; then
                pass_test "orchestrator deployed on $SERIAL"
            else
                warn_test "orchestrator not deployed on $SERIAL"
            fi
        done
    fi
    
    # 8. Summary
    section "Summary"
    
    echo ""
    echo "Total Checks: $TOTAL_CHECKS"
    echo -e "${GREEN}Passed: $PASSED_CHECKS${RESET}"
    echo -e "${RED}Failed: $FAILED_CHECKS${RESET}"
    echo ""
    
    if [ "$FAILED_CHECKS" -eq 0 ]; then
        echo -e "${GREEN}╔═══════════════════════════════════════╗${RESET}"
        echo -e "${GREEN}║   ✓ System Verification PASSED       ║${RESET}"
        echo -e "${GREEN}╚═══════════════════════════════════════╝${RESET}"
        echo ""
        echo "Your system is ready! Next steps:"
        echo "  1. Build tools:      ./build_tools.sh"
        echo "  2. Build Android:    ./build_android.sh"
        echo "  3. Deploy:           ./deploy_all.sh"
        echo "  4. Start mesh:       ./start_all.sh"
        echo "  5. Monitor:          ./build-tools/monitor_live"
        echo "  6. Test:             ./build-tools/trigger_orchestrator 0 \"Test\""
        echo ""
        return 0
    else
        echo -e "${YELLOW}╔═══════════════════════════════════════╗${RESET}"
        echo -e "${YELLOW}║   ⚠ System Verification WARNINGS     ║${RESET}"
        echo -e "${YELLOW}╚═══════════════════════════════════════╝${RESET}"
        echo ""
        echo "Some components need attention. Check the warnings above."
        echo ""
        return 1
    fi
}

# Run verification
main

exit $?