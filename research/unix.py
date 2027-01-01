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
# Check all mappings and the invalid-byte policy before timing. Some
# libraries substitute a character where glibc and npklibc reject input.
expected = None
for name in ("glibc", "npklibc"):
    exe = out/("codepages-"+name)
    compile_c("research/codepages.c", exe, name)
    data = subprocess.check_output([exe], env={}, timeout=30)
    if len(data)!=7*256*4 or (expected is not None and data!=expected):
        raise SystemExit(f"{name} single-byte conversion mismatch")
    expected = data
print("All 1,792 single-byte mappings matched glibc")

cpu = min(os.sched_getaffinity(0))
os.sched_setaffinity(0, {cpu})
order = ["npklibc", "glibc", "musl"]
for name in order:
    compile_c("research/unix.c", out/name, name)
# Optionally relink the very same caller against the pre-optimization build.
if "NPK_UNIX_BASE" in os.environ:
    base = Path(os.environ["NPK_UNIX_BASE"])
    subprocess.run(["ld.lld", "-static", "--gc-sections", "-o", out/"base",
                    base/"crt1.o", out/"npklibc.o", base/"libc.a"], check=True)
    order.append("base")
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
