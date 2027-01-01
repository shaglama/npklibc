"""Sample conversion across 2 KiB and precompiled matching with captures."""
import csv
import os
from pathlib import Path
import struct
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c

out = Path("build/bench/unix")
out.mkdir(parents=True, exist_ok=True)
cpu = min(os.sched_getaffinity(0))
os.sched_setaffinity(0, {cpu})
order = ["npklibc", "glibc", "musl"]
for name in order:
    compile_c("research/unix.c", out/name, name)
calls = {"utf16_2047":1000, "utf16_2048":1000, "utf16_2049":1000, "regexec":20000}
with (out/"samples.csv").open("w", newline="") as f:
    rows = csv.writer(f, lineterminator="\n")
    rows.writerow(["cpu", "operation", "library", "trial", "ns_per_call"])
    for trial in range(8):
        for name in order:
            data = subprocess.check_output([out/name], env={}, timeout=30)
            for (label, count), elapsed in zip(calls.items(), struct.unpack("<4Q", data)):
                if not elapsed:
                    raise SystemExit(f"empty interval for {label}")
                if trial:
                    rows.writerow([cpu, label, name, trial, elapsed/count])
        order.append(order.pop(0))
print(f"CPU {cpu} Unix text samples in {out}/samples.csv")
