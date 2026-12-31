#!/usr/bin/env python3
"""Optional end-to-end sample using the three GCC binaries from scripts/test.sh."""
import csv
import os
from pathlib import Path
import re
import statistics
import sys
import tempfile

sys.path.insert(0, str(Path("tests").resolve()))
from lua_checks import language

os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
out = Path("build/bench/lua-suite")
out.mkdir(parents=True, exist_ok=True)
libs = ["npklibc", "musl", "glibc"]
samples = {lib: [] for lib in libs}

with (out / "samples.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["trial", "library", "seed_x", "seed_y", "constant_branch", "cpu_seconds"])
    for trial in range(8):
        for lib in libs:
            with tempfile.TemporaryDirectory(dir=out) as tmp:
                path = Path(tmp) / "lua"
                path.symlink_to(Path(f"build/O2/lua-{lib}-gcc").resolve(strict=True))
                language(path, Path(tmp), lib, large=True)
                log = path.with_suffix(".log").read_text(errors="replace")
            if trial:
                seeds = re.search(r"random seeds: (-?\d+), (-?\d+)", log).groups()
                branch = re.search(r"short-circuit optimizations \(([01])\)", log)[1]
                seconds = float(re.search(r"total time: ([0-9.]+)s", log)[1])
                writer.writerow([trial, lib, *seeds, branch, seconds])
                samples[lib].append(seconds)
                f.flush()
        libs = libs[1:] + libs[:1]
for lib, values in samples.items():
    print(lib, "median CPU seconds", statistics.median(values), "range", min(values), max(values))
