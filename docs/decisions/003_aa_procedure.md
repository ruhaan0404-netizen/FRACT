# Decision 003: A/A Test Validation Procedure

- **Goal:** Verify that `fract-exp run` and `fract_stats` do not introduce systematic bias or inflated false positives before comparing different fuzzers or FRACT variants.
- **Procedure:**
  1. Run $N \ge 20$ identical trials of `aflpp` on `parser_bug1` (`eval/configs/aa_parser_bug1_aflpp.json`), pinned to a single CPU core (`cpus: [0]`), sequential execution, fresh `trial_<id>` directory per trial, unique `-s <seed>`.
  2. Run `fract-exp analyze-aa --csv results/aa_parser_bug1_aflpp/summary.csv --out results/aa_parser_bug1_aflpp/aa_splits.csv --splits 1000 --seed 1 --timeout 30`.
  3. Randomly partition the 20 trials into two balanced groups (10 vs. 10) across 1,000 splits and compute two-sided Mann-Whitney $p$ and $A_{12}$ on each split.
- **Acceptance criterion:** The observed fraction of splits with $p < 0.05$ should be near the nominal $5\%$ false-positive rate (and mean $A_{12} \approx 0.50$). Any large spike (e.g., $>15\%$) triggers investigation of corpus leakage, CPU contention, or rank/tie bugs.
