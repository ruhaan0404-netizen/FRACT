# Concept Understanding 1: AFL++ Paper Notes

Reference: Andrea Fioraldi, Dominik Maier, Heiko Eißfeldt, Marc Heuse. *AFL++: Combining Incremental Steps of Fuzzing Research*. WOOT 2020.

## 1. Major AFL++ Components

| Component | Problem it solves | What would go wrong without it? | How you could observe its effect |
|---|---|---|---|
| **Power schedules / seed energy** (e.g., `FAST`, `COE`, `QUAD`, `EXPLORE`) | Uniformly fuzzing every corpus entry wastes CPU on high-frequency, shallow paths while starving rare paths. | Energy spreads thinly across redundant paths; deep or rare branches take orders of magnitude longer to reach (as seen in our Task 3 `O(N^3)` uniform-selection fuzzer). | Compare time-to-coverage or time-to-crash between `explore`/uniform vs. `fast` (`-p fast` vs. `-p explore`) on a multi-branch target with fixed seeds and timeout. |
| **Mutation stages** (deterministic bitflips/arithmetics/interest values, `havoc`, `splice`) | Small local edits alone cannot jump over multi-byte formats or combine independent valid structures; pure random edits miss obvious 1–4 byte boundaries. | Single-bit mutations fail to discover magic constants or length mismatches quickly; without splicing, multi-packet bugs (like `O -> C -> W` in Week 1 `uaf`) require rediscovering every packet independently. | Run AFL++ with `-d` (skip deterministic) vs. default, or compare MOpt/havoc-only vs. deterministic+havoc on structured formats. |
| **Coverage feedback** (edge coverage + 8-bit hit-count bucketing) | Block coverage misses control-flow transitions (`A->B->C` vs. `A->C->B`) and loop iteration counts (`1` vs. `8` vs. `256` iterations). | Fuzzer discards inputs that exercise a new edge ordering or loop count needed to overflow a fixed buffer or trigger a state-order bug. | Measure edge/bug discovery on a branch-order target (Concept 3) or a loop-bound overflow comparing block-only vs. edge+bucketed-count feedback. |
| **Comparison-guided mutation** (`CmpLog` / Redqueen input-to-state, `LAF-Intel`) | Multi-byte magic constants (e.g. 32-bit/64-bit `==`) have $2^{-32}$ random hit probability and provide zero intermediate edge signal. | Fuzzing stalls at `if (hdr == 0xdeadbeef)` until timeout, even with edge coverage enabled. | Compare standard AFL++ vs. `AFL_LLVM_CMPLOG=1` (`-c <cmplog_bin>`) on `magic_value` (32-bit/64-bit comparison) over 20 trials. |
| **Fork server & persistent mode** (`__AFL_INIT`, `__AFL_LOOP`) | `execve()` per input spends most CPU time in dynamic linking, ELF loading, and kernel process teardown instead of executing target code. | Throughput collapses from tens of thousands of exec/s to ~100–500 exec/s, starving deep exploration within any realistic budget. | Measure `execs_per_sec` in `fuzzer_stats` on a fast parser with plain `execve` vs. fork server vs. `__AFL_LOOP(10000)` persistent mode. |
| **Corpus minimization & culling** (`afl-cmin`, `favored` queue subset) | Many corpus inputs discover overlapping edges, bloating the queue and slowing queue cycles. | Fuzzer spends cycles mutating slow, large inputs that cover no unique edges, delaying visits to compact frontier inputs. | Compare `corpus_count`, `corpus_favored`, and queue cycle time with and without periodic culling / `afl-cmin` on a large seed set. |

## 2. Single-Variable Experiment Design: Power Schedule (`fast` vs. `explore`)

- **Claim tested:** Exponential power scheduling (`FAST`) prioritizes rare paths over high-frequency paths and discovers deep/rare bugs faster than `EXPLORE` without sacrificing final edge coverage.
- **Target(s):** `targets/toy/nested` (6+ sequential conditions where early shallow paths are hit frequently and deeper paths are hit rarely) and `targets/toy/callchain`.
- **Two configurations (only `-p` changes):**
  - Config A: `afl-fuzz -p explore -i seeds -o <out> -m none -s <seed> -V 300 -- <target>`
  - Config B: `afl-fuzz -p fast -i seeds -o <out> -m none -s <seed> -V 300 -- <target>`
- **Fixed parameters:** Identical binary (`afl-clang-fast++ -g -O1` + `AFL_USE_ASAN=1` with `ASAN_OPTIONS=abort_on_error=1:symbolize=0:detect_leaks=0`), identical non-crashing seed corpus, 300 s timeout, 20 trials per configuration (`-s 1..20`), pinned 1 trial per CPU core via `sched_setaffinity`.
- **Metrics:**
  - Primary: `time_to_first_crash_s` (with timeouts treated as censored at 300 s).
  - Secondary: `edges_found` over time from `default/plot_data`.
  - Statistical test: Two-sided Mann-Whitney U (`p < 0.05`) + Vargha-Delaney `A12` effect size.
- **Result criteria:**
  - **Supports claim:** `fast` achieves lower median `time_to_first_crash_s` (or higher crash rate within 300 s) with `p < 0.05` and `A12 >= 0.64` (medium/large effect) on `nested`/`callchain`.
  - **Does not support claim:** `p >= 0.05` or `A12` near `0.50`, or `explore` beats `fast` reliably.

## 3. Connection to Week 1

In Week 1, several AFL++ and libFuzzer components were directly visible in the logs and results:
- **Persistent mode & fork server** (`Week1/AFLpp/fuzz_afl.cpp`): `__AFL_INIT()` + `__AFL_LOOP(10000)` raised AFL++ `control` throughput to `54,539 exec/s` (still ~6.2× slower than libFuzzer's in-process `340,305 exec/s` due to per-iteration pipe sync).
- **Power schedules & corpus culling**: AFL++ printed `Using exponential power schedule (FAST)` and marked a small `favored` subset (`10/61` items in `stack_t1`), while libFuzzer logged `Entropic power schedule (0xFF, 100)` and `REDUCE` steps shrinking corpus entries.
- **Auto-dictionary / value feedback**: libFuzzer logs showed `CMP` and `PersAutoDict` (`DE: "\000\000"`, `"\255\000..."`) extracting comparison tokens, whereas our `AFL++` build had `auto_dict_entries: 0` (no CmpLog binary).
- **Sanitizer integration pitfall**: Omitting `ASAN_OPTIONS=abort_on_error=1:symbolize=0` caused AFL++ to classify all 15 buggy runs as hangs (~160 ms > 20 ms timeout) instead of crashes.
