"""Round the original text directly at each destination precision in MPFR 4."""
import ctypes as c
from functools import lru_cache
from random import Random
import subprocess

# LP64 MPFR 4 ABI. Keep MPFR on the Python side of the test boundary.
lib = c.CDLL("libmpfr.so.6")
ptr, word, integer = c.c_void_p, c.c_long, c.c_int
for name, signature in {
    "init2": (None, ptr, word), "clear": (None, ptr),
    "set_emin": (integer, word), "set_emax": (integer, word),
    "get_emin": (word,), "get_emax": (word,),
    "strtofr": (integer, ptr, c.c_char_p, ptr, integer, integer),
    "subnormalize": (integer, ptr, integer, integer),
    "get_str": (ptr, ptr, ptr, integer, c.c_size_t, ptr, integer),
    "inf_p": (integer, ptr), "zero_p": (integer, ptr),
    "signbit": (integer, ptr), "clear_flags": (None,),
    "overflow_p": (integer,), "underflow_p": (integer,), "inexflag_p": (integer,),
}.items():
    fn = getattr(lib, "mpfr_" + name)
    fn.restype, fn.argtypes = signature[0], signature[1:]

FORMATS = {"f": (24, 127, 4), "d": (53, 1023, 8), "l": (64, 16383, 10)}


def inputs(bits, bias):
    yield from ("0", "-0e-999999", "1e999999999999999999", "-1e-99999999999999999",
                "0x1.8p+2", "0.1", "-3.141592653589793238462643383279502884",
                "9007199254740993", "18446744073709551617", "1.25", "001.2300e+02")
    for sign in ("", "-"):
        for e in (-bias-bits, 1-bias-bits, 2-bias-bits, -bias, 1-bias, -1, 0, bias-1, bias):
            for frac in ("0", "8", "fffffff", "ffffffffffffffffffff"):
                yield f"{sign}0x1.{frac}p{e}"
        # Probe both decisions between the largest subnormal and the
        # smallest normal. Rounding can restore a normal exponent.
        for k in (0, 1, 15, 16, 17, 31):
            value = ((1 << bits) - 1) * 32 + k
            yield f"{sign}0x{value:x}p{1-bias-bits-5}"
        # Exact decimal halfway point above 1 and a digit on each side of it.
        tie = (10**bits + 5**bits)*100
        for delta in (-1, 0, 1):
            digits = str(tie+delta)
            yield sign + digits[0] + "." + digits[1:]
        # Include the actual decimal midpoint between zero and the
        # smallest subnormal, even for the over 11,000-digit extended case.
        k = bias + bits - 1
        from decimal import Decimal
        for delta in (-1, 0, 1):
            yield sign + str(Decimal(5**k + delta)) + "e-" + str(k)
        yield sign + "1." + str(5**bits).zfill(bits) + "0"*13000 + "1"
        yield sign + "1" + "0"*20000 + "e-20000"
        yield sign + "0." + "0"*20000 + "1e20001"
    random = Random(502 + bits)
    for i in range(150):
        n = random.choice((1, 6, 17, 21, 64, 257))
        digits = str(random.randrange(10**(n-1), 10**n))
        power = random.randint(-bias*31//100, bias*31//100)
        yield ("-" if i%2 else "") + digits + "e" + str(power-n)


def encoded(x, bits, bias, size):
    sign = bool(lib.mpfr_signbit(x))
    if lib.mpfr_zero_p(x):
        field, mant = 0, 0
    elif lib.mpfr_inf_p(x):
        field, mant = 2*bias+1, 1 << (bits-1)
    else:
        exp = word()
        digits = c.create_string_buffer(80)
        lib.mpfr_get_str(digits, c.byref(exp), 2, bits, x, 0)
        mant = abs(int(digits.value, 2))
        field = exp.value - 1 + bias
        if field <= 0:
            mant >>= 1-field
            field = 0
    stored = bits if size==10 else bits-1
    raw = sign << (8*size-1) | field << stored | (mant & ((1<<stored)-1))
    return raw.to_bytes(size, "little")


@lru_cache(maxsize=1)
def vectors(generate=inputs):
    original = lib.mpfr_get_emin(), lib.mpfr_get_emax()
    rows = []
    for kind, (bits, bias, size) in FORMATS.items():
        x = (word*4)()
        lib.mpfr_init2(x, bits)
        try:
            if lib.mpfr_set_emin(3-bias-bits) or lib.mpfr_set_emax(bias+1):
                raise RuntimeError("MPFR exponent range unavailable")
            for s in generate(bits,bias):
                for mode in range(4):
                    lib.mpfr_clear_flags()
                    end = c.c_char_p()
                    encoded_text = s.encode()
                    rc = lib.mpfr_strtofr(x, encoded_text, c.byref(end), 0, mode)
                    if end.value:
                        raise ValueError(s[:80])
                    lib.mpfr_subnormalize(x, rc, mode)
                    error = lib.mpfr_overflow_p() or (lib.mpfr_underflow_p() and lib.mpfr_inexflag_p())
                    rows.append((f"{mode}{kind}{s}!\n".encode(), encoded(x,bits,bias,size), bool(error)))
        finally:
            lib.mpfr_clear(x)
            lib.mpfr_set_emin(original[0])
            lib.mpfr_set_emax(original[1])
    return rows


def check(path, library, generate=inputs):
    rows = vectors(generate)
    p = subprocess.run([path], input=b"".join(r[0] for r in rows), capture_output=True, timeout=60)
    if p.returncode or p.stderr:
        raise SystemExit(f"{path} input check exited {p.returncode}, stderr {p.stderr[:120]!r}")
    offset = different = ranges = 0
    for text, expected, error in rows:
        stop = offset+len(expected)
        actual = p.stdout[offset:stop]
        if stop >= len(p.stdout):
            raise SystemExit(f"{path} incomplete conversion transcript")
        different += actual != expected
        ranges += p.stdout[stop] != error
        if library=="npklibc" and (different or ranges):
            raise SystemExit(f"{path} disagrees with MPFR on {text[:90]!r} "
                             f"got {actual.hex()}/{p.stdout[stop]}, expected {expected.hex()}/{int(error)}")
        offset = stop+1
    if offset != len(p.stdout):
        raise SystemExit(f"{path} trailing bytes")
    print(f"{path} vs MPFR, {len(rows)} conversions, {different} value differences, "
          f"{ranges} range differences", flush=True)


def stress(bits, bias):
    """Longer, deterministic local sweep, including distant exponents."""
    random = Random(bits)
    for _ in range(1800):
        places = random.choice((1, 2, 6, 7, 15, 16, 17, 20, 35, 80, 120, 320, 810))
        e = random.choice((0, random.randint(-bias*31//100, bias*31//100),
                           random.randint(-36, 36)))
        sign = random.choice(("", "-"))
        digits = str(random.randrange(10**(places-1), 10**places))
        yield sign + digits + "e" + str(e-places)
    for k in range(1, 5):
        for e in (1-bias, -bias, bias, -1):
            for digit in "07f":
                yield "0x1." + "f"*(bits//4+k) + digit + "p" + str(e)
    for n in (0, 1, 2, 3):
        for sign in ("", "-"):
            yield sign + "0x" + format((1<<bits)-n, "x") + "p" + str(1-bias-bits)


if __name__ == "__main__":
    import sys
    if len(sys.argv) != 2:
        raise SystemExit("usage: mpfr_oracle.py path-to-npklibc-real_input")
    check(sys.argv[1], "npklibc", stress)
