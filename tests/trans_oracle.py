"""Measure distances between target-format values, never through a host double."""
import csv
import functools
import random
import subprocess
from pathlib import Path

from mpfr_oracle import c, lib, ptr, integer, word, FORMATS, encoded
from cc import compile_c

NAMES = "exp exp2 expm1 log log2 log10 log1p pow cbrt hypot sin cos tan asin acos atan atan2".split()
PAIR = {"pow", "hypot", "atan2"}
lib.mpfr_set_str.argtypes = [ptr, c.c_char_p, integer, integer]
for name in NAMES:
    getattr(lib, "mpfr_"+name).argtypes = [ptr, ptr] + [ptr]*(name in PAIR) + [integer]


def pack(k, bits, size):
    """Signed ordinal k. Skip the explicit integer bit in the x87 numbering."""
    mag = abs(k)
    if size == 10 and mag >= 1 << 63:
        mag = ((mag >> 63) << 64) | (1 << 63) | (mag & ((1 << 63)-1))
    return (mag | ((k < 0) << (8*size-1))).to_bytes(size, "little")


def ordinal(b):
    n = int.from_bytes(b, "little", signed=True)
    mag = n & ((1 << (8*len(b)-1))-1)
    if len(b) == 10:
        if bool(mag >> 64) != bool(mag & (1 << 63)):
            raise ValueError("noncanonical x87 result " + b.hex())
        mag = ((mag >> 64) << 63) | (mag & ((1 << 63)-1))
    return -mag if n < 0 else mag


def literal(k, bits, bias):
    e, m = divmod(abs(k), 1 << (bits-1))
    if e:
        m += 1 << (bits-1)
    return ("-" if k < 0 else "") + f"0x{m:x}p{max(e,1)-bias-bits+1}"


