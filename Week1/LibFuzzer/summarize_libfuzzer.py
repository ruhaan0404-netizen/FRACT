# summarize_libfuzzer.py - per-bug summary of results_libfuzzer.csv
import csv
import statistics as st
from collections import defaultdict

rows = defaultdict(list)
with open("results_libfuzzer.csv") as f:
    for r in csv.DictReader(f):
        rows[r["bug"]].append(r)

print(f"{'bug':<9}{'found':<8}{'median_sec':<13}{'min_sec':<10}{'max_sec':<10}{'median_execs':<15}{'right bug type'}")
for bug, rs in rows.items():
    found = [r for r in rs if r["found"] == "1"]
    if bug == "control":
        print(f"{bug:<9}{len(found)}/{len(rs):<6}(no crash expected)")
        continue
    right = sum(1 for r in found if r["error_type"] == r["expected"])
    times = [float(r["seconds"]) for r in found]
    # Median over ALL trials: a trial with no crash counts as its full run time/execs,
    # which is a lower bound. ">" marks a median that is only a lower bound.
    pre = "" if len(found) * 2 > len(rs) else ">"
    med_t = st.median(float(r["seconds"]) for r in rs)
    med_e = st.median(int(r["approx_execs"]) for r in rs)
    lo = f"{min(times):.2f}" if times else "n/a"
    hi = f"{max(times):.2f}" if times else "n/a"
    print(f"{bug:<9}{len(found)}/{len(rs):<6}{pre + format(med_t, '.2f'):<13}{lo:<10}{hi:<10}"
          f"{pre + format(med_e, ',.0f'):<15}{right}/{len(found)}")
