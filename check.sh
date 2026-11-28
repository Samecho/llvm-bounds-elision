#!/usr/bin/env bash
set -euo pipefail
cmake -S . -B build -G Ninja -DLLVM_DIR=/usr/lib/llvm-18/lib/cmake/llvm -DCMAKE_BUILD_TYPE=Release
cmake --build build
python3 /usr/lib/llvm-18/build/utils/lit/lit.py -v test
