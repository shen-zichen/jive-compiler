#!/bin/bash

# Get the directory where this script lives (code/)
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_DIR/build"
JIVE_DIR="$PROJECT_DIR/jive_programs"

mkdir -p "$BUILD_DIR"

gcc -Wall -ggdb "$SCRIPT_DIR/main.c" -o "$BUILD_DIR/compiler"
ret_val=$?
if [ $ret_val -ne 0 ]; then
    echo "ERROR: failed to build"
    exit $ret_val
fi

echo "Build successful"
echo ""

for jive_file in "$JIVE_DIR"/*.jive; do
    filename=$(basename "$jive_file")
    echo "=== $filename ==="
    "$BUILD_DIR/compiler" "$jive_file" -o "$BUILD_DIR/${filename%.jive}.asm"
    ret_val=$?
    if [ $ret_val -ne 0 ]; then
        echo "ERROR: Compiler returned an error on $filename"
        echo ""
        continue
    fi
    echo "Generated ${filename%.jive}.asm"
    echo ""
done