"""Run the same floating callers against independent static archives."""
import subprocess
import mpfr_oracle

from cc import compile_c


def exercise(root, suite=False):
    callers = [("glibc", "gcc"), ("npklibc", "npkcee")] if suite else [
        ("glibc", "gcc"), ("musl", "gcc"), ("npklibc", "gcc"), ("npklibc", "clang")]
    for name in ("environment", "elementary", "real_input", "real_io", "real_roundtrip"):
        reference = None
        for library, cc in callers:
            path = root / f"{name}-{library}-{cc}"
            compile_c(f"tests/{name}.c", path, library, "O2" if suite else root.name,
                      cc=cc, flags=["-frounding-math"])
            if name == "real_input":
                mpfr_oracle.check(path, library)
                continue
            result = subprocess.run([path], capture_output=True, timeout=15)
            if result.returncode or result.stderr:
                raise SystemExit(f"{path} exited {result.returncode}, stderr {result.stderr[:150]!r}")
            expected = {"real_io": 7972, "real_roundtrip": 269098}.get(name, 0)
            if len(result.stdout) != expected:
                raise SystemExit(f"{path} unexpected transcript length {len(result.stdout)}")
            if reference is None:
                reference = result.stdout
            if reference != result.stdout:
                where = next(i for i, pair in enumerate(zip(reference, result.stdout))
                             if pair[0] != pair[1])
                raise SystemExit(f"{path} differs from glibc at output byte {where}")
        print(f"{root} {name} passed", flush=True)
