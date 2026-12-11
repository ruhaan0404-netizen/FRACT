#!/usr/bin/env bash
# Builds one fuzzer per bug, runs libFuzzer several times on each, and records
# how long it took to find the bug. Crash inputs are kept in crashes/.
# Usage: ./run_libfuzzer.sh [trials=5] [seconds_per_trial=60]
set -u
TRIALS=${1:-5}
LIMIT=${2:-60}

mkdir -p crashes logs work
./make_seeds.sh

# The ASan error type each bug should produce (used to check we found the RIGHT bug).
declare -A EXPECT=( [stack]=stack-buffer-overflow [uaf]=heap-use-after-free
                    [heap]=heap-buffer-overflow    [control]=none )

echo "bug,trial,found,seconds,approx_execs,error_type,expected,crash_file" > results_libfuzzer.csv

for bug in stack uaf heap control; do
    flag=""
    [ "$bug" != control ] && flag="-DBUG_${bug^^}"
    clang++ -g -O1 -std=c++17 -fsanitize=fuzzer,address -fno-omit-frame-pointer \
        $flag parser.cpp fuzz_libfuzzer.cpp -o fuzz_$bug || exit 1

    n=$TRIALS
    [ "$bug" = control ] && n=1            # the bug-free control needs only one run

    for t in $(seq 1 "$n"); do
        corpus=work/${bug}_t$t             # libFuzzer writes new inputs into this directory
        prefix=crashes/${bug}_t${t}_
        log=logs/${bug}_t$t.log
        rm -rf "$corpus" ${prefix}*; mkdir -p "$corpus"

        start=$(date +%s.%N)
        ./fuzz_$bug "$corpus" seeds -seed="$t" -max_total_time="$LIMIT" \
            -artifact_prefix="$prefix" > "$log" 2>&1
        end=$(date +%s.%N)
        secs=$(awk -v s="$start" -v e="$end" 'BEGIN { printf "%.2f", e - s }')

        # libFuzzer logs a "#<count>" line now and then; the last one is a close lower bound on executions.
        execs=$(grep -E '^#[0-9]+' "$log" | tail -n 1 | sed -E 's/^#([0-9]+).*/\1/')
        [ -z "$execs" ] && execs=0

        crash=$(ls ${prefix}crash-* 2>/dev/null | head -n 1)
        if [ -n "$crash" ]; then
            found=1
            type=$(grep -m1 -oE "ERROR: AddressSanitizer: [a-z-]+" "$log" | awk '{print $3}')
            [ -z "$type" ] && type=other
        else
            found=0; type=none; crash=none
        fi
        echo "$bug,$t,$found,$secs,$execs,$type,${EXPECT[$bug]},$crash" | tee -a results_libfuzzer.csv
    done
done
