#!/bin/bash
# Build script for GRIDLOCK '02 split source

set -e

echo "Building GRIDLOCK '02 from split source files..."

cd src

clang++ -std=c++17 -O2 -Wall -Wextra \
    main.cpp \
    -o gridlock \
    -framework Cocoa \
    -framework OpenGL \
    -framework CoreText \
    -framework CoreGraphics \
    -framework AudioToolbox

echo "Build successful! Run with: ./src/gridlock"
