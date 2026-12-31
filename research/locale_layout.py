#!/usr/bin/env python3
"""Measure locale and formatting calls with the same input and four different code placements."""
import argparse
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
    addresses = {parts[2]: int(parts[0], 16) % 64 for line in symbols.splitlines()
                 if len(parts := line.split()) == 3 and parts[1] in ("T", "t")}
    # Package 508 specialized the byte formatters by input type.
    return tuple(addresses[name if name in addresses else name + "<uint8>"] for name in functions)


parser = argparse.ArgumentParser(description=__doc__)
mode = parser.add_mutually_exclusive_group()
mode.add_argument("--format", action="store_true", help="compare byte formatting and scanning using whole libc.a files")
mode.add_argument("--unicode", action="store_true", help="compare UTF-8 string conversion kernels")
parser.add_argument("objects", type=Path, nargs="*", help="additional archive members or, with --format, archives")
args = parser.parse_args()
sizes = 6
if args.format:
    member, source, target = "libc.a", "format.c", "format-layout"
    functions = ("npk.render.format", "npk.scan.scan")
    operations = ("snprintf", "sscanf")
    header, record, sizes = 0, struct.Struct("<4Q"), 7
elif args.unicode:
    member, source, target = "language.o", "unicode.c", "unicode-layout"
    functions = ("npk.multibyte.c_mbsnrtowcs", "npk.multibyte.c_wcsnrtombs")
    header, record = 56, struct.Struct("<7Q")
    operations = ("mbs-ascii", "wcs-ascii", "mbs-mixed", "wcs-mixed")
else:
    member, source, target = "strings.o", "locales.c", "layout"
    functions = operations = ("strcoll_l", "strxfrm_l")
    header, record = 64, struct.Struct("<4Q")

build = Path("build/O2")
root = Path("build/bench") / target
root.mkdir(parents=True, exist_ok=True)
os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
compile_c(Path("research") / source, root / "caller", "npklibc",
          flags=("-DNPK_BENCH_CLOCK_ID=3L",))  # CLOCK_THREAD_CPUTIME_ID
objects = [build / member, *args.objects]
if any(obj.name != member for obj in objects) or len({p.parent.name for p in objects}) != len(objects):
    raise SystemExit(f"Pass {member} files from uniquely named directories. O2 is included.")

runs = []
for i, obj in enumerate(objects):
    archive = root / f"variant{i}.a"
    if args.format:
        # The earlier core and locale objects use a different stream ABI.
        shutil.copyfile(obj, archive)
    else:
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
        if len(data) != header + sizes * record.size:
            raise SystemExit(f"{path} incomplete benchmark")
        if trial:
            for size, count, *values in record.iter_unpack(data[header:]):
                for i, op in enumerate(operations):
                    off, ns = positions[i % 2], values[i]
                    samples.setdefault((op, size, label, off), []).append(ns / count)

output = root / "samples.csv"
with output.open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["operation", "bytes", "variant", "address_mod_64", "median_ns",
                     *[f"trial{i}_ns" for i in range(1, 8)]])
    for key, values in sorted(samples.items()):
        writer.writerow([*key, round(statistics.median(values), 3), *[round(v, 3) for v in values]])
print(output)
