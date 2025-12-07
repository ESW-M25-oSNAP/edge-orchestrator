#!/bin/bash
# build_android.sh - Cross-compile for Android using Android NDK

echo "========================================="
echo "Building for Android (ARM64)"
echo "========================================="
echo ""

# Check for Android NDK
if [ -z "$ANDROID_NDK_HOME" ]; then
    echo "Error: ANDROID_NDK_HOME not set"
    echo "Please set it to your NDK installation path:"
    echo "  export ANDROID_NDK_HOME=/path/to/ndk"
    exit 1
fi

if [ ! -d "$ANDROID_NDK_HOME" ]; then
    echo "Error: ANDROID_NDK_HOME directory does not exist: $ANDROID_NDK_HOME"
    exit 1
fi

# Create build directory
mkdir -p build-android
cd build-android

# Configure with CMake for Android
echo "Configuring for Android ARM64..."
cmake .. \
    -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-24 \
    -DANDROID_STL=c++_shared

if [ $? -ne 0 ]; then
    echo "✗ CMake configuration failed"
    exit 1
fi

# Build
echo ""
echo "Building..."
make -j$(nproc)

if [ $? -ne 0 ]; then
    echo "✗ Build failed"
    exit 1
fi

echo ""
echo "========================================="
echo "✓ Android Build Complete!"
echo "========================================="
echo ""
echo "Executables built for ARM64:"
ls -lh mesh_node orchestrator
echo ""
echo "To deploy to devices:"
echo "  ./deploy_all.sh"
echo ""