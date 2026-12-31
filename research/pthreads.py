#!/usr/bin/env python3
"""Measure pthread lifecycle and steady-state access under one affinity mask."""
import argparse
import csv
import os
from pathlib import Path
import statistics
import struct
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--base", type=Path, help="directory with the first pthread archive and matching crt1.o")
args = parser.parse_args()
out = Path("build/bench/pthreads")
out.mkdir(parents=True, exist_ok=True)
cpu = min(os.sched_getaffinity(0))
os.sched_setaffinity(0, {cpu})
libraries = ["npklibc", "musl", "glibc"]
for lib in libraries:
    compile_c("research/pthreads.c", out / lib, lib,
              flags=["-pthread", "-ffreestanding", "-fno-stack-protector"])

if args.base:
    subprocess.run(["ld.lld", "-static", "--gc-sections", "-o", out / "base",
                    args.base / "crt1.o", out / "npklibc.o", args.base / "libc.a"], check=True)
    libraries.append("base")

samples = {}
names = ["create-join", "self", "getspecific", "set-get"]
for trial in range(8):
    for lib in libraries:
        data = subprocess.check_output([out / lib], timeout=30)
        creates, calls, *times = struct.unpack("<6Q", data)
        if trial:
            for i, name in enumerate(names):
                ns = times[i] / (creates if i == 0 else calls)
                samples.setdefault((name, lib), []).append(ns)
    libraries = libraries[1:] + libraries[:1]
with (out / "samples.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["operation", "library", "median_ns", *[f"trial{i}_ns" for i in range(1, 8)]])
    for key, values in sorted(samples.items()):
        writer.writerow([*key, round(statistics.median(values), 3), *[round(v, 3) for v in values]])
print(f"pthread timings on CPU {cpu} in", out / "samples.csv")
