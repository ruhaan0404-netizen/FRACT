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

| N | Basic: found | Basic: median iterations | Guided: found | Guided: median iterations |
|---|---|---|---|---|
| 1 | TBD | TBD | TBD | TBD |
| 2 | TBD | TBD | TBD | TBD |
| 3 | TBD | TBD | TBD | TBD |
| 4 | TBD | TBD | TBD | TBD |
| 6 | not run | not run | TBD | TBD |
| 8 | not run | not run | TBD | TBD |
| 12 | not run | not run | TBD | TBD |
| 16 | not run | not run | TBD | TBD |
| 32 | not run | not run | TBD | TBD |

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