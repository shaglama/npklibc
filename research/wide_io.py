#!/usr/bin/env python3
"""Compare wide I/O and check for changes in the shared byte formatters."""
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


def measure(source, names, sizes, archive, label):
    record = struct.Struct(f"<{len(names)+2}Q")
    programs = []
    for lib in ("npklibc", "musl", "glibc"):
        path = out / (source + "-" + lib)
        flags = ["-DNPK_BENCH_CLOCK_ID=3L"]  # CLOCK_THREAD_CPUTIME_ID
        if lib == "glibc" and source == "wide_io":
            flags.append("-Wl,-u,_IO_wfile_doallocate")
        compile_c(f"research/{source}.c", path, lib, flags=flags)
        programs.append((lib, path))
    if archive:
        # Use exactly the same caller object and entry point.
        path = out / (source + "-" + label)
        subprocess.run(["ld.lld", "-static", "--gc-sections", "-o", path, "build/O2/crt1.o",
                        out / (source + "-npklibc.o"), archive], check=True)
        programs.append((label, path))
    for trial in range(8):
        start = trial % len(programs)
        for lib, path in programs[start:] + programs[:start]:
            data = subprocess.check_output([path], timeout=30)
            if len(data) != sizes * record.size:
                raise SystemExit(f"{path} incomplete timing results")
            for n, reps, *elapsed in record.iter_unpack(data):
                if trial:
                    for op, ns in zip(names, elapsed):
                        samples.setdefault((op, n, lib), []).append(ns/reps)


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--base", type=Path, help="archive with the first wide implementation")
parser.add_argument("--previous", type=Path, help="archive before package 508 for byte comparison")
args = parser.parse_args()
os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
out = Path("build/bench/wide")
out.mkdir(parents=True, exist_ok=True)
samples = {}
measure("wide_io", ["fputws", "fgetws", "swprintf-ls", "swscanf-ls", "snprintf-ls",
                    "swprintf-s", "fputws-mem"], 6, args.base, "base")
measure("format", ["snprintf", "sscanf"], 7, args.previous, "previous")
with (out / "samples.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["operation", "elements", "library", "median_ns",
                     *[f"trial{i}_ns" for i in range(1,8)]])
    for key, values in sorted(samples.items()):
        writer.writerow([*key, round(statistics.median(values),3), *[round(v,3) for v in values]])
print("Wide and byte I/O CPU times in", out / "samples.csv")
