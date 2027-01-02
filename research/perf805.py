#!/usr/bin/env python3
"""Package 805 paired microbenchmark & real-application harness."""
import argparse
import csv
import os
from pathlib import Path
import statistics
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c, LOCAL, WARNINGS

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--base", type=Path, help="directory containing baseline crt1.o and libc.a (e.g. build/bench/base-804)")
parser.add_argument("--cpu", type=int, default=None, help="pin to this logical CPU (default: lowest allowed)")
parser.add_argument("--rounds", type=int, default=7, help="measured rounds after 1 warmup round")
parser.add_argument("--out", type=Path, default=Path("build/bench/perf805.csv"), help="output CSV path")
args = parser.parse_args()

avail = sorted(os.sched_getaffinity(0))
cpu = args.cpu if args.cpu is not None else avail[0]
os.sched_setaffinity(0, {cpu})

root = Path("build/bench/perf805")
root.mkdir(parents=True, exist_ok=True)
build = Path("build/O2")

variants = []
compile_c("research/perf805.c", root / "npklibc", "npklibc", flags=["-DNPK_ALLOW_CAPS"])
variants.append(("npklibc-avx2", [root / "npklibc"]))
variants.append(("npklibc-sse2", [root / "npklibc", "--sse2"]))

if args.base:
    base_obj = root / "base.o"
    subprocess.run(["gcc", *LOCAL, *WARNINGS, "-fno-builtin", "-U_FORTIFY_SOURCE", "-O2",
                    "-c", "research/perf805.c", "-o", str(base_obj)], check=True)
    subprocess.run(["ld.lld", "-static", "--gc-sections", "-o", str(root / "base"),
                    str(args.base / "crt1.o"), str(base_obj), str(args.base / "libc.a")], check=True)
    variants.append(("base-804", [root / "base"]))

compile_c("research/perf805.c", root / "glibc", "glibc", flags=["-pthread"])
variants.append(("glibc", [root / "glibc"]))
compile_c("research/perf805.c", root / "musl", "musl", flags=["-pthread"])
variants.append(("musl", [root / "musl"]))

samples = {}
order = list(variants)
for trial in range(args.rounds + 1):
    for label, cmd in order:
        out = subprocess.check_output(cmd, text=True, timeout=60)
        if trial == 0:
            continue
        for line in out.splitlines():
            op, n, reps, ns = line.split()
            samples.setdefault((op, int(n), label), []).append(int(ns) / int(reps))
    order = order[1:] + order[:1]

args.out.parent.mkdir(parents=True, exist_ok=True)
with args.out.open("w") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(["operation", "bytes", "variant", "cpu", "median_ns",
                *[f"trial{i}_ns" for i in range(1, args.rounds + 1)]])
    for (op, n, label), vals in sorted(samples.items()):
        w.writerow([op, n, label, cpu, round(statistics.median(vals), 3),
                    *[round(v, 3) for v in vals]])

labels = [v[0] for v in variants]
header = f"{'operation':14} {'bytes':>6} " + " ".join(f"{l:>13}" for l in labels)
print(f"CPU {cpu} medians (ns/op) -> {args.out}")
print(header)
for op, n in sorted({(k[0], k[1]) for k in samples}):
    cols = []
    for l in labels:
        v = samples.get((op, n, l))
        cols.append(f"{statistics.median(v):13.2f}" if v else f"{'-':>13}")
    print(f"{op:14} {n:6d} " + " ".join(cols))
