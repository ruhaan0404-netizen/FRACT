# FRACT

## Task 2: Basic mutation-based fuzzer

### Build and run

```bash
g++ -O2 -std=c++17 fuzzer_basic.cpp -o fuzzer_basic
g++ -O2 -std=c++17 target.cpp -o target

# manual target check
./target 4142 414243     # MATCH
./target 4142 4143       # no match

# usage: ./fuzzer_basic <trials> <timeout_sec> <hex_secret>...
./fuzzer_basic 3 5 41 4142                       # quick check
./fuzzer_basic 10 60 41 4142 414243 41424344 | tee results_basic.csv
python3 summarize.py
```

Always build with `-O2`; without optimization every time in the results grows.

### Output format

CSV with columns `secret_len,trial,found,iterations,seconds`. A trial with
`found=0` hit the timeout.

### Results

10 trials per length, 60 s timeout, about 9.7M iterations/sec.

| Secret length | Found | Median iterations | Mean iterations (found only) |
|---|---|---|---|
| 1 byte | 10/10 | 93 | 136 |
| 2 bytes | 10/10 | 397,892 | 512,389 |
| 3 bytes | 3/10 | > 584,056,832 | 139,132,264 |
| 4 bytes | 0/10 | > 586,153,984 | n/a |

### Interpretation

- Difficulty grows exponentially with secret length. The target returns only
  match or no match, so a candidate matching 3 of 4 bytes looks identical to
  garbage and no partial progress can be built on.
- Growth per byte exceeds the theoretical 256x because a hit also requires
  the right sequence of mutation types and positions, and that overhead grows
  with length.
- Timed-out trials are censored: they mean "at least this many iterations".
  Means over successes only are biased low, so medians over all trials (with
  a `>` marker when fewer than half succeeded) are reported instead.
- The 1-byte iteration rate in the summary is unreliable because those
  trials are too short to time accurately.

### Unsuccessful or incomplete experiments

- 3-byte secret: 7 of 10 trials timed out at 60 s.
- 4-byte secret: all 10 trials timed out at 60 s.
- Original mutation cap of 3 made the 4-byte secret unreachable (fixed).

## Task 3: Coverage-guided fuzzer

### Design

- **Target:** N sequential conditions (`in[i] == secret[i]` for i = 0..N-1),
  instrumented with a coverage map. `cov[0]` marks function entry and
  `cov[i+1]` marks condition i passed. The number of conditions passed is
  the *depth*; depth N means the target is fully solved.
- **Guided mode:** starts with a corpus holding the seed `{0x00}`. Each
  iteration picks a corpus entry uniformly at random, applies 1-3 stacked
  mutations, and runs the target. If the run sets a map slot that no earlier
  run set (tracked in a `seen` map), the input is added to the corpus.
- **Basic mode:** the same program and the same instrumented target, but it
  ignores coverage and always mutates the fixed seed with 1-8 stacked
  mutations (as in Task 2).
- **Measurement** is separate from feedback: both modes record the iteration
  and time at which each depth was first reached, without it influencing
  either fuzzer.
- The secret is deterministic (`0x41 + 13*i`) so runs are repeatable.

### Files

| File | Role |
|---|---|
| `mutators.h` | The four mutations (bit flip, replace, insert, delete), shared |
| `cov_target.h` | Target with N conditions and the coverage instrumentation |
| `fuzzer_cov.cpp` | Both modes (`basic`, `guided`) and the measurement output |
| `run_experiments.sh` | Builds and runs the full experiment |
| `plot.py` | Summary table and graphs |
| `sancov_demo.cpp` | Optional: shows clang inserting real coverage hooks |

### Build and run

```bash
chmod +x run_experiments.sh
./run_experiments.sh        # writes results_cov.csv, plot_scaling.png, plot_depth.png

# or by hand
g++ -O2 -std=c++17 fuzzer_cov.cpp -o fuzzer_cov
# usage: ./fuzzer_cov <basic|guided> <trials> <timeout_sec> <n_conditions>...
./fuzzer_cov guided 10 60 1 2 3 4 6 8 12 16 32 | tee results_cov.csv
./fuzzer_cov basic 10 20 1 2 3 4 | tail -n +2 | tee -a results_cov.csv
python3 plot.py results_cov.csv
```

