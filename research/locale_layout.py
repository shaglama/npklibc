#!/usr/bin/env python3
"""Measure locale calls with the same input and four different code placements."""
import csv
import os
from pathlib import Path
import shutil
import statistics
import struct
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c


def link(archive, path, padding):
    # Keep a block of unexecuted padding between startup and the caller.
    asm = root / "padding.asm"
    obj = asm.with_suffix(".o")
    asm.write_text(f"section .text\nglobal padding\npadding: times {padding} nop\n")
    subprocess.run(["nasm", "-f", "elf64", asm, "-o", obj], check=True)
    subprocess.run(["ld.lld", "-static", "--gc-sections", "--undefined=padding",
                    "-o", path, build / "crt1.o", obj, root / "caller.o", archive], check=True)
    symbols = subprocess.check_output(["nm", path], text=True)
    return tuple(next(int(line.split()[0], 16) % 64 for line in symbols.splitlines()
                      if line.endswith(" T " + name)) for name in ("strcoll_l", "strxfrm_l"))


build = Path("build/O2")
root = Path("build/bench/layout")
root.mkdir(parents=True, exist_ok=True)
os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
compile_c("research/locales.c", root / "caller", "npklibc",
          flags=("-DNPK_BENCH_CLOCK_ID=3L",))  # CLOCK_THREAD_CPUTIME_ID
objects = [build / "strings.o", *map(Path, sys.argv[1:])]
if any(obj.name != "strings.o" for obj in objects) or len({p.parent.name for p in objects}) != len(objects):
    raise SystemExit("Pass strings.o files from uniquely named directories. O2 is included.")

runs = []
for i, obj in enumerate(objects):
    archive = root / f"variant{i}.a"
    shutil.copyfile(build / "libc.a", archive)
    subprocess.run(["ar", "rcsD", archive, obj], check=True)
    offsets = set()
    for padding in (16, 32, 48, 64):
        path = root / f"caller-{i}-{padding}"
        positions = link(archive, path, padding)
        offsets.add(positions)
        runs.append((path, obj.parent.name, positions))
    if any(len(set(column)) != 4 for column in zip(*offsets)):
        raise SystemExit("Linker did not produce four distinct function placements")

samples = {}
for trial in range(8):
    index = trial % len(runs)
    for path, label, positions in runs[index:] + runs[:index]:
        data = subprocess.check_output([path], timeout=30)
        if len(data) != 64 + 6 * 32:
            raise SystemExit(f"{path} incomplete locale benchmark")
        if trial:
            for size, count, cmp_ns, key_ns in struct.iter_unpack("<4Q", data[64:]):
                for op, off, ns in zip(("strcoll_l", "strxfrm_l"), positions, (cmp_ns, key_ns)):
                    samples.setdefault((op, size, label, off), []).append(ns / count)

output = root / "samples.csv"
with output.open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["operation", "bytes", "variant", "address_mod_64", "median_ns",
                     *[f"trial{i}_ns" for i in range(1, 8)]])
    for key, values in sorted(samples.items()):
        writer.writerow([*key, round(statistics.median(values), 3), *[round(v, 3) for v in values]])
print(output)
