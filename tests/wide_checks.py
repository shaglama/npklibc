"""Differential wide character and multibyte tests on independently linked callers."""
from pathlib import Path
import struct
import subprocess

from cc import compile_c


def exercise(root, suite=False):
    level = "O2" if suite else root.name
    compilers = ["npkcee"] if suite else ["gcc", "clang"]
    for name, size in [("multibyte", 1074), ("wide", 360), ("wide_io", 27),
                       ("wide_numbers", 650), ("wide_format", 19817)]:
        expected = None
        for lib, cc in [("glibc", "gcc"), ("musl", "gcc")] + [("npklibc", c) for c in compilers]:
            path = root / f"{name}-{lib}-{cc}"
            flags = ["-DNPKLIBC"] if lib == "npklibc" else []
            # Static glibc 2.43 leaves the weak wide allocator unresolved
            # for a standalone caller using tmpfile and fputwc.
            if lib == "glibc" and name in ("wide_io", "wide_format"):
                flags.append("-Wl,-u,_IO_wfile_doallocate")
            compile_c(f"tests/{name}.c", path, lib, level, cc=cc, flags=flags)
            proc = subprocess.run([path], capture_output=True, timeout=60)
            if proc.returncode or proc.stderr:
                raise SystemExit(f"{path} exited {proc.returncode}, stderr {proc.stderr!r}")
            data = proc.stdout
            path.with_suffix(".trace").write_bytes(data)
            if len(data) != size:
                raise SystemExit(f"{path} wrong transcript length {len(data)}, expected {size}")
            if expected is None:
                expected = data
            if data != expected:
                offset = next(i for i, (a, b) in enumerate(zip(data, expected)) if a != b)
                raise SystemExit(f"{path} disagrees with glibc at byte {offset}")
        print(f"{root} {name} matched {size} bytes across three libraries", flush=True)

    # Check the compiled trie and ABI against an independent expansion
    # of the pinned ranges. Native versions have different Unicode data.
    expected = bytearray(struct.pack("<4i", 0, -1, 0, 0) * 0x110000)
    for line in Path("data/unicode-17.txt").read_text().splitlines():
        if line.startswith("#"):
            continue
        a, b, flags, width, lower, upper = line.split()
        start, end = int(a, 16), int(b, 16) + 1
        row = struct.pack("<4i", int(flags, 16), int(width), int(lower), int(upper))
        expected[16*start:16*end] = row * (end - start)
    for lib, cc in [("glibc", "gcc"), ("musl", "gcc")] + [("npklibc", c) for c in compilers]:
        path = root / f"properties-{lib}-{cc}"
        compile_c("tests/properties.c", path, lib, level, cc=cc)
        data = subprocess.check_output([path], timeout=60)
        if len(data) != len(expected):
            raise SystemExit(f"{path} incomplete Unicode property scan")
        if lib == "npklibc" and data != expected:
            i = next(i for i, (a, b) in enumerate(zip(data, expected)) if a != b) // 16
            raise SystemExit(f"{path} Unicode property mismatch at U+{i:04X}")
        count = 0 if data == expected else sum(data[i:i+16] != expected[i:i+16]
                                                for i in range(0, len(data), 16))
        print(f"{path} {count} of 1114112 code points differ from the pinned rows", flush=True)

    for cc in compilers:
        demo = root / f"utf8-{cc}"
        compile_c("examples/utf8.c", demo, "npklibc", level, cc=cc)
        for data, status, out, error in [
            (b"", 0, b"0 bytes, 0 scalars, 0 letters, 0 cells\n", b""),
            ("Aé中🌍".encode(), 0, b"10 bytes, 4 scalars, 3 letters, 6 cells\n", b""),
            (b"a\x00e\xcc\x81\n", 0, b"6 bytes, 5 scalars, 2 letters, 2 cells\n", b""),
            (b"a"*2047 + "🌍".encode(), 0, b"2051 bytes, 2048 scalars, 2047 letters, 2049 cells\n", b""),
            (b"a"*2047 + b"\xe2\x82", 1, b"", b"incomplete UTF-8\n"),
            (b"a"*2047 + b"\xed\xa0\x80", 1, b"", b"invalid UTF-8\n"),
            (b"\xc0\x80", 1, b"", b"invalid UTF-8\n"),
        ]:
            proc = subprocess.run([demo], input=data, capture_output=True, timeout=10)
            if (proc.returncode, proc.stdout, proc.stderr) != (status, out, error):
                raise SystemExit(f"{demo} wrong result for {len(data)} bytes ending in {data[-4:]!r}")
        print(f"{demo} split input and diagnostics passed", flush=True)

        demo = root / f"temperatures-{cc}"
        compile_c("examples/temperatures.c", demo, "npklibc", level, cc=cc)
        for data, status, out, error in [
            ("18.5 Montréal\n-2　東京".encode(), 0, "Montréal  18.5 °C\n東京  -2.0 °C\n".encode(), b""),
            (b"1 Paris\n2 \xed\xa0\x80", 1, "Paris  1.0 °C\n".encode(), b"input error on line 2\n"),
            (b"2 \xe2\x82", 1, b"", b"input error on line 1\n"),
            (b"inf Paris", 1, b"", b"invalid temperature on line 1\n"),
            (b"2 \t\n", 1, b"", b"missing name on line 1\n"),
            (b"2 A\x00B", 1, b"", b"invalid record on line 1\n"),
            (b"2 "+b"a"*126, 1, b"", b"invalid record on line 1\n"),
        ]:
            proc = subprocess.run([demo], input=data, capture_output=True, timeout=10)
            if (proc.returncode, proc.stdout, proc.stderr) != (status, out, error):
                raise SystemExit(f"{demo} wrong temperature result for {data!r}")
        print(f"{demo} wide records and diagnostics passed", flush=True)
