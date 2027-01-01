#!/usr/bin/env python3
"""Compare fresh processes resolving a varying number of distinct data symbols."""
import argparse
import csv
import os
from pathlib import Path
import sys

from startup import sample
sys.path.insert(0, str(Path("tests").resolve()))
from cc import MUSL, WARNINGS
from loader_checks import build, library, program

parser = argparse.ArgumentParser()
parser.add_argument("--base", type=Path, help="compare another set of npklibc shared startup artifacts")
args = parser.parse_args()
out = Path("build/bench/loader")
out.mkdir(parents=True, exist_ok=True)
cpu = min(os.sched_getaffinity(0))
os.sched_setaffinity(0, {cpu})


def programs(count):
    # Use the same caller object and shared data file in every link.
    definitions = "".join(f"int item_{i}={i+1};\n" for i in range(count))
    imports = "".join(f"extern int item_{i};\n" for i in range(count))
    addresses = ", ".join(f"&item_{i}" for i in range(count))
    caller = imports + f"""static int *volatile refs[] = {{{addresses}}};
int main(void)
{{
    for (int i=0; i<{count}; ++i) if (*refs[i]!=i+1) return 1;
    return 0;
}}
"""
    for name, source in (("caller", caller), ("data", definitions)):
        path = out / (name+".c")
        path.write_text(source)
        build("gcc", *WARNINGS, "-O2", "-fPIC", "-fno-stack-protector", "-c", path, "-o", path.with_suffix(".o"))
    data = out / f"values-{count}.so"
    library("ld.lld", data, out/"data.o", flags=["--hash-style=gnu"])
    obj = out / "caller.o"
    for label, root in (("npklibc", Path("build/O2")), ("base", args.base)):
        if root:
            path = out / f"{label}-{count}"
            program(root, "ld.lld", path, obj, data, search="$ORIGIN:"+str(root.absolute()))
            yield label, path
    common = ["gcc", "-fuse-ld=lld", "-pie", "-Wl,-rpath,$ORIGIN,-z,now"]
    lib = MUSL/"lib/x86_64-linux-musl"
    musl, glibc = out/f"musl-{count}", out/f"glibc-{count}"
    build(*common, "-nostdlib", "-Wl,--dynamic-linker,"+str((lib/"libc.so").absolute()),
          lib/"Scrt1.o", lib/"crti.o", obj, data, "-L"+str(lib), "-lc", "-lgcc", lib/"crtn.o", "-o", musl)
    build(*common, obj, data, "-o", glibc)
    yield "musl", musl
    yield "glibc", glibc


with (out/"samples.csv").open("w", newline="") as f:
    rows = csv.writer(f, lineterminator="\n")
    rows.writerow(["cpu", "imports", "library", "trial", "cpu_us", "elapsed_us"])
    for count in (1, 128, 1024):
        variants = list(programs(count))
        for trial in range(8):
            shift = trial % len(variants)
            for label, path in variants[shift:] + variants[:shift]:
                timing = sample(path)
                if trial:
                    rows.writerow([cpu, count, label, trial, *timing])
        print(f"cpu {cpu} shared startup with {count} imports passed", flush=True)
