#!/usr/bin/env python3
"""Rotate static Lua builds and allocator controls on one logical CPU."""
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
from lua_checks import build, ENV

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--previous", type=Path, help="optimized archive before changing allocator bins")
args = parser.parse_args()
root = Path("build/bench/lua")
root.mkdir(parents=True, exist_ok=True)
programs = {}
for lib in ("npklibc", "musl", "glibc"):
    heap = root / ("bytes-" + lib)
    compile_c("research/bytes.c", heap, lib, flags=["-DNPK_BENCH_CLOCK_ID=3L"])
    programs[lib] = build(root, lib), heap
if args.previous:
    pair = []
    for current in programs["npklibc"]:
        path = root / (current.name + "-previous")
        subprocess.run(["ld.lld", "-static", "--gc-sections", "-o", path,
                        "build/O2/crt1.o", current.with_suffix(".o"), args.previous], check=True)
        pair.append(path)
    programs["previous"] = pair

os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
samples = {}
libs = list(programs)
for trial in range(8):
    for lib in libs:
        lua, heap = programs[lib]
        out = subprocess.check_output([lua, "research/lua_bench.lua"], env=ENV, text=True, timeout=120)
        rows = [line.split() for line in out.splitlines() if line.startswith("sample ")]
        expected = [("concat", n, 50000, (n+122)*50000) for n in (2047, 2048, 2049)]
        expected += [("read-number", 6, 100000, 12350000), ("constructs", 0, 1, 1)]
        if ("testing short-circuit optimizations (0)" not in out or "\nOK\n" not in out or
                [(op, int(n), int(reps), int(total)) for _, op, n, reps, us, total in rows] != expected):
            raise SystemExit(f"bad Lua result from {lua}")
        if trial:
            for _, op, n, reps, us, total in rows:
                samples.setdefault((op, int(n), lib), []).append(int(us)*1000/int(reps))
        data = subprocess.check_output([heap], timeout=30)
        if len(data) != 19*56:
            raise SystemExit(f"bad allocator control from {heap}")
        for n, off, reps, scan, copy, cycles, elapsed in struct.iter_unpack("<7Q", data):
            if trial and cycles:
                name = "malloc+free" if reps else "mixed"
                samples.setdefault((name, n, lib), []).append(elapsed/cycles)
    libs = libs[1:] + libs[:1]
    print(f"Lua timing round {trial} complete", flush=True)

with (root / "samples.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["operation", "bytes", "library", "median_ns",
                     *[f"trial{i}_ns" for i in range(1, 8)]])
    for key, values in sorted(samples.items()):
        writer.writerow([*key, round(statistics.median(values), 3), *[round(v, 3) for v in values]])
print("Lua and allocator CPU times in", root / "samples.csv")
