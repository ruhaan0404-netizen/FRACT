#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build/targets"
mkdir -p "$OUT"

# 1. Toy targets
for name in magic_value checksum nested callchain; do
    dir="$ROOT/targets/toy/$name"
    echo "[build] $name (libFuzzer)"
    clang++ -g -O1 -std=c++17 -fsanitize=fuzzer,address -fno-omit-frame-pointer \
        "$dir/target.cpp" "$ROOT/targets/toy/common/harness_libfuzzer.cpp" \
        -I"$ROOT/targets/toy/common" \
        -o "$OUT/${name}_libfuzzer"

    echo "[build] $name (AFL++)"
    AFL_USE_ASAN=1 afl-clang-fast++ -g -O1 -std=c++17 -fno-omit-frame-pointer \
        "$dir/target.cpp" "$ROOT/targets/toy/common/harness_afl.cpp" \
        -I"$ROOT/targets/toy/common" \
        -o "$OUT/${name}_aflpp"
done

# 2. Week 1 packet parser (3 switchable bugs)
W1_LIB="$ROOT/Week1/LibFuzzer"
W1_AFL="$ROOT/Week1/AFLpp"
for pair in "parser_bug1:-DBUG_STACK" "parser_bug2:-DBUG_UAF" "parser_bug3:-DBUG_HEAP"; do
    name="${pair%%:*}"
    flag="${pair##*:}"
    echo "[build] $name (libFuzzer)"
    clang++ -g -O1 -std=c++17 -fsanitize=fuzzer,address -fno-omit-frame-pointer \
        "$flag" "$W1_LIB/parser.cpp" "$W1_LIB/fuzz_libfuzzer.cpp" \
        -I"$W1_LIB" -o "$OUT/${name}_libfuzzer"

    echo "[build] $name (AFL++)"
    AFL_USE_ASAN=1 afl-clang-fast++ -g -O1 -std=c++17 -fno-omit-frame-pointer \
        "$flag" "$W1_AFL/parser.cpp" "$W1_AFL/fuzz_afl.cpp" \
        -I"$W1_AFL" -o "$OUT/${name}_aflpp"
done

echo "All targets built in $OUT"
