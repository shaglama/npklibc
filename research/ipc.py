"""Measure local IPC and asynchronous reads on one allowed CPU."""
import csv
import os
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import uuid

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c

out = Path("build/bench/ipc")
out.mkdir(parents=True, exist_ok=True)
cpu = min(os.sched_getaffinity(0))
order = ["npklibc", "glibc", "musl"]
for name in order:
    compile_c("research/ipc.c", out/name, name)
os.sched_setaffinity(0, {cpu})
calls = {"sem_pair": 200000, "mq_pair_32": 10000, "aio_read_4096": 1000}
with (out/"samples.csv").open("w", newline="") as f:
    rows = csv.writer(f, lineterminator="\n")
    rows.writerow(["cpu", "operation", "library", "trial", "ns_per_call"])
    for trial in range(8):
        for name in order:
            leaf = "npkbench-"+uuid.uuid4().hex
            try:
                with TemporaryDirectory(dir=out) as work:
                    data = subprocess.check_output([(out/name).resolve(), "/"+leaf],
                                                   cwd=work, env={}, timeout=60)
            finally:
                for folder, prefix in (("/dev/shm", ""), ("/dev/shm", "sem."), ("/dev/mqueue", "")):
                    (Path(folder)/(prefix+leaf)).unlink(missing_ok=True)
            for (label, count), elapsed in zip(calls.items(), struct.unpack("<3Q", data)):
                if not elapsed:
                    raise SystemExit(f"empty interval for {label}")
                if trial:
                    rows.writerow([cpu, label, name, trial, elapsed/count])
        order.append(order.pop(0))
print(f"CPU {cpu} IPC samples in {out}/samples.csv")