### Output format

CSV with columns `kind,mode,n_conditions,trial,depth,iterations,seconds`.
`D` rows give the first time a trial reached a depth. `T` rows give the end
of a trial: deepest depth, total iterations, total seconds. A trial whose
deepest depth is below N timed out.

### Results

10 trials per setting. Guided timeout 60 s, basic timeout 20 s.

| N | Basic: found | Basic: median iterations (sec) | Guided: found | Guided: median iterations (sec) |
|---|---|---|---|---|
| 1 | 10/10 | 182 (0.000s) | 10/10 | 162 (0.000s) |
| 2 | 10/10 | 69,616 (0.014s) | 10/10 | 3,514 (0.001s) |
| 3 | 4/10 | > 80,740,352 (> 20.072s) | 10/10 | 15,210 (0.004s) |
| 4 | 0/10 | > 78,118,912 (> 20.147s) | 10/10 | 50,794 (0.008s) |
| 6 | not run | not run | 10/10 | 217,186 (0.033s) |
| 8 | not run | not run | 10/10 | 429,061 (0.085s) |
| 12 | not run | not run | 10/10 | 1,332,065 (0.289s) |
| 16 | not run | not run | 10/10 | 4,110,256 (0.826s) |
| 32 | not run | not run | 10/10 | 31,414,245 (7.277s) |

A `>` before a median means fewer than half the trials finished, so the
value is only a lower bound.

Graphs:

- `plot_scaling.png`: median iterations to solve all N conditions, log y axis.
  Hollow triangles mark lower bounds.
- `plot_depth.png`: median iterations needed to first reach each depth.

### Interpretation

- Coverage feedback turns a multiplicative search into an additive one. A
  corpus entry that already passed k conditions only needs one new byte to
  pass the next, so the fuzzer solves the secret one byte at a time instead
  of guessing all N bytes at once.
- The basic fuzzer keeps the exponential growth seen in Task 2: it stalls
  after the first one or two conditions as N grows.
- Guided cost still grows with N. Because the parent is chosen uniformly
  from a corpus of about N entries and only the deepest entry is useful, the
  estimated cost is roughly proportional to N^3, which is polynomial rather
  than exponential. (Check the slope against `plot_scaling.png`.)
- Feedback helps here because each condition gives a visible signal: passing
  it sets a new map slot.

### Limitations and unsuccessful experiments

- The basic fuzzer was run only for N = 1 to 4. Longer secrets just time
  out, and trials at N = 3 and N = 4 are expected to hit the 20 s timeout.
- The target is the easiest case for coverage feedback. Checks that compare
  everything at once (for example a checksum) give no partial progress, so
  feedback would help far less.
- Uniform parent selection wastes iterations on shallow corpus entries;
  AFL++ uses scheduling to favour promising entries.
- Basic and guided use different mutation stacking limits (8 and 3). They
  were not equalised, so part of the difference could come from that.

## Task 4: AddressSanitizer and memory-safety bugs

### Programs

| File | Bug | Detected by |
|---|---|---|
| `heap_overflow.cpp` | writes `a[10]` of a 10-int `malloc` array | ASan: `heap-buffer-overflow` |
| `stack_overflow.cpp` | writes `buf[16]` of `char buf[16]` | ASan: `stack-buffer-overflow` |
| `global_overflow.cpp` | writes `table[8]` of a global `int table[8]` | ASan: `global-buffer-overflow` |
| `use_after_free.cpp` | reads `p[0]` after `free(p)` | ASan: `heap-use-after-free` |
| `double_free.cpp` | `free(p)` twice | ASan: `attempting double-free` |
| `intra_object.cpp` | overflows `name[8]` into the next struct member `is_admin` | not ASan; UBSan `-fsanitize=bounds` |
| `ubsan_demo.cpp` | signed overflow, bad shift, null dereference (argument `0`, `1`, `2`) | UBSan |

The index is read from `argv` (defaulting to the buggy value) so the compiler
cannot spot the bug at compile time or optimise it away.

### Build and run