def cases(bits, bias, count):
    rng = random.Random(504+bits)
    unit = 1 << (bits-1)
    one, biggest = bias*unit, (2*bias+1)*unit-1

    def num(n):
        if n == 0:
            return 0
        d, q = abs(n).as_integer_ratio()
        e = d.bit_length()-q.bit_length()
        return (1 if n > 0 else -1)*((bias+e-1)*unit + (d*unit >> (d.bit_length()-1)))

    edge = [1, 2, unit-1, unit, unit+1, one-unit, one-1, one, one+1,
            one+unit, biggest-1, biggest]
    # pi/2 rounded down at a 64-bit significand.
    halfpi = one-unit+(0xc90fdaa22168c234 >> (64-bits))
    for name in NAMES:
        samples = set()
        def add(a, b=0):
            if abs(a)<=biggest and abs(b)<=biggest:
                samples.add((a,b))

        for k in edge + [num(i) for i in (0.125,0.75,1.25,3,10,80)]:
            for sign in (1,-1):
                x = sign*k
                if name in ("log","log2","log10") and x<0: continue
                if name=="log1p" and x<=-one: continue
                if name in ("asin","acos") and k>one: continue
                if name=="pow":
                    for b in (0.5,1,2,3,-1,-2,0.125):
                        if x>=0 or int(b)==b: add(x,num(b))
                elif name in PAIR:
                    for y in (k, -k, one, -one, 1, biggest): add(x,y)
                else:
                    add(x)
        if name in ("exp","expm1","exp2"):
            for e in (-bias-bits, 1-bias-bits, 2-bias-bits, 1-bias, -1, 1, bias, bias+1):
                v = num(e if name=="exp2" else e*0.6931471805599453)
                for i in (-2,-1,0,1,2): add(v+i)
            # Normal results whose correction terms can be subnormal.
            for _ in range(24): add(num(-rng.uniform(0.94,1)*bias*(1 if name=="exp2" else 0.6931471805599453)))
        if name in ("sin","cos","tan"):
            for j in (0,1,2,12,bits,bias//2,bias):
                for i in range(-4,5):
                    add(halfpi+j*unit+i)
                    add(-(halfpi+j*unit+i))
        if name in ("asin","acos"):
            # The linear term of acos matters far below the point where
            # asin(x) rounds to x. Next to 1 the result is a small root.
            for e in range(25,66):
                for m in (0,unit//3,unit-1,rng.randrange(unit)):
                    for sign in (1,-1): add(sign*(one-e*unit+m))
            for k in (*range(1,40),*(rng.randrange(1<<j,2<<j) for j in range(5,bits-1))):
                add(one-k)
                add(k-one)
        if name=="hypot":
            # Exact lengths, whole and subnormal, stay exact in every mode.
            for a,b in ((5,12),(8,15),(7,24),(20,21),(9,40)):
                for e in (0,1,-9,bias-7):
                    add(num(a)+e*unit,num(b)+e*unit)
                for k in (1,3,2**9): add(k*a,k*b)
            for _ in range(24):
                m,n = rng.randrange(2,1<<(bits//2-1)),rng.randrange(1,1<<(bits//2-1))
                if m!=n: add(num(abs(m*m-n*n)),num(2*m*n))
        if name=="atan2":
            # A small vertical coordinate still moves the angle away
            # from pi on the negative horizontal axis.
            for k in (34,35,36,38,60,64,65,100,101):
                for s in (-1,1):
                    add(s*(one-k*unit),-one)
                    add(s*(one-k*unit),one)
            if bits==53:
                add(num(float.fromhex("0x1665c68bc7ddf7p-848")),
                    -num(float.fromhex("0x1caa44ee6e02b7p-810")))
        if name=="pow":
            for a in (one-1, one+1, one-unit, one+unit):
                for e in (bits-1,bits,bits+10):
                    add(a,one+e*unit)
                    add(a,-one-e*unit)
                for k in (1-bias-bits, 2-bias-bits, bias, bias+1):
                    add(a,num(k))
            # Large powers of a base near 1, and the limits on y.
            for e in range(3,31):
                a = num(1+rng.uniform(-1,1)*min(0.5,90/2**e))
                for y in (2.0**e,-2.0**e*rng.uniform(1,2)): add(a,num(y))
                add(a,num(2.0**e)-1)
            for x,y in ((3,20),(1.5,11),(7,-9)): add(num(x),num(y))
        if name in ("sin","cos","tan") and bits<64:
            # Close to multiples of pi/2, and across the short reduction.
            for j in range(count):
                add(num(rng.randrange(1,1<<20)*1.5707963267948966)*(-1)**j)
                add(num(rng.uniform(-2.0**20,2.0**20)))
        if bits==53:
            # Either side of the short kernels and grid cell edges.
            bounds = {"exp":[2.0**-45,700], "exp2":[2.0**-45,700],
                      "log":[0.75,1.5,2.0,2.0**-1022],
                      "sin":[2.0**-25,0.7853981633974483,2.0**20],
                      "cos":[2.0**-25,0.7853981633974483,2.0**20],
                      "tan":[2.0**-25,0.7853981633974483,2.0**20],
                      "log2":[0.75,1.5,2.0**-1022,2.0**1023], "log10":[0.75,1.5,1e22],
                      "log1p":[2.0**-54,2.0**-8,0.5,1,2.0**53,2.0**960],
                      "expm1":[2.0**-54,0.6931471805599453/256,1,37,100,700],
                      "asin":[0.0625,0.875], "acos":[0.875], "atan":[0.0625,16,2.0**-100], "cbrt":[0.5,2,4,8]}
            # Two-step errors of the earlier kernels, next to zero or pi/4.
            for a,b in {"asin":[("0x1.1c2224f8c7p-7","0")], "atan":[("0x1.0573a0c720d7dp-7","0")],
                        "tan":[("0x1.8f740f47a004ep-1","0")], "atan2":[("0x1.1a132adcf4fdap-7","0x1.fffd35362b94ep-1")]}.get(name,[]):
                add(num(float.fromhex(a)),num(float.fromhex(b)))
            for a in bounds.get(name,[]):
                for j in (-1,0,1):
                    add(num(a)+j)
                    if name not in ("log","log2","log10") and (name!="log1p" or a<1): add(-num(a)+j)
            for j in range(count):
                a = rng.uniform(-0.785,0.785)
                if name in ("exp","exp2"):
                    add(num(a*880))
                elif name=="expm1":
                    add(num(a*880))
                    add(num(a/64))
                elif name in ("sin","cos","tan","asin","acos","atan"):
                    add(num(a))
                    add(num(a/32))
                elif name in ("pow","atan2","hypot"):
                    add(num(1+a),num(rng.uniform(-8,8)))
                elif name in ("log","log2","log10","cbrt"):
                    add(num(1+a))
                elif name=="log1p":
                    add(num(a))
                    add(num(a/64))
        for j in range(count):
            x = rng.randint(1,biggest)
            if j%2: x = rng.randint(one-6*unit,one+3*unit)
            y = rng.randint(1,biggest)
            if name in ("asin","acos"): x = rng.randint(one-5*unit,one)
            if name=="pow":
                if j%3: y = rng.randint(one-3*unit,one+6*unit)
                if j%4==0: x = one+rng.randint(-128,128)
            elif name not in ("log","log2","log10") and (name!="log1p" or x<one):
                if rng.randrange(2): x = -x
            add(x, (y if j%3 else -y) if name in PAIR else 0)
        for x,y in sorted(samples):
            yield name,x,y


@functools.lru_cache(maxsize=1)
def vectors(count):
    rows, data = [], bytearray()
    original = lib.mpfr_get_emin(), lib.mpfr_get_emax()
    for kind,(bits,bias,size) in FORMATS.items():
        a,b,z = [(word*4)() for _ in range(3)]
        for v in (a,b,z): lib.mpfr_init2(v,bits)
        try:
            if lib.mpfr_set_emin(3-bias-bits) or lib.mpfr_set_emax(bias+1):
                raise ValueError("MPFR exponent range unavailable")
            for name,x,y in cases(bits,bias,count):
                args = []
                for v,k in [(a,x),(b,y)][:1+(name in PAIR)]:
                    s = literal(k,bits,bias)
                    if lib.mpfr_set_str(v,s.encode(),0,0):
                        raise ValueError(s)
                    args.append(s)
                fn = getattr(lib,"mpfr_"+name)
                xy = pack(x,bits,size).ljust(10,b"\0") + pack(y,bits,size).ljust(10,b"\0")
                for mode in range(4):
                    rc = fn(z,a,b,mode) if name in PAIR else fn(z,a,mode)
                    lib.mpfr_subnormalize(z,rc,mode)
                    expected = encoded(z,bits,bias,size)
                    data += bytes((NAMES.index(name),size,mode)) + xy
                    rows.append((name,kind,mode," ".join(args),expected))
        finally:
            for v in (a,b,z): lib.mpfr_clear(v)
            lib.mpfr_set_emin(original[0])
            lib.mpfr_set_emax(original[1])
    return data,rows


def check(path, library, count=64):
    data,rows = vectors(count)
    p = subprocess.run([path],input=data,capture_output=True,timeout=60)
    if p.returncode or p.stderr:
        raise SystemExit(f"{path} exited {p.returncode}, stderr {p.stderr[:150]!r}")
    pos, worst, counts = 0, {}, {}
    for name,kind,mode,args,expected in rows:
        stop = pos+len(expected)
        result = p.stdout[pos:stop]
        pos = stop
        if len(result)!=len(expected): raise SystemExit(f"{path} incomplete results")
        bits,bias,size = FORMATS[kind]
        limit = (2*bias+1) << (bits-1)
        actual, target = ordinal(result), ordinal(expected)
        distance = abs(actual-target)
        if result!=expected and (max(abs(actual),abs(target))>=limit or
                                 min(abs(actual),abs(target))==0 or (actual<0)!=(target<0)):
            distance = float("inf")
        key = name,kind,("nearest" if mode==0 else "directed")
        counts[key] = counts.get(key,0)+1
        if key not in worst or worst[key][0]<distance:
            worst[key] = distance,mode,args,result.hex(),expected.hex()
    if pos!=len(p.stdout): raise SystemExit(f"{path} trailing results")
    suffix = ".csv" if count==64 else ".stress.csv"
    with Path(str(path)+suffix).open("w") as f:
        w = csv.writer(f,lineterminator="\n")
        w.writerow("function type rounding cases steps mode operands actual_le expected_le".split())
        for k,r in worst.items():
            steps = "class" if r[0] == float("inf") else r[0]
            w.writerow((*k,counts[k],steps,*r[1:]))
    # Lengths are correctly rounded except by the short binary64 kernel.
    bad = [(k,v) for k,v in worst.items()
           if v[0]>(k[0]!="hypot" or k[1:]==("d","nearest") or library!="npklibc")]
    print(f"{path} vs MPFR, {len(rows)} results, {len(bad)} groups outside bounds",flush=True)
    if library=="npklibc" and bad:
        for k,v in bad[:12]: print(*k,*v,flush=True)
        raise SystemExit(f"{path} outside MPFR bound")


def exercise(root, suite=False):
    callers = [("npklibc","npkcee")] if suite else [
        ("glibc","gcc"),("musl","gcc"),("npklibc","gcc"),("npklibc","clang")]
    for libname,cc in callers:
        path = root / f"trans-{libname}-{cc}"
        flags = ["-frounding-math"]
        if libname=="npklibc": flags.append("-DCHECK_NPK")
        compile_c("tests/trans.c",path,libname,"O2" if suite else root.name,cc=cc,flags=flags)
        check(path,libname)
        demo = root / f"polar-{libname}-{cc}"
        compile_c("examples/polar.c",demo,libname,"O2" if suite else root.name,cc=cc)
        for args, status, text in [
            (["3","4"],0,b"radius 5  angle 53.130102 degrees"),
            (["-3","-4"],0,b"radius 5  angle -126.8699 degrees"),
            (["1e300","1e300"],0,b"radius 1.4142136e+300  angle 45 degrees"),
            (["-1","-0"],0,b"radius 1  angle -180 degrees"),
            ([],2,b"usage: polar x y"),
            (["-0","0"],1,b"expected a finite nonzero point"),
            (["1","nan"],1,b"expected a finite nonzero point"),
            (["2x","4"],1,b"expected a finite nonzero point"),
            (["1.7e308","1.7e308"],1,b"radius out of range"),
        ]:
            p = subprocess.run([demo,*args],capture_output=True,timeout=10)
            output = text+b"\n"
            wanted = (status,b"",output) if status else (0,output,b"")
            if (p.returncode,p.stdout,p.stderr)!=wanted:
                raise SystemExit(f"{demo} wrong polar result for {args}: {p!r}")


if __name__ == "__main__":
    import sys
    if len(sys.argv) < 2:
        raise SystemExit("usage: trans_oracle.py path-to-trans-npklibc [...]")
    for program in sys.argv[1:]:
        check(program,"npklibc",3200)
