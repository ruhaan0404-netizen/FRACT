# compare.py - side-by-side summary of libFuzzer and AFL++ results.
# Usage: python3 compare.py results_libfuzzer.csv results_afl.csv
import csv
import statistics as st
import sys
from collections import defaultdict


def load(path, execs_col):
    rows = defaultdict(list)
    with open(path) as f:
        for r in csv.DictReader(f):
            rows[r["bug"]].append({"found": r["found"] == "1",
                                   "secs": float(r["seconds"]),
                                   "execs": int(r[execs_col]),
                                   "right": r["error_type"] == r["expected"]})
    return rows


def cell(rs):
    """found/total, median seconds, median executions (median over ALL trials;
    '>' means fewer than half the trials found the bug, so the value is a lower bound)."""
    found = sum(r["found"] for r in rs)
    pre = "" if found * 2 > len(rs) else ">"
    secs = st.median(r["secs"] for r in rs)
    execs = st.median(r["execs"] for r in rs)
    return f"{found}/{len(rs)}", f"{pre}{secs:.2f}", f"{pre}{execs:,.0f}"


lib = load(sys.argv[1], "approx_execs")
afl = load(sys.argv[2], "execs")

print(f"{'bug':<9}| {'libFuzzer: found':<17}{'sec':<9}{'execs':<13}| {'AFL++: found':<14}{'sec':<9}{'execs'}")
for bug in ("stack", "uaf", "heap"):
    if bug in lib and bug in afl:
        a, b, c = cell(lib[bug])
        d, e, g = cell(afl[bug])
        print(f"{bug:<9}| {a:<17}{b:<9}{c:<13}| {d:<14}{e:<9}{g}")
for name, data in (("libFuzzer", lib), ("AFL++", afl)):
    if "control" in data:
        crashed = sum(r["found"] for r in data["control"])
        print(f"control ({name}): {crashed}/{len(data['control'])} crashed (0 expected)")
wrong = [(n, b) for n, d in (("libFuzzer", lib), ("AFL++", afl)) for b, rs in d.items()
         for r in rs if r["found"] and not r["right"] and b != "control"]
print(f"crashes of the wrong type: {len(wrong)}")
