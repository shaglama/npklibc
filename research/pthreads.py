#!/usr/bin/env python3
"""Measure pthreads, shared libc state, file I/O or networking with a fixed CPU affinity mask."""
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

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--base", type=Path, help="directory with an earlier archive and matching crt1.o")
mode = parser.add_mutually_exclusive_group()
mode.add_argument("--resolver", action="store_true", help="measure numeric endpoints and local services")
mode.add_argument("--vector-sizes", action="store_true", help="compare cached reads by byte and vector count")
mode.add_argument("--vectors", action="store_true", help="measure file vectors, message batches and descriptor handoff")
mode.add_argument("--network", action="store_true", help="measure numeric addresses, sockets and ready waits")
mode.add_argument("--primitives", action="store_true", help="measure rwlocks, spin locks, semaphores and barriers")
mode.add_argument("--shared", action="store_true", help="measure CPU time with a parked peer")
mode.add_argument("--sync", action="store_true", help="measure mutexes, once and condition variables")
parser.add_argument("--cpus", type=int, default=1, help="use the first N allowed logical CPUs")
parser.add_argument("--separate", action="store_true", help="pin each of the two primitive workers individually")
args = parser.parse_args()
if args.separate and (not args.primitives or args.cpus != 2):
    parser.error("--separate needs --primitives --cpus 2")
allowed = sorted(os.sched_getaffinity(0))
if not 1 <= args.cpus <= len(allowed):
    parser.error(f"--cpus must be between 1 and {len(allowed)}")
cpus = allowed[:args.cpus]
os.sched_setaffinity(0, cpus)
programs = ("resolver", "network", "vectors", "vector_sizes", "shared", "primitives", "sync")
program = next((key for key in programs if getattr(args, key)), "pthreads")
suffix = "" if args.cpus == 1 else f"-{args.cpus}cpu"
flags = ["-pthread", "-ffreestanding", "-fno-stack-protector"]
if args.separate:
    flags += [f"-DMAIN_CPU={cpus[0]}", f"-DPEER_CPU={cpus[1]}"]
    suffix = "-pinned"
base = Path("build/bench") / program
out = base.with_name(program + suffix)
out.mkdir(parents=True, exist_ok=True)
if suffix and (args.vectors or args.vector_sizes):
    # Both file benchmarks create unlinked inputs under the unsuffixed directory.
    base.mkdir(exist_ok=True)
libraries = ["npklibc", "musl", "glibc"]
for lib in libraries:
    compile_c(f"research/{program}.c", out / lib, lib, flags=flags)

if args.base:
    subprocess.run(["ld.lld", "-static", "--gc-sections", "-o", out / "base",
                    args.base / "crt1.o", out / "npklibc.o", args.base / "libc.a"], check=True)
    libraries.append("base")

samples = {}
if args.resolver:
    names = ["lookup4", "lookup6", "mapped", "reverse4", "reverse6", "service", "port"]
elif args.vector_sizes:
    sizes = (0, 1, 64, 2047, 2048, 2049, 4095, 4096, 4097, 16384, 65536, 1048576)
    names = [f"{op}/{size}" for size in sizes for op in ("pread", "preadv-8", "preadv-9")]
elif args.vectors:
    names = ["pwrite", "pread", "preadv-1", "preadv-8", "preadv-9", "preadv-1024", "pwritev-8",
             "preadv2-8", "pwritev2-8", "pipe", "messages-4", "batch-4", "rights"]
elif args.network:
    names = ["htonl", "parse4", "print4", "parse6", "print6", "parse-mapped", "print-mapped",
             "send-recv", "idle-epoll", "poll", "select", "epoll"]
elif args.shared:
    names = ["alloc64", "alloc2049", "getenv", "encoding", "stream-lock", "fputc", "unlocked", "fwrite64"]
elif args.primitives:
    names = ["read", "write", "busy-write", "spin", "sem", "mtx", "sem-round-trip", "barrier"]
elif args.sync:
    names = ["lock-unlock", "busy-try", "once", "empty-signal", "recursive", "nested", "round-trip", "shared-counter"]
else:
    names = ["create-join", "self", "getspecific", "set-get"]
batch = ("create-join", "round-trip", "sem-round-trip", "barrier")
if args.network:
    batch = names[:7]
elif args.resolver:
    batch = names[5:]
for trial in range(8):
    for lib in libraries:
        data = subprocess.check_output([out / lib], timeout=30)
        iterations, calls, *times = struct.unpack(f"<{len(names)+2}Q", data)
        if trial:
            for name, elapsed in zip(names, times):
                ns = elapsed / (iterations if name in batch else calls)
                samples.setdefault((name, lib), []).append(ns)
    libraries = libraries[1:] + libraries[:1]
with (out / "samples.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["operation", "library", "median_ns", *[f"trial{i}_ns" for i in range(1, 8)]])
    for key, values in sorted(samples.items()):
        writer.writerow([*key, round(statistics.median(values), 3), *[round(v, 3) for v in values]])
print(f"{program} timings on CPUs {cpus} in", out / "samples.csv")
