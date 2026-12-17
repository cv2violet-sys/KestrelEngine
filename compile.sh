#!/bin/bash

# Your exact verified Slang compiler location
SLANGC_BIN="/opt/shader-slang-bin/bin/slangc"
PROJECT_DIR="/home/violetc/Documents/vulkan-vr-game"

$SLANGC_BIN "$PROJECT_DIR/shader.slang" \
    -target spirv \
    -profile spirv_1_4 \
    -emit-spirv-directly \
    -fvk-use-entrypoint-name \
    -entry vertMain \
    -entry fragMain \
    -o "$PROJECT_DIR/slang.spv"

