"""Measure lookup, reopen, late TLS and complete module replacement."""
import csv
import os
from pathlib import Path
import struct
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import LOCAL, MUSL, WARNINGS
from loader_checks import build, library, program

out = Path("build/bench/modules")
out.mkdir(parents=True, exist_ok=True)
cpu = min(os.sched_getaffinity(0))
os.sched_setaffinity(0, {cpu})
flags = ["gcc", *WARNINGS, *LOCAL, "-O2", "-fPIC", "-fno-builtin", "-c", "research/modules.c"]
caller = out/"caller.o"
build(*flags, "-o", caller)
build(*flags, "-DLIBRARY", "-mtls-dialect=gnu", "-o", out/"sample.o")
library("ld.lld", out/"sample.so", out/"sample.o")
lib = MUSL/"lib/x86_64-linux-musl"
native = ["gcc", "-fuse-ld=lld", "-pie", "-Wl,-rpath,$ORIGIN,-z,now"]
build(*native, caller, "-ldl", "-o", out/"glibc")
build(*native, "-nostdlib", "-Wl,--dynamic-linker,"+str((lib/"libc.so").absolute()), lib/"Scrt1.o", lib/"crti.o",
      caller, "-L"+str(lib), "-lc", "-lgcc", lib/"crtn.o", "-o", out/"musl")
program(Path("build/O2"), "ld.lld", out/"npklibc", caller, search="$ORIGIN:$ORIGIN/../../O2")
order = ["npklibc", "glibc", "musl"]
calls = {"dlsym":100000, "reopen":100000, "late_tls":2000000, "reload":500}
with (out/"samples.csv").open("w", newline="") as f:
    rows = csv.writer(f, lineterminator="\n")
    rows.writerow(["cpu", "operation", "library", "trial", "ns_per_call"])
    for trial in range(8):
        for name in order:
            data = subprocess.check_output([out/name, "keep" if name=="musl" else "reload"], env={}, timeout=30)
            for (label, count), elapsed in zip(calls.items(), struct.unpack("<4Q", data)):
                if name=="musl" and label=="reload":
                    continue
                if not elapsed:
                    raise SystemExit(f"empty interval for {label}")
                if trial:
                    rows.writerow([cpu, label, name, trial, elapsed/count])
        order.append(order.pop(0))
print(f"CPU {cpu} loader samples in {out}/samples.csv")
