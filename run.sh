#!/bin/sh
# Builds everything if needed, then opens the app with the car built in.
set -e
cd "$(dirname "$0")"
if command -v brew >/dev/null 2>&1; then QT="$(brew --prefix);$(brew --prefix qt)"; else QT=""; fi
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH="$QT"
cmake --build build
if [ ! -x build/cabin_screen ]; then
    echo "The screen was not built because Qt 6 was not found. On a Mac: brew install qt"
    exit 1
fi
./build/cabin_screen --demo
