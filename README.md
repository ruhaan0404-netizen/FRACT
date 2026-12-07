# FRACT

## Task 2: Basic mutation-based fuzzer

### Build and run

```bash
g++ -O2 -std=c++17 fuzzer_basic.cpp -o fuzzer_basic
g++ -O2 -std=c++17 target_main.cpp -o target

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
