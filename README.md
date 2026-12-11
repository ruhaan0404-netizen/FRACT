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