#!/bin/sh
# Rebuilds the browser version into docs/, which GitHub Pages serves.
# Needs Qt 6 for WebAssembly (single threaded) and the matching Emscripten.
#   QT_WASM=/path/to/qt-wasm tools/build_web.sh
set -e
cd "$(dirname "$0")/.."
: "${QT_WASM:?set QT_WASM to your Qt for WebAssembly folder}"
cmake -B build_web -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DCMAKE_TOOLCHAIN_FILE="$QT_WASM/lib/cmake/Qt6/qt.toolchain.cmake" $CMAKE_EXTRA
cmake --build build_web --target cabin_screen
mkdir -p docs
cp build_web/cabin_screen.js build_web/cabin_screen.wasm build_web/qtloader.js docs/
cp ui/web/index.html docs/
touch docs/.nojekyll
echo "Done. Preview it: python3 -m http.server -d docs 8000"