```bash
chmod +x run_all.sh
./run_all.sh

# by hand, for one program
g++     -g -O0 heap_overflow.cpp -o heap_overflow_plain
clang++ -g -O0 -fsanitize=address -fno-omit-frame-pointer heap_overflow.cpp -o heap_overflow_asan
clang++ -g -O0 -fsanitize=undefined ubsan_demo.cpp -o ubsan_demo
clang++ -g -O0 -fsanitize=bounds intra_object.cpp -o intra_ubsan
```

Each program is built twice, plain and with ASan, so the two can be compared.

### Results

| Bug | Plain build | ASan build |
|---|---|---|
| Heap overflow | glibc `malloc.c` assertion abort (exit 134) | `heap-buffer-overflow`, 0 bytes after a 40-byte region, `heap_overflow.cpp:10` |
| Stack overflow | printed normally, exit 0 | `stack-buffer-overflow`, offset 48 in frame, `stack_overflow.cpp:9` |
| Global overflow | printed normally, exit 0 | `global-buffer-overflow`, 0 bytes after global `table` of size 32, `global_overflow.cpp:10` |
| Use-after-free | printed garbage value, exit 0 | `heap-use-after-free`, READ of size 4 at `use_after_free.cpp:9` |
| Double-free | glibc `double free detected in tcache 2` (exit 134) | `attempting double-free` of a 32-byte region |
| Intra-object overflow | `is_admin = 1094795585`, exit 0 | no error, `is_admin = 1094795585`, exit 0 |

`1094795585` is `0x41414141`: the four `'A'` bytes written past `name` replaced
`is_admin`, which should have stayed 0.

The use-after-free report gives three locations: allocated at
`use_after_free.cpp:6`, freed at line 8, used at line 9. The double-free
report gives the "freed by" and "previously allocated by" locations.

**UBSan results:**

| Case | Report |
|---|---|
| `ubsan_demo 0` | signed integer overflow: `2147483647 + 2` cannot be represented in `int` |
| `ubsan_demo 1` | shift exponent 32 is too large for 32-bit type `int` |
| `ubsan_demo 2` | load of null pointer of type `int` (followed by a SEGV) |
| `intra_object` with `-fsanitize=bounds` | index 8 out of bounds for type `char[8]` at `intra_object.cpp:15` |

### Interpretation

- ASan turns silent memory errors into immediate, located crashes. Three of
  the five plain builds (stack overflow, global overflow, use-after-free)
  exited normally, so a fuzzer that only watched for crashes would never
  report them.
- The plain heap overflow did crash, but inside glibc's allocator rather than
  at the faulty line. The overflow damaged allocator bookkeeping, and the
  failure surfaced later. ASan stops at the faulty write itself.
- glibc detected the simple double-free by itself, but ASan's report adds the
  allocation and free locations.
- ASan places redzones between separate objects. A struct is one object, so an
  overflow from one member into the next stays inside valid memory and is not
  detected.
- UBSan checks language rules rather than memory addresses. Its bounds check
  caught the intra-object overflow because the write was a visible array
  index (`a.name[i]`) against a known array size.
- UBSan prints the error and keeps running by default. To make it abort, as a
  fuzzer needs, compile with `-fno-sanitize-recover=undefined`.

### Limitations and unsuccessful experiments

- ASan did not detect the intra-object overflow (expected from its design).
- UBSan's bounds check only sees array indexing with a known size. An
  overflow done through `strcpy` or `memcpy` into the same member would not
  be caught by it (not tested here).
- An overflow large enough to skip past a redzone into another valid object
  can also evade ASan (not tested here).
- All programs were built at `-O0` only; optimisation levels were not compared.

## Task 5: libFuzzer

### Target and harness

- `Week1/LibFuzzer/parser.cpp` implements a packet-stream parser (`0xA5 <type> <len> <payload...>`) with three independent bugs enabled via `-DBUG_STACK` (`handle_name` copies `len` up to 255 bytes into `char name[16]`), `-DBUG_UAF` (`handle_session` frees `st.sess` on `'C'` without clearing the pointer, then `'W'` writes `st.sess->id`), and `-DBUG_HEAP` (`handle_record` allocates `cap = p[0]` bytes and copies `len - 1` bytes without clamping), plus a bug-free `control` build.
- Built with `clang++ -g -O1 -std=c++17 -fsanitize=fuzzer,address -fno-omit-frame-pointer` and seeded with three valid non-crashing packets (`name.bin`, `session.bin`, `record.bin`).

