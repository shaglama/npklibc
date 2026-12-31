"""Differential wide character and multibyte tests on independently linked callers."""
from pathlib import Path
import subprocess

from cc import compile_c


def exercise(root, suite=False):
    level = "O2" if suite else root.name
    compilers = ["npkcee"] if suite else ["gcc", "clang"]
    for name, size in [("multibyte", 1074)]:
        expected = None
        for lib, cc in [("glibc", "gcc"), ("musl", "gcc")] + [("npklibc", c) for c in compilers]:
            path = root / f"{name}-{lib}-{cc}"
            flags = ["-DNPKLIBC"] if lib == "npklibc" else []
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
