#!/usr/bin/env python3
"""Local, interleaved measurements. Keep the raw samples for pin comparisons."""
import csv
import os
from pathlib import Path
import platform
import statistics
import struct
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import compile_c

root = Path("build/bench")
libs = ["npklibc", "musl", "glibc"]
# The CSV records zero in the byte column for the mixed-size trace.
cpu = min(os.sched_getaffinity(0))
os.sched_setaffinity(0, {cpu})
print(platform.release(), next(line for line in Path("/proc/cpuinfo").read_text().splitlines()
                               if line.startswith("model name")), "CPU", cpu)
print(subprocess.check_output(["gcc", "--version"], text=True).splitlines()[0])
for lib in libs:
    compile_c("research/bytes.c", root / lib, lib)
    compile_c("research/format.c", root / ("format-" + lib), lib)
    compile_c("research/unicode.c", root / ("unicode-" + lib), lib)
    compile_c("research/locales.c", root / ("locales-" + lib), lib)
    compile_c("research/advanced.c", root / ("advanced-" + lib), lib)
    compile_c("research/trans.c", root / ("trans-" + lib), lib)
    compile_c("research/floating.c", root / ("floating-" + lib), lib)
    compile_c("research/system.c", root / ("system-" + lib), lib)
    compile_c("research/streams.c", root / ("streams-" + lib), lib)
    print(lib, (root / lib).stat().st_size, "bytes")

samples = {}
for trial in range(8):  # first round warms everything up
    for lib in libs[trial % 3:] + libs[:trial % 3]:
        data = subprocess.check_output([root / ("unicode-" + lib)], timeout=30)
        if len(data) != 7 * 56:
            sys.exit(f"{lib} incomplete Unicode benchmark")
        if trial:
            for n, reps, *values in struct.iter_unpack("<7Q", data):
                operations = (("mbs-ascii", "wcs-ascii", "mbs-mixed", "wcs-mixed", "wcslen")
                              if n else ("mbrtowc", "wcrtomb", "iswalpha", "towlower", "wcwidth"))
                for operation, elapsed in zip(operations, values):
                    samples.setdefault((operation, n, 0, lib), []).append(elapsed / reps)
        data = subprocess.check_output([root / ("locales-" + lib)], timeout=30)
        reps, *timings = struct.unpack_from("<8Q", data)
        if trial:
            operations = ("setlocale-query", "localeconv", "nl_langinfo_l", "uselocale",
                          "MB_CUR_MAX", "strftime_l", "duplocale+free")
            for operation, elapsed in zip(operations, timings):
                samples.setdefault((operation, 0, 0, lib), []).append(elapsed / reps)
            for n, reps, compare, transform in struct.iter_unpack("<4Q", data[64:]):
                samples.setdefault(("strcoll_l", n, 0, lib), []).append(compare / reps)
                samples.setdefault(("strxfrm_l", n, 0, lib), []).append(transform / reps)
        data = subprocess.check_output([root / ("advanced-" + lib)], timeout=30)
        reps, *timings = struct.unpack("<21Q", data)
        if trial:
            operations = ("sinh cosh tanh asinh acosh atanh erf erfc tgamma lgamma fma remquo "
                          "cabs carg csqrt cexp clog cpow csin casinh").split()
            for operation, elapsed in zip(operations, timings):
                samples.setdefault((operation, 0, 0, lib), []).append(elapsed / reps)
        data = subprocess.check_output([root / ("trans-" + lib)], timeout=30)
        reps, *timings = struct.unpack("<12Q", data)
        if trial:
            for operation, elapsed in zip(("exp", "log", "pow", "cbrt", "hypot", "sin", "cos",
                                           "tan", "atan2", "asin", "sin-large"), timings):
                samples.setdefault((operation, 0, 0, lib), []).append(elapsed / reps)
        data = subprocess.check_output([root / ("floating-" + lib)], timeout=30)
        reps, *timings = struct.unpack("<7Q", data)
        if trial:
            for operation, elapsed in zip(("sqrt", "floor", "strtod", "strtod-exp",
                                           "snprintf-g", "sscanf-lf"), timings):
                samples.setdefault((operation, 0, 0, lib), []).append(elapsed / reps)
        data = subprocess.check_output([root / ("system-" + lib)], timeout=30)
        reps, *timings = struct.unpack("<5Q", data)
        if trial:
            for operation, elapsed in zip(("gmtime_r", "fnmatch", "clock_gettime", "getpid"), timings):
                samples.setdefault((operation, 0, 0, lib), []).append(elapsed / reps)
        data = subprocess.check_output([root / ("format-" + lib)], timeout=30)
        for n, reps, output, scan in struct.iter_unpack("<4Q", data):
            if trial:
                for operation, elapsed in (("snprintf", output), ("sscanf", scan)):
                    samples.setdefault((operation, n, 0, lib), []).append(elapsed / reps)
        data = subprocess.check_output([root / ("streams-" + lib)], timeout=30)
        for n, reps, output, read, line in struct.iter_unpack("<5Q", data):
            if trial:
                for operation, elapsed in (("fwrite", output), ("fread", read), ("getline", line)):
                    samples.setdefault((operation, n, 0, lib), []).append(elapsed / reps)
        data = subprocess.check_output([root / lib], timeout=30)
        for n, offset, reps, scan, copy, cycles, elapsed in struct.iter_unpack("<7Q", data):
            if trial:
                if not reps:
                    samples.setdefault(("mixed", n, offset, lib), []).append(elapsed / cycles)
                    continue
                samples.setdefault(("memcpy", n, offset, lib), []).append(copy / reps)
                if cycles:
                    samples.setdefault(("malloc+free", n, 0, lib), []).append(elapsed / cycles)
                if not offset:
                    samples.setdefault(("strlen", n, 0, lib), []).append(scan / reps)
    for n in (2047, 2048, 2049):
        elapsed = int(subprocess.check_output([root / "concat", "x" * (n - 1)], timeout=30))
        if trial:
            samples.setdefault(("concat", n, 0, "npkrt"), []).append(elapsed / 10000)

with (root / "samples.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(["operation", "bytes", "dst_offset", "library", "median_ns",
                     *[f"trial{i}_ns" for i in range(1, 8)]])
    for key, values in sorted(samples.items()):
        writer.writerow([*key, round(statistics.median(values), 3), *[round(v, 3) for v in values]])
print("Median ns per call. Raw samples in build/bench/samples.csv")
for op, n, off in sorted({key[:3] for key in samples}):
    labels = ["npkrt"] if op == "concat" else libs
    print(f"{op:7} {n:5} +{off}", " ".join(
        f"{lib} {statistics.median(samples[op, n, off, lib]):8.2f}" for lib in labels))