### Results

5 trials per bug (60 s limit), plus 1 bug-free control trial (`Week1/LibFuzzer/results_libfuzzer.csv`):

| Bug | Found | Median sec (min–max) | Median approx. execs | Right ASan bug type |
|---|---|---|---|---|
| `stack` (`stack-buffer-overflow`) | 5/5 | 0.06 (0.05–0.07) | 13,998 | 5/5 |
| `uaf` (`heap-use-after-free`) | 5/5 | 0.09 (0.04–0.19) | 27,794 | 5/5 |
| `heap` (`heap-buffer-overflow`) | 5/5 | 0.03 (0.03–0.04) | 1,212 | 5/5 |
| `control` | 0/1 | 61.27 s | 20,758,665 (~340,305 exec/s) | n/a |

Minimized crash inputs (`Week1/LibFuzzer/minimized/`):
- `stack.bin` (19 bytes): `a5 01 10` + 16 payload bytes (writes 16 bytes + NUL into `name[16]`).
- `uaf.bin` (13 bytes): `a5 02 01 4f a5 02 02 43 57 a5 02 01 57` (`'O'` -> `'C'` -> `'W'`).
- `heap.bin` (6 bytes): `a5 03 03 01 63 64` (`cap = 1`, copies 2 bytes).

## Task 6: AFL++

### Setup and results

Same `parser.cpp` and seeds, wrapped in persistent mode (`__AFL_INIT()` + `__AFL_LOOP(10000)` in `Week1/AFLpp/fuzz_afl.cpp`) and compiled with `AFL_USE_ASAN=1 afl-clang-fast++ -g -O1 -std=c++17` (`Week1/AFLpp/run_afl.sh`, 5 trials x 60 s per bug + 1 control).

Recorded in `Week1/AFLpp/results_afl.csv` (which checks `default/crashes/`):

| Bug | Crashes recorded | Median sec | Median execs | Hangs saved (`default/hangs/`) |
|---|---|---|---|---|
| `stack` | 0/5 | > 60 | > 782,737 | 12–14 per trial |
| `uaf` | 0/5 | > 60 | > 1,070,356 | 11–13 per trial |
| `heap` | 0/5 | > 60 | > 971,863 | 12–13 per trial |
| `control` | 0/1 | 60 | 3,272,373 (~54,539 exec/s) | 0 |

### Why AFL++ recorded 0 crashes (and what actually happened)

