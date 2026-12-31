"""Compare the pinned SQLite engine with static GCC callers on one logical CPU."""
import argparse
import csv
import os
from pathlib import Path
import statistics
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c
from sqlite_checks import FLAGS, engine

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--reuse-engine", action="store_true", help="reuse the current O2 GCC engine objects")
parser.add_argument("--base", type=Path, help="relink the same caller with an older crt1.o and libc.a")
mode = parser.add_mutually_exclusive_group()
mode.add_argument("--single-thread", action="store_true", help="disable SQLite mutexes before opening a database")
mode.add_argument("--bytes", action="store_true", help="measure isolated fill, copy and comparison loops instead")
args = parser.parse_args()
root = Path("build/bench/bulk" if args.bytes else "build/bench/sqlite")
root.mkdir(parents=True, exist_ok=True)
build = Path("build/O2")
libs = ["npklibc", "glibc", "musl"]
for lib in libs:
    extras = []
    if args.bytes:
        compile_c("research/bulk.c", root/lib, lib)
    else:
        obj = build/f"sqlite-engine-{lib}-gcc.o" if args.reuse_engine else engine(build, lib)
        extras.append(obj)
        compile_c("research/sqlite_bench.c", root/lib, lib, flags=FLAGS, extra_objects=extras)
    if args.base and lib=="npklibc":
        subprocess.run(["ld.lld", "-static", "--gc-sections", "-o", root/"base", args.base/"crt1.o",
                        root/"npklibc.o", *extras, args.base/"libc.a"], check=True)
if args.base:
    libs.append("base")

os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
expected = [(op, size, count) for size in (64, 2047, 2048, 2049, 8193)
            for op, count in (("insert",4096), ("lookup",16384), ("sort",32768), ("rollback",4096))]
if args.bytes:
    expected = [(op+"+"+off, size, 4000000//(size+8)+500)
                for size in (0,1,8,16,32,64,256,2047,2048,2049,4096,65536)
                for off in ("0","1") for op in ("memset","memcpy","equal","first","last")]
samples = {}
flags = ["--single-thread"] if args.single_thread else []
for trial in range(8):
    for lib in libs:
        result = subprocess.check_output([root/lib, *flags], text=True, timeout=60)
        rows = [line.split() for line in result.splitlines()]
        if [(op, int(n), int(count)) for op, n, count, elapsed in rows] != expected:
            raise SystemExit(f"unexpected SQLite samples from {lib}")
        for op, n, count, elapsed in rows:
            if trial:
                samples.setdefault((op, int(n), lib), []).append(int(elapsed)/int(count))
    libs = libs[1:] + libs[:1]
    print(f"{root.name} timing round {trial} complete", flush=True)

path = root/("single.csv" if args.single_thread else "samples.csv")
with path.open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["operation", "bytes", "library", "median_ns", *[f"trial{i}_ns" for i in range(1, 8)]])
    for key, values in sorted(samples.items()):
        writer.writerow([*key, round(statistics.median(values), 3), *[round(v, 3) for v in values]])
print("Thread CPU times in", path)
