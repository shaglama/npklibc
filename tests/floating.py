"""Run the same floating callers against independent static archives."""
import subprocess
import mpfr_oracle

from cc import compile_c


def exercise(root, suite=False):
    callers = [("glibc", "gcc"), ("npklibc", "npkcee")] if suite else [
        ("glibc", "gcc"), ("musl", "gcc"), ("npklibc", "gcc"), ("npklibc", "clang")]
    for library, cc in callers:
        path = root / f"neighbors-{library}-{cc}"
        compile_c("examples/neighbors.c", path, library, "O2" if suite else root.name, cc=cc)
        p = subprocess.run([path,"0.1"], capture_output=True, timeout=10)
        if p.returncode or p.stderr or p.stdout != (
            b"below  0.099999999999999992  0x1.9999999999999p-4\n"
            b"value  0.10000000000000001  0x1.999999999999ap-4\n"
            b"above  0.10000000000000002  0x1.999999999999bp-4\n"
        ):
            raise SystemExit(f"{path} incorrect neighbors {p.stdout!r}")
        for invalid in ("1.2junk", "inf", "1e9999", ""):
            p = subprocess.run([path, invalid], capture_output=True, timeout=10)
            if p.returncode != 1 or p.stdout or p.stderr != b"expected a finite number in range\n":
                raise SystemExit(f"{path} failed to reject {invalid!r}")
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
