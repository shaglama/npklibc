"""Bessel functions against MPFR, mostly next to their zeros."""
import csv
import functools
from pathlib import Path
import random
import struct
import subprocess
from cc import compile_c
from mpfr_oracle import lib, integer, word, ptr, encoded
from trans_oracle import ordinal

NAMES = "j0 j1 jn y0 y1 yn".split()
for name in NAMES:
    getattr(lib, "mpfr_"+name).argtypes = [ptr]+[word]*name.endswith("n")+[ptr, integer]
lib.mpfr_set_d.argtypes = [ptr, __import__("ctypes").c_double, integer]


class Target:
    """One MPFR value at binary64 precision and range."""
    def __init__(self):
        self.x, self.r = (word*4)(), (word*4)()
        for v in (self.x, self.r): lib.mpfr_init2(v, 53)

    def call(self, name, n, x, mode=0):
        lib.mpfr_set_d(self.x, x, 0)
        fn = getattr(lib, "mpfr_"+name)
        lib.mpfr_clear_flags()
        rc = fn(self.r, n, self.x, mode) if name.endswith("n") else fn(self.r, self.x, mode)
        lib.mpfr_subnormalize(self.r, rc, mode)
        error = lib.mpfr_overflow_p() or (lib.mpfr_underflow_p() and lib.mpfr_inexflag_p())
        return encoded(self.r, 53, 1023, 8), bool(error)


def bits(x): return struct.unpack("<q", struct.pack("<d", x))[0]
def real(n): return struct.unpack("<d", struct.pack("<q", n))[0]


def straddle(target, name, n, a, b):
    """The two adjacent doubles on either side of one sign change."""
    def negative(x): return target.call(name, n, x)[0][7] >= 128
    side = negative(a)
    if negative(b)==side: return ()
    lo, hi = bits(a), bits(b)
    while hi-lo>1:
        mid = (lo+hi)//2
        if negative(real(mid))==side: lo = mid
        else: hi = mid
    return real(lo), real(hi)


def points(target, count):
    rng = random.Random(8240)
    for second in (0, 1):
        letter = "jy"[second]
        for n in (0, 1, 2, 3, 7, 20, 41, 60):
            name = letter+(str(n) if n<2 else "n")
            # Every zero up to 80 or so, which covers the changes of method at
            # 1/4, 64 and x = n, then a few with much larger arguments.
            x, step = 0.5, 1.5
            stop = max(20, min(80, 24+count//4)) if n in (0, 1, 2, 41) else n+12
            while x<stop:
                for v in straddle(target, name, n, x, x+step): yield name, n, v
                x += step
            for e in (64, 100, 1000, 1e5, 2.0**31, 2.0**44):
                if e>n*n/20:
                    for v in straddle(target, name, n, e*1.01, e*1.01+3.2): yield name, n, v
            for v in (2.0**-1074, 2.0**-1022, 2.0**-537, 2.0**-60, 2.0**-27, 0.2499, 0.25, 0.2501,
                      1, 2, 63.999, 64, 64.001, 2.0**53, 1e22, 1.7e308, n, n+1, n*n/16, n*n/16+1,
                      *(6381956970095103*2.0**k for k in range(795, 800))):
                if v: yield name, n, v
            for _ in range(count):
                yield name, n, rng.uniform(0, 100)
                yield name, n, 2.0**rng.uniform(-40, 40)
        # Orders past the argument, up to the range limits, both parities.
        # MPFR needs seconds or gigabytes for some orders in the thousands.
        for n, x in ((30, 0.01), (100, 1), (101, 1.5), (150, 1), (170, 2), (300, 50), (333, 64), (400, 100),
                     (600, 500), (601, 601), (700, 701), (2147483647, 1e300)):
            yield letter+"n", n, x
            yield letter+"n", -n, x
            if not second: yield "jn", n, -x
        for _ in range(count):
            n = rng.randint(2, 300)
            yield letter+"n", n, n*2.0**rng.uniform(-3, 1)
        for v in (-0.5, -3, -70): 
            if not second: yield "j0", 0, v; yield "j1", 1, v; yield "jn", 5, v


@functools.lru_cache(maxsize=1)
def vectors(count):
    original = lib.mpfr_get_emin(), lib.mpfr_get_emax()
    target = Target()
    data, rows = bytearray(), []
    try:
        if lib.mpfr_set_emin(-1073) or lib.mpfr_set_emax(1024): raise ValueError("MPFR range")
        for name, n, x in dict.fromkeys(points(target, count)):
            for mode in range(4):
                expected, error = target.call(name, n, x, mode)
                data += bytes((NAMES.index(name), mode))+struct.pack("<id", n, x)
                rows.append((name, mode, n, x, expected, error))
    finally:
        lib.mpfr_set_emin(original[0])
        lib.mpfr_set_emax(original[1])
    return data, rows


def check(path, library, count=40):
    data, rows = vectors(count)
    p = subprocess.run([path], input=data, capture_output=True, timeout=60)
    if p.returncode or p.stderr:
        raise SystemExit(f"{path} exited {p.returncode}, stderr {p.stderr[:150]!r}")
    if len(p.stdout)!=9*len(rows): raise SystemExit(f"{path} wrong result length")
    worst, counts, ranges = {}, {}, 0
    for i, (name, mode, n, x, expected, error) in enumerate(rows):
        result = p.stdout[9*i:9*i+8]
        steps = 0
        if result!=expected:
            a, b = ordinal(result), ordinal(expected)
            steps = abs(a-b)
            if min(abs(a), abs(b))==0 or max(abs(a), abs(b))>=2047<<52 or (a<0)!=(b<0): steps = float("inf")
        if p.stdout[9*i+8]!=error:
            ranges += 1
            if library=="npklibc": raise SystemExit(f"{path} range error differs for {name} {mode} {n} {x.hex()}")
        key = name, ("nearest" if mode==0 else "directed")
        counts[key] = counts.get(key, 0)+1
        if key not in worst or worst[key][0]<steps: worst[key] = steps, mode, n, x.hex(), result.hex(), expected.hex()
    with Path(str(path)+(".csv" if count==40 else ".stress.csv")).open("w") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow("function rounding cases steps mode order operand actual_le expected_le".split())
        for key, row in worst.items(): w.writerow((*key, counts[key], *row))
    bad = [(k, v) for k, v in worst.items() if v[0]>1]
    print(f"{path} vs MPFR, {len(rows)} results, {len(bad)} groups above one step, {ranges} range differences", flush=True)
    if bad and library=="npklibc":
        for k, v in bad: print(*k, *v, flush=True)
        raise SystemExit(f"{path} outside MPFR bound")
    return worst


def exercise(root, suite=False):
    callers = [("npklibc", "npkcee")] if suite else [
        ("glibc", "gcc"), ("musl", "gcc"), ("npklibc", "gcc"), ("npklibc", "clang")]
    for library, cc in callers:
        path = root / f"bessel-{library}-{cc}"
        flags = ["-frounding-math"]
        if library=="npklibc": flags.append("-DCHECK_NPK")
        compile_c("tests/bessel.c", path, library, "O2" if suite else root.name, cc=cc, flags=flags)
        check(path, library)


if __name__ == "__main__":
    import sys
    if len(sys.argv)<2: raise SystemExit("usage: bessel.py path-to-bessel-npklibc [...]")
    for program in sys.argv[1:]:
        for key, row in check(program, "npklibc", 600).items(): print(*key, *row)
