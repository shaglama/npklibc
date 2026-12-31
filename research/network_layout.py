#!/usr/bin/env python3
"""Relink the network benchmark to vary the address of the same htonl code."""
import csv
import os
from pathlib import Path
import re
import statistics
import struct
import subprocess

os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
bench = Path("build/bench/network")
folder = bench / "layout"
folder.mkdir(exist_ok=True)
order = folder / "order"
order.write_text("main\npad\nhtonl\n")


def build(n):
    obj = folder / f"pad{n}.o"
    path = folder / f"pad{n}"
    # This retained section is never executed. Keep main at the same address.
    asm = f""".section .text.pad,"ax",@progbits
.globl pad
pad: .fill {n},1,0x90
.section .note.GNU-stack,"",@progbits
"""
    subprocess.run(["as", "-o", obj], input=asm, text=True, check=True)
    subprocess.run(["ld.lld", f"--symbol-ordering-file={order}", "-static", "--gc-sections",
                    "-o", path, "build/O2/crt1.o", "--undefined=pad", obj,
                    bench / "npklibc.o", "build/O2/libc.a"], check=True)
    code = subprocess.check_output(["objdump", "-d", path], text=True)
    call = re.search(r"([a-f0-9]+):[^\n]*call\s+([a-f0-9]+) <htonl>", code)
    if not call or not re.search(r"<htonl>:\n.*89 f8.*\n.*0f c8.*\n.*c3", code):
        raise SystemExit(f"{path} changed the call or byte swap, inspect the disassembly")
    return n, *call.groups(), path


rows = [build(n) for n in range(16, 144, 16)]
if len({r[1] for r in rows}) != 1 or len({r[2] for r in rows}) != len(rows):
    raise SystemExit("Expected one call site and eight different locations for htonl")
values = {n: [] for n, *_ in rows}
for trial in range(8):
    for n, call, target, path in rows:
        count, _, elapsed, *_ = struct.unpack("<14Q", subprocess.check_output([path], timeout=30))
        if trial:
            values[n].append(round(elapsed / count, 3))
    rows = rows[1:] + rows[:1]
with (folder / "samples.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["padding_bytes", "call_hex", "htonl_hex", "median_ns",
                     *[f"trial{i}_ns" for i in range(1, 8)]])
    for n, call, target, path in sorted(rows):
        writer.writerow([n, call, target, statistics.median(values[n]), *values[n]])
print("Byte-swap timings in", folder / "samples.csv")
