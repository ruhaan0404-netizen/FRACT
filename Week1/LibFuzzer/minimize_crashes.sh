#!/usr/bin/env bash
# Shrinks the first crash found for each bug to a minimal reproducer and prints it.
# Run after ./run_libfuzzer.sh.  Output: minimized/<bug>.bin
mkdir -p minimized
for bug in stack uaf heap; do
    crash=$(ls crashes/${bug}_t1_crash-* 2>/dev/null | head -n 1)
    [ -z "$crash" ] && { echo "$bug: no crash file, skipping"; continue; }
    ./fuzz_$bug -minimize_crash=1 -runs=20000 -exact_artifact_path=minimized/$bug.bin "$crash" > /dev/null 2>&1
    echo "== $bug: $(stat -c %s "$crash") bytes -> $(stat -c %s minimized/$bug.bin) bytes"
    xxd minimized/$bug.bin
    ./fuzz_$bug minimized/$bug.bin 2>&1 | grep -m1 "SUMMARY" | cut -c1-120
done
