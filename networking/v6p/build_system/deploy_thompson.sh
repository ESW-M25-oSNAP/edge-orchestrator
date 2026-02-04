#!/bin/bash
# Quick deploy thompson - uses llama.cpp directory which already has libraries

set -e

DEVICE_SERIAL=${1:-$(adb devices | grep -w "device" | head -1 | awk '{print $1}')}

if [ -z "$DEVICE_SERIAL" ]; then
    echo "Error: No device found"
    exit 1
fi

echo "Deploying Thompson Sampler to $DEVICE_SERIAL..."

# Push thompson binary to llama.cpp directory (which already has C++ libs)
echo "Pushing thompson binary to llama.cpp directory..."
adb -s "$DEVICE_SERIAL" push build-android/thompson /data/local/tmp/cppllama-bundle/llama.cpp/

# Set permissions
echo "Setting permissions..."
adb -s "$DEVICE_SERIAL" shell "chmod +x /data/local/tmp/cppllama-bundle/llama.cpp/thompson"

# Also create a symlink in /data/local/tmp for convenience
echo "Creating symlink in /data/local/tmp..."
adb -s "$DEVICE_SERIAL" shell "ln -sf /data/local/tmp/cppllama-bundle/llama.cpp/thompson /data/local/tmp/thompson" 2>/dev/null || true

echo ""
echo "✓ Deployment complete!"
echo ""
echo "Thompson binary deployed to: /data/local/tmp/cppllama-bundle/llama.cpp/thompson"
echo ""
echo "To test, run:"
echo "  adb -s $DEVICE_SERIAL shell"
echo "  cd /data/local/tmp/cppllama-bundle/llama.cpp"
echo "  export LD_LIBRARY_PATH=./build/bin:\$LD_LIBRARY_PATH"
echo "  ./thompson score 0.5 0.5 0.200 150"
echo ""
echo "Or in one command:"
echo "  adb -s $DEVICE_SERIAL shell 'cd /data/local/tmp/cppllama-bundle/llama.cpp && export LD_LIBRARY_PATH=./build/bin:\$LD_LIBRARY_PATH && ./thompson score 0.5 0.5 0.200 150'"
