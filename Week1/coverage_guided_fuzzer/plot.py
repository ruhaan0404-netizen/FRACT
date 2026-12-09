# plot.py - summary table and graphs for Task 3.
import csv
import statistics as st
import sys
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")  # draw straight to files; works on WSL without a display
import matplotlib.pyplot as plt
from matplotlib.ticker import NullLocator

path = sys.argv[1] if len(sys.argv) > 1 else "results_cov.csv"
COLORS = {"basic": "tab:red", "guided": "tab:blue"}

# ---- Load ----
trials = defaultdict(list)  # (mode, n) -> [{depth, iters, secs}, ...]   one per finished trial
hits = defaultdict(dict)    # (mode, n, trial) -> {depth: iterations when first reached}
with open(path) as f:
    for r in csv.DictReader(f):
        mode, n, trial = r["mode"], int(r["n_conditions"]), int(r["trial"])
        depth, iters, secs = int(r["depth"]), int(r["iterations"]), float(r["seconds"])
        if r["kind"] == "T":
            trials[(mode, n)].append({"depth": depth, "iters": iters, "secs": secs})
        else:
            hits[(mode, n, trial)][depth] = iters


def summary(mode, n):
    """Median over ALL trials. A timed-out trial counts as the iterations it ran,
    which is a lower bound. The median is exact only if more than half succeeded."""
    ts = trials[(mode, n)]
    found = sum(1 for t in ts if t["depth"] == n)
    exact = found * 2 > len(ts)
    return found, len(ts), st.median(t["iters"] for t in ts), st.median(t["secs"] for t in ts), exact


# ---- Table ----
print(f"{'mode':<8}{'N':<5}{'found':<8}{'median_iters':<18}{'median_sec'}")
for (mode, n) in sorted(trials):
    found, total, mi, ms, exact = summary(mode, n)
    pre = "" if exact else ">"
    print(f"{mode:<8}{n:<5}{str(found) + '/' + str(total):<8}"
          f"{pre + format(mi, ',.0f'):<18}{pre}{ms:.3f}")

# ---- Figure 1: median iterations to solve all N conditions ----
fig, ax = plt.subplots(figsize=(7, 4.5))
all_ns = sorted({n for (_, n) in trials})
for mode in ("basic", "guided"):
    ns = sorted(n for (m, n) in trials if m == mode)
    if not ns:
        continue
    ys, censored = [], []
    for n in ns:
        found, total, mi, ms, exact = summary(mode, n)
        ys.append(mi)
        censored.append(not exact)
    ax.plot(ns, ys, "-", color=COLORS[mode], label=mode)
    for x, y, c in zip(ns, ys, censored):
        ax.plot([x], [y], marker="^" if c else "o", markersize=8, color=COLORS[mode],
                markerfacecolor="none" if c else COLORS[mode])
ax.plot([], [], "^", color="gray", markerfacecolor="none", label="lower bound (timeouts)")
ax.set_xscale("log", base=2)
ax.set_yscale("log")
ax.set_xticks(all_ns)
ax.set_xticklabels([str(n) for n in all_ns])
ax.xaxis.set_minor_locator(NullLocator())
ax.set_xlabel("number of sequential conditions (N)")
ax.set_ylabel("median iterations to solve all conditions")
ax.set_title("Basic vs coverage-guided: cost as N grows")
ax.grid(True, which="major", alpha=0.3)
ax.legend()
fig.tight_layout()
fig.savefig("plot_scaling.png", dpi=150)


# ---- Figure 2: how fast each fuzzer reaches deeper conditions ----
def depth_curve(mode, n):
    """(median iterations to first reach depth d, d) for each d reached by more than half the trials."""
    total = len(trials[(mode, n)])
    xs, ys = [], []
    for d in range(1, n + 1):
        vals = [hits[(mode, n, t)].get(d, float("inf")) for t in range(total)]
        if sum(v != float("inf") for v in vals) * 2 > total:
            xs.append(st.median(vals))
            ys.append(d)
    return xs, ys


basic_ns = {n for (m, n) in trials if m == "basic"}
guided_ns = {n for (m, n) in trials if m == "guided"}
common = max(basic_ns & guided_ns) if basic_ns & guided_ns else None
biggest = max(guided_ns) if guided_ns else None

series = []
if common:
    series += [("basic", common, "-"), ("guided", common, "-")]
if biggest and biggest != common:
    series.append(("guided", biggest, "--"))

fig, ax = plt.subplots(figsize=(7, 4.5))
for mode, n, style in series:
    xs, ys = depth_curve(mode, n)
    ax.plot(xs, ys, marker="o", linestyle=style, color=COLORS[mode], label=f"{mode} (N={n})")
ax.set_xscale("log")
ax.set_xlabel("iterations (median over trials)")
ax.set_ylabel("deepest condition passed")
ax.set_title("Time to reach deeper conditions")
ax.grid(True, which="major", alpha=0.3)
ax.legend()
fig.tight_layout()
fig.savefig("plot_depth.png", dpi=150)

print("\nSaved plot_scaling.png and plot_depth.png")