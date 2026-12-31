#!/usr/bin/env python3
"""CPU and elapsed cost per fresh process, including the pointer check and exit."""
import argparse
import csv
import os
from pathlib import Path
from statistics import median
import subprocess
import sys
from time import perf_counter_ns
sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c, LOCAL, WARNINGS
from pie_checks import link, native, PACK

parser = argparse.ArgumentParser()
parser.add_argument("--base", type=Path, help="also link the original PIE entry and archive from this directory")
args = parser.parse_args()
root = Path("build/O2")
out = Path("build/bench/pie")
out.mkdir(parents=True, exist_ok=True)
cpu = min(os.sched_getaffinity(0))
os.sched_setaffinity(0, {cpu})


def programs(count):
    source = out / f"input-{count}.c"
    source.write_text(f"#define COUNT {count}\n" + Path("research/pie.c").read_text())
    obj = source.with_suffix(".o")
    subprocess.run(["gcc", *WARNINGS, *LOCAL, "-fPIE", "-fno-builtin", "-O2", "-c",
                    source, "-o", obj], check=True)
    variants = {"npklibc": ("fixed", "rela", "packed"), "musl": ("fixed", "pie"), "glibc": ("fixed", "pie")}
    if args.base:
        variants["base"] = ("rela", "packed")
    for lib, modes in variants.items():
        for mode in modes:
            path = out / f"{lib}-{mode}-{count}"
            if lib in ("npklibc", "base"):
                link(root if lib == "npklibc" else args.base, obj, path, "ld.lld",
                     PACK if mode == "packed" else [], fixed=mode == "fixed")
            elif mode == "fixed":
                compile_c(source, path, lib, flags=["-fPIE"])
            else:
                native(path, lib, "O2", source)
            yield lib, mode, path


def sample(path):
    # wait4 reports this child's user + system CPU. The parent stays out
    # of that measurement. Record wall time separately, including spawn.
    times = []
    for _ in range(31):
        start = perf_counter_ns()
        pid = os.posix_spawn(path, [str(path)], {"LC_ALL": "C"})
        _, status, usage = os.wait4(pid, 0)
        times.append(((usage.ru_utime + usage.ru_stime)*1e6, (perf_counter_ns()-start)/1000))
        if status:
            raise SystemExit(f"{path} failed with wait status {status}")
    return [round(median(group), 3) for group in zip(*times)]


with (out / "samples.csv").open("w", newline="") as f:
    rows = csv.writer(f, lineterminator="\n")
    rows.writerow(["cpu", "pointers", "library", "link", "bytes", "trial", "cpu_us", "elapsed_us"])
    for count in (0, 4096, 65536):
        variants = list(programs(count))
        for trial in range(8):
            for lib, mode, path in variants[trial:] + variants[:trial]:
                timing = sample(path)
                if trial:
                    rows.writerow([cpu, count, lib, mode, path.stat().st_size, trial, *timing])
        print(f"cpu {cpu} startup with {count} pointers passed", flush=True)
