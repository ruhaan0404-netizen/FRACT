#!/usr/bin/env bash
# Builds each buggy program twice (plain and with AddressSanitizer), runs both,
# and prints the key lines of each ASan report.
set -u
progs="heap_overflow stack_overflow global_overflow use_after_free double_free intra_object"

for p in $progs; do
    echo "=================== $p"
    g++     -g -O0                                         $p.cpp -o ${p}_plain
    clang++ -g -O0 -fsanitize=address -fno-omit-frame-pointer $p.cpp -o ${p}_asan

    echo "--- plain build:"
    ./${p}_plain 2>&1 | head -n 3
    echo "(exit code ${PIPESTATUS[0]})"

    echo "--- ASan build:"
    ./${p}_asan 2>&1 | grep -E "ERROR: AddressSanitizer|SUMMARY|is located|freed by|previously allocated|WRITE of|READ of|is_admin" | head -n 8
    echo "(exit code ${PIPESTATUS[0]})"
done

echo "=================== ubsan_demo"
clang++ -g -O0 -fsanitize=undefined ubsan_demo.cpp -o ubsan_demo
for k in 0 1 2; do ./ubsan_demo $k 2>&1 | grep -E "runtime error|SUMMARY" ; done

echo "=================== intra_object with UBSan bounds check"
clang++ -g -O0 -fsanitize=bounds intra_object.cpp -o intra_ubsan
./intra_ubsan 2>&1 | grep -E "runtime error|SUMMARY|is_admin" | head -n 3
