import csv, statistics as st
from collections import defaultdict

rows = defaultdict(list)
with open("results_basic.csv") as f:
    for r in csv.DictReader(f):
        rows[int(r["secret_len"])].append(r)

print(f"{'len':<5}{'found':<8}{'median_iters':<20}{'iters/sec':<14}{'mean_iters(found only)'}")
for n in sorted(rows):
    rs = rows[n]
    found = [r for r in rs if r["found"] == "1"]

    # Median over ALL trials. A timed-out trial counts as the iterations it ran
    # before giving up, which is a lower bound on its true cost.
    median = st.median(int(r["iterations"]) for r in rs)

    # If more than half the trials succeeded, the median sits among real results
    # and is exact. Otherwise it is only a lower bound, so mark it with ">".
    exact = len(found) * 2 > len(rs)
    median_str = f"{median:,.0f}" if exact else f">{median:,.0f}"

    total_iters = sum(int(r["iterations"]) for r in rs)
    total_secs = sum(float(r["seconds"]) for r in rs)
    rate = total_iters / total_secs if total_secs > 0 else 0

    mean_found = (f"{st.mean(int(r['iterations']) for r in found):,.0f}"
                  if found else "n/a")

    print(f"{n:<5}{len(found)}/{len(rs):<6}{median_str:<20}{rate:<14,.0f}{mean_found}")