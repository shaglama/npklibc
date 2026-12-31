#!/usr/bin/env python3
"""Thread CPU time for static TLS access and guarded image creation."""
import csv
import os
from pathlib import Path
import statistics
import struct
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c

out = Path("build/bench/tls")
out.mkdir(parents=True, exist_ok=True)
cpu = min(os.sched_getaffinity(0))
os.sched_setaffinity(0, {cpu})
flags = ["-ffreestanding", "-fno-stack-protector"]
programs = []
for lib in ("npklibc", "musl", "glibc"):
    path = out / lib
    compile_c("research/tls.c", path, lib, flags=flags)
    programs.append((path, lib, 4, ("local-exec", "errno-lookup")))
for size in (0, 8, 2047, 2048, 2049, 4096, 65536):
    path = out / f"image-{size}"
    compile_c("research/tls.c", path, "npklibc", flags=[*flags, f"-DIMAGE_BYTES={size}"])
    programs.append((path, "npklibc", size, ("create-release",)))

samples = {}
for trial in range(8):
    for path, lib, size, names in programs[trial:] + programs[:trial]:
        data = subprocess.check_output([path], timeout=20)
        reps, *times = struct.unpack(f"<{len(names)+1}Q", data)
        if trial:
            for op, elapsed in zip(names, times):
                samples.setdefault((op, size, lib), []).append(elapsed/reps)
with (out / "samples.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["operation", "bytes", "library", "median_ns",
                     *[f"trial{i}_ns" for i in range(1, 8)]])
    for key, values in sorted(samples.items()):
        writer.writerow([*key, round(statistics.median(values), 3), *[round(v, 3) for v in values]])
print(f"TLS measurements on CPU {cpu} in", out / "samples.csv")
