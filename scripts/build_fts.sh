#!/usr/bin/env bash
set -euo pipefail

# Builds the 3 selected fuzzer-test-suite targets (sqlite, re2, json)
# into build/fts/ in both libFuzzer and AFL++ modes.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
FTS="$ROOT/targets/fuzzer_test_suite"
OUT="$ROOT/build/fts"
BRIDGE="$ROOT/targets/toy/common/afl_libfuzzer_bridge.cpp"

if [ ! -d "$FTS" ]; then
    echo "Missing $FTS. Clone https://github.com/google/fuzzer-test-suite.git there first." >&2
    exit 1
fi

# 1. sqlite-2016-11-14 (self-contained in fuzzer-test-suite)
mkdir -p "$OUT/sqlite"
(
    cd "$OUT/sqlite"
    FUZZING_ENGINE=fsanitize_fuzzer "$FTS/sqlite-2016-11-14/build.sh"
    AFL_USE_ASAN=1 afl-clang-fast -O2 -fno-omit-frame-pointer -gline-tables-only \
        -c "$FTS/sqlite-2016-11-14/sqlite3.c" -o sqlite3_afl.o
    AFL_USE_ASAN=1 afl-clang-fast -O2 -fno-omit-frame-pointer -gline-tables-only \
        -c "$FTS/sqlite-2016-11-14/ossfuzz.c" -o ossfuzz_afl.o
    AFL_USE_ASAN=1 afl-clang-fast++ -O2 -fno-omit-frame-pointer -gline-tables-only \
        sqlite3_afl.o ossfuzz_afl.o "$BRIDGE" -ldl -pthread -o sqlite-2016-11-14_aflpp
)

# 2. re2-2014-12-09
if [ ! -d "$OUT/re2/SRC/.git" ]; then
    mkdir -p "$OUT/re2"
    git clone https://github.com/google/re2.git "$OUT/re2/SRC"
fi
(
    cd "$OUT/re2/SRC"
    git reset --hard 499ef7eff7455ce9c9fae86111d4a77b6ac335de
    make clean >/dev/null 2>&1 || true
    make -j "$(nproc)" CC=clang CXX=clang++ \
        CXXFLAGS="-O2 -fno-omit-frame-pointer -gline-tables-only -fsanitize=address,fuzzer-no-link -std=gnu++14" \
        obj/libre2.a
    clang++ -O2 -fno-omit-frame-pointer -gline-tables-only -fsanitize=address,fuzzer -std=gnu++14 \
        "$FTS/re2-2014-12-09/target.cc" -I . obj/libre2.a -lpthread \
        -o "$OUT/re2/re2-2014-12-09_libfuzzer"
)
mkdir -p "$OUT/re2_afl"
rm -rf "$OUT/re2_afl/SRC"
cp -r "$OUT/re2/SRC" "$OUT/re2_afl/SRC"
(
    cd "$OUT/re2_afl/SRC"
    make clean >/dev/null 2>&1 || true
    AFL_USE_ASAN=1 make -j "$(nproc)" CC=afl-clang-fast CXX=afl-clang-fast++ \
        CXXFLAGS="-O2 -fno-omit-frame-pointer -gline-tables-only -std=gnu++14" obj/libre2.a
    AFL_USE_ASAN=1 afl-clang-fast++ -O2 -fno-omit-frame-pointer -gline-tables-only -std=gnu++14 \
        "$FTS/re2-2014-12-09/target.cc" "$BRIDGE" -I . obj/libre2.a -lpthread \
        -o "$OUT/re2_afl/re2-2014-12-09_aflpp"
)

# 3. json-2017-02-12
if [ ! -d "$OUT/json/SRC/.git" ]; then
    mkdir -p "$OUT/json"
    git clone https://github.com/nlohmann/json.git "$OUT/json/SRC"
fi
(
    cd "$OUT/json/SRC"
    git reset --hard b04543ecc58188a593f8729db38c2c87abd90dc3
    clang++ -O2 -fno-omit-frame-pointer -gline-tables-only -fsanitize=address,fuzzer -std=c++14 \
        -I src test/src/fuzzer-parse_json.cpp -o "$OUT/json/json-2017-02-12_libfuzzer"
    AFL_USE_ASAN=1 afl-clang-fast++ -O2 -fno-omit-frame-pointer -gline-tables-only -std=c++14 \
        -I src test/src/fuzzer-parse_json.cpp "$BRIDGE" -o "$OUT/json/json-2017-02-12_aflpp"
)

echo "Built sqlite, re2, and json in $OUT"
