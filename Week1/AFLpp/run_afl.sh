#!/usr/bin/env bash
# Builds one AFL++ target per bug, runs afl-fuzz several times on each, and records the
# time and number of executions at which the first crash was found.
# Usage: ./run_afl.sh [trials=5] [seconds_per_trial=60]
set -u
TRIALS=${1:-5}
LIMIT=${2:-60}

# Settings that keep afl-fuzz from refusing to start on a laptop, WSL2 or a VM:
export AFL_SKIP_CPUFREQ=1                          # ignore the CPU frequency governor check
export AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES=1     # ignore the core_pattern check
export AFL_NO_UI=1                                 # plain text status instead of the full-screen UI
export AFL_BENCH_UNTIL_CRASH=1                     # stop as soon as the first crash is found

mkdir -p crashes_afl logs_afl work_afl
./make_seeds.sh

declare -A EXPECT=( [stack]=stack-buffer-overflow [uaf]=heap-use-after-free
                    [heap]=heap-buffer-overflow    [control]=none )

echo "bug,trial,found,seconds,execs,error_type,expected,crash_file" > results_afl.csv

for bug in stack uaf heap control; do
    flag=""
    [ "$bug" != control ] && flag="-DBUG_${bug^^}"
    AFL_USE_ASAN=1 afl-clang-fast++ -g -O1 -std=c++17 $flag \
        parser.cpp fuzz_afl.cpp -o afl_$bug || exit 1

    n=$TRIALS
    [ "$bug" = control ] && n=1

    for t in $(seq 1 "$n"); do
        out=work_afl/${bug}_t$t
        log=logs_afl/${bug}_t$t.log
        rm -rf "$out"

        # -m none: ASan reserves huge address space, so AFL's memory limit must be off.
        # -s: fixed random seed, so a trial can be repeated.  -V: stop after this many seconds.
        afl-fuzz -i seeds -o "$out" -m none -s "$t" -V "$LIMIT" -- ./afl_$bug > "$log" 2>&1

        crash=$(ls "$out"/default/crashes/id:* 2>/dev/null | head -n 1)
        if [ -n "$crash" ]; then
            found=1
            # AFL++ puts the time (ms) and execution count in the crash file name.
            ms=$(echo "$crash"    | sed -E 's/.*time:([0-9]+).*/\1/')
            execs=$(echo "$crash" | sed -E 's/.*execs:([0-9]+).*/\1/')
            secs=$(awk -v m="$ms" 'BEGIN { printf "%.2f", m / 1000 }')
            saved=crashes_afl/${bug}_t${t}.bin
            cp "$crash" "$saved"
            type=$(./afl_$bug < "$saved" 2>&1 | grep -m1 -oE "ERROR: AddressSanitizer: [a-z-]+" | awk '{print $3}')
            [ -z "$type" ] && type=other
        else
            found=0; type=none; saved=none
            stats="$out/default/fuzzer_stats"
            execs=$(grep -m1 '^execs_done' "$stats" | awk '{print $3}')
            secs=$(grep -m1 '^run_time'    "$stats" | awk '{print $3}')
            [ -z "$execs" ] && execs=0
            [ -z "$secs" ]  && secs=$LIMIT
        fi
        echo "$bug,$t,$found,$secs,$execs,$type,${EXPECT[$bug]},$saved" | tee -a results_afl.csv
    done
done
