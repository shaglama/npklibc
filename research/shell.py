"""Measure POSIX shell/build utility hot paths on one allowed CPU."""
import csv
import os
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c

out = Path("build/bench/shell")
out.mkdir(parents=True, exist_ok=True)
cpu = min(os.sched_getaffinity(0))
order = ["npklibc", "glibc", "musl"]
for name in order:
    compile_c("research/shell.c", out / name, name)
os.sched_setaffinity(0, {cpu})
calls = {"stpcpy_2048": 200000, "mempcpy_2048": 200000, "getopt_long_6": 50000, "scandir_64": 2000}
with (out / "samples.csv").open("w", newline="") as f:
    rows = csv.writer(f, lineterminator="\n")
    rows.writerow(["cpu", "operation", "library", "trial", "ns_per_call"])
    for trial in range(8):
        for name in order:
            with TemporaryDirectory(dir=out) as work:
                data = subprocess.check_output([(out / name).resolve()], cwd=work,
                                               env={"LC_ALL": "C"}, timeout=60)
            for (label, count), elapsed in zip(calls.items(), struct.unpack("<4Q", data)):
                if not elapsed:
                    raise SystemExit(f"empty interval for {label}")
                if trial:
                    rows.writerow([cpu, label, name, trial, elapsed / count])
        order.append(order.pop(0))
print(f"CPU {cpu} shell utility samples in {out}/samples.csv")