`run_afl.sh` enabled `AFL_USE_ASAN=1` at compile time without setting `ASAN_OPTIONS=abort_on_error=1:symbolize=0:detect_leaks=0` at runtime. When ASan detected a bug, it invoked `llvm-symbolizer` (~160 ms, exceeding AFL++'s 20 ms `exec_timeout`) and exited with code `1` instead of raising `SIGABRT`. AFL++ therefore classified every ASan hit as a **hang** rather than a crash.

Replaying `hangs/id:000000,...` from every trial directly against `./afl_stack`, `./afl_uaf`, and `./afl_heap` confirms all 15/15 trials triggered the exact expected ASan bug (`stack-buffer-overflow`, `heap-use-after-free`, `heap-buffer-overflow`):

| Bug | Trials hitting bug (via `hangs/`) | Median time to first hit | Median execs to first hit |
|---|---|---|---|
| `stack` | 5/5 | 1.063 s (1.039–1.268 s) | 1,790 (757–13,363) |
| `uaf` | 5/5 | 1.050 s (1.036–1.852 s) | 1,120 (371–46,046) |
| `heap` | 5/5 | 1.121 s (1.036–1.287 s) | 5,401 (371–14,302) |

## Task 7: Analysis and comparison of fuzzing approaches

### 1. Basic mutation-based vs. coverage-guided fuzzer (Tasks 2 and 3)

- **Complexity shift (exponential vs. polynomial):** Without feedback, each added condition multiplies the search space by ~256x (plus mutation-selection overhead). In Task 2, 100% success at 1 byte (median 93 iters) and 2 bytes (397,892 iters) collapsed to 3/10 at 3 bytes (>584M iters at 60 s) and 0/10 at 4 bytes (>586M iters). In Task 3 (20 s basic timeout), `basic` fell from 10/10 at $N=2$ (69,616 iters) to 4/10 at $N=3$ (>80.7M iters) and 0/10 at $N=4$ (never reaching depth 4; median deepest depth 3).
- **Additive progress with coverage guidance:** Saving inputs that hit a new `cov[i+1]` slot converts guessing $N$ bytes simultaneously into $N$ single-byte problems. `guided` solved 10/10 trials at every length up to $N=32$ (31,414,245 iters, 7.277 s).
- **Observed $O(N^3)$ scaling of the simple guided fuzzer:** Across $N=4..32$, `median_iters / N^3` stays nearly constant at ~770–1,005 (`N=4`: 794, `N=8`: 838, `N=16`: 1,004, `N=32`: 959), matching the straight line of slope ~3 on `plot_scaling.png`. That cubic cost comes from (a) $N$ sequential stages, (b) uniform parent selection picking the single frontier entry out of $k+1$ corpus items with probability $\sim 1/k$, and (c) random byte mutations hitting index $k$ with probability $\sim 1/k$.

### 2. libFuzzer vs. AFL++ (Tasks 5 and 6)

- **Recorded outcome vs. actual bug discovery:** In the unadjusted scripts, libFuzzer reported `5/5` crashes per bug in `0.03–0.09 s`, while AFL++ reported `0/5` crashes (`>60 s`) because missing `ASAN_OPTIONS=abort_on_error=1:symbolize=0:detect_leaks=0` caused ASan errors to be saved under `default/hangs/` rather than `default/crashes/`.
- **Wall-clock speed vs. execution count:**
  - On wall-clock time, **libFuzzer was ~12–37x faster** (`0.03–0.09 s` median vs. `1.05–1.12 s` to first ASan hang in AFL++).
  - On raw executions to first hit, **AFL++ used fewer executions** for `stack` (1,790 vs. 13,998) and `uaf` (1,120 vs. 27,794), while libFuzzer used fewer for `heap` (1,212 vs. 5,401).
  - On the bug-free `control` binary over 60 s, **libFuzzer achieved ~6.2x higher throughput** (`~340,305 exec/s`, 20.76M runs) than AFL++ persistent mode (`~54,539 exec/s`, 3.27M runs).

### 3. Why those speed differences occurred

- **In-process vs. pipe-synchronized persistent loop:** libFuzzer links `LLVMFuzzerTestOneInput` directly into the fuzzer process and calls it in-memory with inline 8-bit counters (~3 µs/exec). AFL++ persistent mode (`__AFL_LOOP(10000)`) still synchronizes with the `afl-fuzz` parent over pipes on every iteration (~18 µs/exec on `control`), plus pays ~1 s of fork-server startup and dry-run calibration before fuzzing begins.
- **Different mutation and scheduling strategies:** AFL++ begins with deterministic bitflips/byte-ops and havoc/splice on the 3 seeds; mutating `session.bin` (`O` -> `W` -> `C`) or `name.bin` (`len=5`) quickly hits `uaf` and `stack` in ~1–2k execs. libFuzzer starts immediately with random havoc mutations, Entropic corpus scheduling, and `CMP`/`PersAutoDict` value profiling, finding `heap` (`len-1 > cap`) in ~1.2k execs and making up for higher exec counts on `stack`/`uaf` with 6x higher execution speed.
- **Role of ASan (Task 4 -> Tasks 5–6):** Without ASan, `stack_overflow`, `global_overflow`, and `use_after_free` in Task 4 exited with status 0. Both libFuzzer and AFL++ relied on ASan to turn silent memory corruption in `parser.cpp` into immediate failures.

### 4. Where coverage feedback was particularly useful

- **Chained / multi-stage conditions (Task 3):** Any branch structure where reaching step $k+1$ requires satisfying step $k$ first (`in[0..N-1] == secret[0..N-1]`). Without feedback, progress at $k=3$ is thrown away; with feedback, it is preserved in the corpus.
- **Stateful parsers and multi-packet sequences (Tasks 5–6):** In `parser.cpp`, triggering `uaf` requires parsing a valid `MAGIC` (`0xA5`), dispatching `T_SESSION` (`0x02`), and ordering `'O'` -> `'C'` -> `'W'`. Coverage edges on each handler (`handle_name`, `handle_session` cases `'O'`/`'C'`/`'W'`, `handle_record`) and packet-loop branches let both libFuzzer and AFL++ retain partially valid packets and combine them (e.g., `CrossOver` in libFuzzer, `splice` in AFL++).
- **Where feedback helps less:** Monolithic checks (hashes, checksums, or multi-byte `memcmp` without comparison instrumentation) give no intermediate edge signal, and intra-object struct overflows (`intra_object.cpp` in Task 4) remain invisible to ASan even if coverage reaches the buggy line.

### 5. Limitations, unsuccessful experiments, and timeouts

- **Basic fuzzer timeouts (Tasks 2 and 3):** At 3 bytes, 7/10 trials timed out in Task 2 (60 s) and 6/10 in Task 3 (20 s); at 4 bytes, 10/10 timed out in both tasks. In Task 3, `basic` was not run for $N \ge 6$ because $N=4$ already timed out 100% of the time.
- **Experimental confounders in Task 3:** `basic` and `guided` used different mutation-stacking caps (`BASIC_MAX_STACK = 8` vs. `GUIDED_MAX_STACK = 3`), and `guided` used uniform parent selection rather than energy-based scheduling (which explains the $O(N^3)$ scaling).
- **AFL++ `ASAN_OPTIONS` misconfiguration (Task 6):** Omitting `ASAN_OPTIONS=abort_on_error=1:symbolize=0:detect_leaks=0` caused all 15 buggy AFL++ trials to report `0/5` crashes and run to the 60 s timeout, hiding the bugs in `default/hangs/` and degrading throughput from ~54.5k exec/s (`control`) to 7.7k–38.5k exec/s due to repeated 160 ms symbolizer timeouts and child respawns.
- **AFL++ calibration instability:** AFL++ reported `stability: 92.59%` (`93.55%` on `uaf`) and `1` variable corpus entry during calibration, likely from lazy runtime/ASan initialization on the first persistent-loop iteration or persistent state (`g_sink`).
- **Sanitizer blind spots (Task 4):** ASan did not detect intra-struct overflow (`name[8]` into `is_admin`); UBSan `-fsanitize=bounds` caught it only because the access used fixed-size array indexing rather than `memcpy`/`strcpy`. All Task 4 builds were tested at `-O0` only.

---

# Week 2: Evaluation Harness

## Part A: Concept Understanding

- **AFL++ paper notes:** [docs/week2/aflpp_notes.md](docs/week2/aflpp_notes.md) (6-component map, single-variable `-p fast` vs `-p explore` experiment design, Week 1 tie-in).
- **Evaluation mistakes checklist:** [docs/week2/eval_mistakes.md](docs/week2/eval_mistakes.md) (12 mistakes from Klees et al., 3 enforced runner rules, A/A contention prediction).
- **Edge vs. block coverage demo:** [docs/week2/edge_vs_block.md](docs/week2/edge_vs_block.md) + [docs/week2/edge_vs_block/run.sh](docs/week2/edge_vs_block/run.sh).
  - `inline-8bit-counters`: both `0x02` (`B->C`) and `0x03` (`C->B`) hit the exact same 7 counter slots (`0 1 2 4 5 6 7`, `Identical block set? YES`).
  - `trace-pc-guard`: distinct edge pairs (`(3->6), (8->7)` vs `(3->7), (8->6)`, `Identical edge-pair set? NO`).

## Part B: Targets, Stats Library, Runner, and Validation

### Build and test

```bash
# Build all toy targets + Week 1 parser (libFuzzer and AFL++ modes)
./scripts/build_targets.sh

# Optional: build selected fuzzer-test-suite targets (sqlite, re2, json)
./scripts/build_fts.sh

# Build fract_stats, fract-exp, and run unit tests
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure    # 7/7 tests passed
```

Design decisions are documented in [docs/decisions/](docs/decisions/) (`001_config_format.md` through `004_target_choices.md`), and target ground truth in `targets/toy/*/GROUND_TRUTH.md`, `targets/week1_parser/GROUND_TRUTH.md`, [targets/fuzzer_test_suite_notes.md](targets/fuzzer_test_suite_notes.md), and [targets/targets.json](targets/targets.json).

### A/A Test (`aa_parser_bug1_aflpp`)

20 identical sequential `aflpp` trials on `parser_bug1` (`cpus: [0]`, 30 s limit, fresh `trial_<id>` dir per trial), split 1,000 times into 10 vs. 10 groups via `fract-exp analyze-aa`:

- Crashes found: `20/20`
- Example split #1: Group A median `0.1335s` (`IQR=0.0300s`), Group B median `0.1155s` (`IQR=0.0428s`), `p = 0.7048`, `A12 = 0.55`
- **False-positive rate (`p < 0.05`):** **`51 / 1000` (`5.10%`)**, mean **`A12 = 0.4987`**

### Baseline Comparison (`AFL++` vs. `libFuzzer`)

5 trials per fuzzer per target (`cpus: [0]` for toy/FTS, `[0..3]` for `parser_bug1`; 30 s timeout for toy/`parser_bug1`, 20 s timeout for FTS; timeouts treated as right-censored at the timeout for Mann-Whitney U and `A12`):

| Target | Fuzzer | Trials | Median time to crash (s) | IQR (s) | Crashes / trials | Median edges | A12 (AFL++ vs libFuzzer) | Mann-Whitney p |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| `parser_bug1` | AFL++ | 5 | 0.127 | 0.042 | 5/5 | 26 | 1.0000 | 0.0090 |
| `parser_bug1` | libFuzzer | 5 | 0.037 | 0.008 | 5/5 | 23 | — | — |
| `magic_value` | AFL++ | 5 | >= 30.000 | 0.000 | 0/5 | 8 | 1.0000 | 0.0053 |
| `magic_value` | libFuzzer | 5 | 0.023 | 0.003 | 5/5 | 6 | — | — |
| `checksum` | AFL++ | 5 | 4.745 | 4.124 | 5/5 | 13 | 1.0000 | 0.0090 |
| `checksum` | libFuzzer | 5 | 0.407 | 0.374 | 5/5 | 8 | — | — |
| `nested` | AFL++ | 5 | 8.308 | 7.035 | 5/5 | 16 | 1.0000 | 0.0090 |
| `nested` | libFuzzer | 5 | 1.352 | 0.403 | 5/5 | 11 | — | — |
| `callchain` | AFL++ | 5 | 7.319 | 4.854 | 5/5 | 28 | 1.0000 | 0.0090 |
| `callchain` | libFuzzer | 5 | 0.189 | 0.180 | 5/5 | 21 | — | — |
| `json-2017-02-12` | AFL++ | 5 | 0.745 | 3.197 | 5/5 | 327 | 0.0800 | 0.0236 |
| `json-2017-02-12` | libFuzzer | 5 | >= 20.000 | 0.000 | 1/5 | 585 | — | — |
| `re2-2014-12-09` | AFL++ | 5 | >= 20.000 | 0.000 | 0/5 | 1,973 | 0.5000 | 1.0000 |
| `re2-2014-12-09` | libFuzzer | 5 | >= 20.000 | 0.000 | 0/5 | 1,970 | — | — |
| `sqlite-2016-11-14` | AFL++ | 5 | >= 20.000 | 0.000 | 0/5 | 2,201 | 0.5000 | 1.0000 |
| `sqlite-2016-11-14` | libFuzzer | 5 | >= 20.000 | 0.000 | 0/5 | 2,134 | — | — |

*(Note: for time-to-crash, smaller is faster, so `A12 = 1.0000` means libFuzzer beat AFL++ on all 5×5 pairs; `A12 = 0.0800` on `json-2017-02-12` means AFL++ beat libFuzzer. Raw `edges` are not directly comparable across fuzzers because AFL++ and libFuzzer count different instrumentation hooks.)*

Plots can be rendered once `gnuplot` is installed (`sudo apt install gnuplot`):
```bash
gnuplot -e "input='results/aa_parser_bug1_aflpp/aa_splits.csv'; output='results/aa_pvalues.png'" plots/plot_aa.gp
gnuplot -e "input='results/baseline_summary.dat'; output='results/baseline_ttc.png'" plots/plot_baseline.gp
```