#!/usr/bin/env bash
set -euo pipefail
ulimit -c 0
cmake -S . -B build -G Ninja -DLLVM_DIR=/usr/lib/llvm-18/lib/cmake/llvm -DCMAKE_BUILD_TYPE=Release
cmake --build build
python3 /usr/lib/llvm-18/build/utils/lit/lit.py -v test
mkdir -p out
opt-18 -passes='default<O2>' -verify-each -S test/scan.ll -o out/o2.ll
opt-18 -load-pass-plugin=build/BoundsElision.so -passes='function(bounds-elision,simplifycfg),default<O2>' -verify-each -S test/scan.ll -o out/pass.ll
for variant in o2 pass; do
    clang-18 -Wno-override-module -c out/"$variant".ll -o out/"$variant".o
    clang-18 -O2 test/driver.c out/"$variant".o -o out/"$variant"
done
python3 bench.py
