#!/usr/bin/env bash

set -e


PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${PROJECT_ROOT}/build"
BIN_DIR="${PROJECT_ROOT}/bin"

TARGET_MODULE="${1:-all}"

echo "Building..."

mkdir -p "$BUILD_DIR"
mkdir -p "$BIN_DIR"

cd "$BUILD_DIR"

echo "Cmake..."
cmake "$PROJECT_ROOT"

CPU_CORES=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)

if [ "$TARGET_MODULE" = "all" ]; then
    echo "Start Compiling [All Module] (Threads: $CPU_CORES)..."
    make -j"$CPU_CORES"
else
    echo "Start Compiling [$TARGET_MODULE] (Threads: $CPU_CORES)..."
    make "$TARGET_MODULE" -j"$CPU_CORES"
fi

echo "Setup Successful! dir: $BIN_DIR"