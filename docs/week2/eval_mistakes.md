# Concept Understanding 2: Evaluation Mistakes Checklist

Reference: George Klees, Andrew Ruef, Benji Cooper, Shiyi Wei, Michael Hicks. *Evaluating Fuzz Testing*. CCS 2018.

## 1. Evaluation Mistakes Checklist

| Mistake | Could our Week 2 harness make it? | How we prevent it | Where in our code/process |
|---|---|---|---|
| **1. Too few trials** (e.g., 1–3 runs) | Yes, if a config sets `trials: 1` or `3`. | Require `trials >= 5` for quick smoke baselines and `trials >= 20` for statistical comparisons / A/A tests; record trial count in CSV & metadata. | `eval/runner/` config validation & `eval/configs/` |
| **2. No statistical test / no effect size** | Yes, if we only eyeball medians. | Always compute Mann-Whitney U two-sided `p_value` and Vargha-Delaney `A12` (plus median & IQR) via `fract_stats`. | `eval/stats/stats.cpp`, `fract-exp analyze-aa` |
| **3. Unfair seeds** (different or crash-inducing seeds per fuzzer) | Yes, if one adapter gets better seeds or empty vs. valid seeds. | Pass the exact same `seeds` directory to every fuzzer on a target; refuse to start if `seeds` is empty or missing. | `eval/runner/runner.cpp` pre-flight check |
| **4. Different timeouts or hardware conditions** | Yes, if one fuzzer uses `-V 60` and another runs unrestricted or on a busy laptop. | Enforce the same `timeout_seconds` both in adapter args and via parent `waitpid` + process-group kill; log hostname, CPU id, and config in `metadata.json`. | `eval/runner/runner.cpp` |
| **5. CPU contention / noisy machine** | Yes, if multiple trials share a core or background builds run concurrently. | Pin each trial to a specific core via `sched_setaffinity`; runner rejects duplicate/invalid CPU assignments when running concurrently and pins 1 core per trial. | `eval/runner/runner.cpp` (`sched_setaffinity`) |
| **6. Using the wrong metric (e.g., raw crash count / deduplication bug)** | Yes, if unique-crash count on disk is used as bug count, or raw `cov:` vs. `edges_found` are compared across fuzzers. | Use **time-to-first-known-bug** (verified against `GROUND_TRUTH.md` ASan error type) as the primary cross-fuzzer metric; never equate AFL++ bitmap edges with libFuzzer `cov`. | `targets/toy/*/GROUND_TRUTH.md`, `eval/runner/adapters/` |
| **7. No ground truth** | Yes, if we test on targets without knowing what bugs exist or how to confirm the right bug fired. | Require `GROUND_TRUTH.md` for every toy target and `Week1` parser, documenting exact file/line, bug type, and trigger condition. | `targets/toy/*/GROUND_TRUTH.md`, `targets/targets.json` |
| **8. Ignoring censored (timeout) runs** | Yes, if timeouts are stored as `-1` and averaged or dropped from median/Mann-Whitney. | Record timeouts explicitly with `status=timeout` and `time_to_first_crash_s=-1` in `summary.csv`; in stats comparisons, map censored runs to `timeout_seconds` (never drop them) and mark medians with `>` when >50% timed out. | `eval/runner/runner.cpp`, `eval/stats/`, analysis output |
| **9. Comparing different target builds / configurations** | Yes, if one fuzzer runs `-O0` without ASan and another runs `-O1` with ASan (or ASan without `abort_on_error=1`, as in Week 1). | Build all modes of a target from the same `target.cpp` with `-g -O1` + ASan via `scripts/build_targets.sh`, and standardize `ASAN_OPTIONS=abort_on_error=1:symbolize=0:detect_leaks=0` in the AFL++ adapter. | `scripts/build_targets.sh`, `eval/runner/adapters/aflpp_adapter.cpp` |
| **10. Claiming improvement from one target** | Yes, if we generalize from `magic_value` alone. | Evaluate across 4 distinct toy archetypes (`magic_value`, `checksum`, `nested`, `callchain`), Week 1 parser (3 bug classes), and `fuzzer-test-suite` real targets. | `targets/targets.json`, baseline table |
| **11. Reusing corpus / output directories across trials** | Yes, if trial `t+1` inherits `work/` or `out/` from trial `t`. | Runner creates (or cleans) a unique per-trial directory `<output_dir>/trial_<id>` before launching and refuses to reuse an existing non-empty trial dir unless clean. | `eval/runner/runner.cpp` |
| **12. Confusing ASan exit-1/symbolization timeouts with hangs** | Yes — this exact bug broke Week 1's `results_afl.csv`. | AFL++ adapter exports `ASAN_OPTIONS=abort_on_error=1:symbolize=0:detect_leaks=0`, `AFL_BENCH_UNTIL_CRASH=1`, `AFL_SKIP_CPUFREQ=1`, `AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES=1`. | `eval/runner/adapters/aflpp_adapter.cpp` |

## 2. Three Automatic Runner Rules (Enforced in `fract-exp`)

1. **Non-empty seed directory rule:** `fract-exp run` refuses to start if `seeds` does not exist, is not a directory, or contains zero regular files.
2. **Valid CPU & isolation rule:** `fract-exp run` refuses to start if `cpus` is empty, any CPU ID is `< 0` or `>= sysconf(_SC_NPROCESSORS_ONLN)`, or if `output_dir/trial_<id>` already exists as a non-empty directory (preventing accidental corpus reuse across trials).
3. **Strict parameter & timeout bounds rule:** `fract-exp run` refuses to start if `target` is missing/non-executable, `timeout_seconds <= 0`, `trials <= 0`, or `fuzzer` is unrecognized; and enforces a hard parent `waitpid` deadline (`timeout_seconds + grace`) that kills the entire child process group (`kill(-pid, SIGKILL)`) on overrun.

## 3. Prediction Before B4 (A/A Test)

**Question:** *If your harness accidentally runs two trials on the same CPU core at the same time, will the A/A test look healthy or broken? Why?*

**Prediction:**
- If **both** groups A and B are pinned to the same shared core *simultaneously* throughout the run (symmetric contention), the variance of both groups increases and absolute throughput drops (~2× slower), while the random-split A/A false-positive rate may still hover near ~5% — **unless** contention is asymmetric (e.g. group A trials run concurrently with each other or with a background build while group B runs alone, or first-wave vs. second-wave load differs).
- In an asymmetric or time-varying contention scenario on a shared core, one set of trials gets systematically fewer CPU cycles and slower `time_to_first_crash_s`, pushing the Mann-Whitney false-positive rate well above 5% (potentially 20–80%) and making the A/A test look **broken**.
- Therefore, pinning 1 trial per distinct CPU core and running trials sequentially (or on disjoint cores with no competing CPU-heavy jobs) is essential for a trustworthy A/A baseline.
