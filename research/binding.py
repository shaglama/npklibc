#!/usr/bin/env python3
"""One fixed caller and one shared library per TLS model for all three runtimes."""
import csv
import os
from pathlib import Path
import struct
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import LOCAL, MUSL, WARNINGS
from loader_checks import build, library, program

root = Path("build/O2")
out = Path("build/bench/binding")
out.mkdir(parents=True, exist_ok=True)
cpu = min(os.sched_getaffinity(0))
os.sched_setaffinity(0, {cpu})
flags = ["gcc", *WARNINGS, *LOCAL, "-O2", "-fPIC", "-fno-builtin", "-c", "research/binding.c"]
caller = out/"caller.o"
build(*flags, "-o", caller)
variants = []
for model, options, reloc in [
    ("initial", ["-ftls-model=initial-exec"], "TPOFF64"),
    ("dynamic", ["-mtls-dialect=gnu"], "DTPMOD64"),
    ("descriptor", ["-mtls-dialect=gnu2"], "TLSDESC"),
]:
    obj = out/(model+".o")
    so = out/(model+".so")
    build(*flags, "-DLIBRARY", *options, "-o", obj)
    library("ld.lld", so, obj)
    if "R_X86_64_"+reloc not in subprocess.check_output(["readelf", "-rW", so], text=True):
        raise SystemExit(f"{model} lost the expected relocation")
    for name in ("npklibc", "glibc", "musl"):
        path = out/f"{model}-{name}"
        if name == "npklibc":
            program(root, "ld.lld", path, caller, so, search="$ORIGIN:$ORIGIN/../../O2")
        else:
            lib = MUSL/"lib/x86_64-linux-musl"
            extra, tail = [], []
            if name == "musl":
                extra = ["-nostdlib", "-Wl,--dynamic-linker,"+str((lib/"libc.so").absolute()),
                         lib/"Scrt1.o", lib/"crti.o"]
                tail = ["-L"+str(lib), "-lc", "-lgcc", lib/"crtn.o"]
            build("gcc", "-fuse-ld=lld", "-pie", "-Wl,-rpath,$ORIGIN,-z,now,--allow-shlib-undefined",
                  *extra, caller, so, *tail, "-o", path)
        variants.append((model, name, path))

with (out/"samples.csv").open("w", newline="") as f:
    rows = csv.writer(f, lineterminator="\n")
    rows.writerow(["cpu", "model", "library", "trial", "ns_per_call"])
    for trial in range(8):
        for model, name, path in variants[trial:]+variants[:trial]:
            result = subprocess.check_output([path], env={"LC_ALL": "C"}, timeout=15)
            elapsed, = struct.unpack("<Q", result)
            if trial:
                rows.writerow([cpu, model, name, trial, elapsed/2000000])
print(f"cpu {cpu} TLS access checks and measurements passed")
