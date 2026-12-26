#!/bin/sh
# Builds build/lib/libeacp_flow.dylib. The first run downloads eacp at the
# commit pinned in native/CMakeLists.txt. Extra arguments go to CMake, such as
# -DCPM_eacp_SOURCE=/path/to/eacp to build against a local checkout.
set -eu
cd "$(dirname "$0")/.."
cmake -S native -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build
