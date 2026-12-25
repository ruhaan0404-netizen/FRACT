#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

clang++ -O0 -fno-omit-frame-pointer -fsanitize-coverage=inline-8bit-counters -c target.cpp -o target_block.o
clang++ -O0 -DMODE_BLOCK driver.cpp target_block.o -o demo_block
./demo_block

echo "---"

clang++ -O0 -fno-omit-frame-pointer -fsanitize-coverage=trace-pc-guard -c target.cpp -o target_edge.o
clang++ -O0 -DMODE_EDGE driver.cpp target_edge.o -o demo_edge
./demo_edge

clang++ -S -emit-llvm -O0 target.cpp -o target.ll
opt -passes=dot-cfg -disable-output target.ll
