"""Run the same floating callers against independent static archives."""
import subprocess
import mpfr_oracle

from cc import compile_c


def exercise(root, suite=False):
    callers = [("npklibc", "npkcee")] if suite else [
        ("glibc", "gcc"), ("musl", "gcc"), ("npklibc", "gcc"), ("npklibc", "clang")]
    for name in ("environment", "elementary", "real_input"):
        for library, cc in callers:
            path = root / f"{name}-{library}-{cc}"
            compile_c(f"tests/{name}.c", path, library, "O2" if suite else root.name,
                      cc=cc, flags=["-frounding-math"])
            if name == "real_input":
                mpfr_oracle.check(path, library)
                continue
            result = subprocess.run([path], capture_output=True, timeout=15)
            if result.returncode or result.stderr or result.stdout:
                raise SystemExit(f"{path} exited {result.returncode}, stderr {result.stderr[:150]!r}")
        print(f"{root} {name} passed", flush=True)
