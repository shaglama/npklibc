"""Independent MPFR and MPC checks for the remaining real and complex functions."""
import csv
import functools
from pathlib import Path
import random
import subprocess
from cc import compile_c
from mpfr_oracle import c, lib, integer, word, ptr, FORMATS, encoded
from trans_oracle import pack, literal, ordinal

REAL = "sinh cosh tanh asinh acosh atanh erf erfc tgamma lgamma fma remquo".split()
COMPLEX = "cabs carg creal cimag conj cproj csqrt cexp clog cpow csin ccos ctan csinh ccosh ctanh casin cacos catan casinh cacosh catanh".split()
mpc = c.CDLL("libmpc.so.3")
Float = word*4
Pair = Float*2
lib.mpfr_set.argtypes = [ptr,ptr,integer]
lib.mpfr_zero_p.argtypes = [ptr]
lib.mpfr_set_zero.argtypes = [ptr,integer]
lib.mpfr_nan_p.argtypes = [ptr]
mpc.mpc_init2.argtypes = [ptr,word]
mpc.mpc_clear.argtypes = [ptr]
for name in REAL:
    count = {"lgamma":3,"fma":4,"remquo":4}.get(name,2)
    getattr(lib,"mpfr_"+("gamma" if name=="tgamma" else name)).argtypes = [ptr]*count+[integer]
for name in COMPLEX:
    if name!="cproj":
        getattr(mpc,"mpc_"+(name if name=="conj" else name[1:])).argtypes = [ptr]*(3 if name=="cpow" else 2)+[integer]


def zeros(p,bias):
    size = {24:4,53:8,64:10}[p]
    x,r,sign = Float(),Float(),integer()
    for v in (x,r): lib.mpfr_init2(v,p)
    def below(k):
        lib.mpfr_set_str(x,literal(-k,p,bias).encode(),0,0)
        lib.mpfr_lgamma(r,c.byref(sign),x,0)
        return encoded(r,p,bias,size)[-1]>=128
    def place(n):
        e = n.bit_length()-1
        return (bias+e-1)*(1<<(p-1)) + (n<<(p-1-e))
    for n in range(2,34):
        mid = (place(n)+place(n+1))//2
        for side in (place(n)+1,place(n+1)-1):
            if below(side): continue
            inner,outer = mid,side
            while abs(inner-outer)>1:
                k = (inner+outer)//2
                if below(k): inner = k
                else: outer = k
            yield min(inner,outer)
    for v in (x,r): lib.mpfr_clear(v)


def points(p,bias,count):
    # Signed ordinals except for "-0", kept distinct on the cuts.
    unit = 1 << (p-1)
    one, end = bias*unit, (2*bias+1)*unit-1
    rng = random.Random(505+p)
    def num(x):
        if not x: return 0
        n,d = abs(x).as_integer_ratio()
        k = n.bit_length()-1
        return (1 if x>0 else -1)*((bias+k-d.bit_length())*unit+((n*unit)>>k))
    for name in REAL:
        if name=="fma":
            for a,b,d in [(one+1,one-2,-one),(end,one+unit,-end),(1,one-unit,1),
                          (one,one,-one),(end,end,1),(1,1,-1),(one,one,1),
                          (unit,one-1,-unit),(end,one-1,-end)]:
                yield name,(a,b,d)
            for j in range(count*3):
                a,b = rng.randint(1,end),rng.randint(1,end)
                e = max(1,min(end,(a//unit+b//unit-bias)*unit+rng.randrange(unit)))
                yield name,(a,b,-e if j%2 else e)
            continue
        if name=="remquo":
            # Guarantee each low-bit pattern, signs, both parities of
            # a halfway quotient and wraparound at the retained bits.
            for q in (*range(1,9),127,128,129):
                for offset in (-0.5,0,0.25,0.5):
                    a = num(2*(q+offset))
                    for sa,sb in ((1,1),(-1,1),(1,-1),(-1,-1)):
                        yield name,(sa*a,sb*(one+unit))
            for j in range(count+12):
                a,b = rng.randint(1,end),rng.randint(1,end)
                yield name,(-a if j%2 else a, -b if j%3 else b)
            continue
        values = {1,2,unit-1,unit,unit+1,one-unit,one-1,one,one+1,one+unit-1,
                  one+unit,one+unit+1,end-1,end}
        for x in (0.125,0.375,0.875,1.25,1.5,2,2.5,3,4,6,8,10,12,16,20,27,
                  32,64,88,100,106,171,172,709,710,711,1755,1756,11356,11357):
            values.update(num(x)+i for i in (-1,0,1))
        if p==53:
            # Two-step errors where a table kernel cancels: the last cells
            # of lgamma before the zero at 1, the first of erf and atanh.
            values.update(num(float.fromhex(v)) for v in {
                "lgamma":("0x1ff2b6590d7db3p-53","0x1.ef52c04fcb71p-1","0x1.e9ca1a9a8da55p-1"),
                "atanh":("0x1.816865269e202p-4","0x1.800d18ce6b2a1p-4"),
                "erf":("0x1.7ea7fcebb6ab1p-4","0x1.7d5cf3bb6958dp-4")}.get(name,()))
            # Limits of the paired kernels, and points between them.
            for x in (2.0**-54,2.0**-8,0.25,0.90625,24,40,300,700,2.0**52,2.0**100):
                values.update(num(x)+i for i in (-1,0,1))
            for _ in range(count):
                values.add(num(rng.uniform(0,10)))
                values.add(num(2**rng.uniform(-12,9)))
        if p==53:
            # Endpoints and adjacent doubles on either side of each
            # 1/16 table cell, including interval guards.
            for i in range(2,33):
                t = num(i/32 + int(name=="acosh"))
                values.update([t-1,t,t+1])
            if count>40:
                for _ in range(count):
                    values.add(rng.randint(num(1.25),num(2)) if name=="acosh"
                               else rng.randint(num(0.0625),num(1)))
        if name=="lgamma":
            # Both arguments around every negative zero of log|Gamma| that
            # the format separates from the neighboring integer.
            values.update(k+i for k in zeros(p,bias) for i in range(-2,4))
        for j in range(count):
            values.add(rng.randint(1,end) if j%3==0 else rng.randint(one-8*unit,one+6*unit))
        for k in sorted(values):
            for a in (k,-k):
                if name=="acosh" and a<one: continue
                if name=="atanh" and k>=one: continue
                if name in ("tgamma","lgamma") and a<0 and k>=one:
                    e,frac = divmod(k-one,unit)
                    if e>=p-1 or not (frac & ((unit>>e)-1)): continue
                yield name,(a,)
    for name in COMPLEX:
        for a,b in [(3,4),(-1,0.5),(-3,-4),(0.25,-0.125),(2,1),(-1,-1)]:
            yield name,(num(a),num(b),num(0.75),num(-0.5))
        if name=="cpow":
            for side in (0,"-0"):
                yield name,(-one-unit,side,one-unit,0)
                yield name,(-one-unit,side,-(one-unit),0)
            for a,b,u,v in [(2,1,2,0), (2,-1,-3,0), (-2,1,5,0), (3,4,0.5,0)]:
                yield name,tuple(num(t) for t in (a,b,u,v))
        else:
            for a in [one-unit,one-1,one,one+1,one+unit,-one,-one-unit]:
                for b in (0,"-0"):
                    for xy in [(a,b),(b,a)]:
                        if (name=="catanh" and abs(a)==one and xy[0]==a or
                            name=="catan" and abs(a)==one and xy[1]==a):
                            continue
                        yield name,(*xy,0,0)
            if p==53 and name in ("csqrt","clog"):
                # Ordinary points for the short kernels, then a modulus near 1.
                for _ in range(count):
                    yield name,tuple(num(rng.uniform(-9,9)) for _ in range(4))
                    t = rng.uniform(0.1,0.9)
                    yield name,(num(t),num((1-t*t)**0.5*(1+rng.uniform(-1,1)*2**-rng.randrange(10,40))),0,0)
            if name in ("csqrt","clog","cabs","carg","casinh","cacosh","casin","cacos"):
                for a,b in [(end,end),(1,1),(-end,1),(one,1),(1,-one)]:
                    yield name,(a,b,0,0)
        if name in ("cexp","csin","ccos","csinh","ccosh","ctan","ctanh"):
            for sign in (-1,1):
                xy = (sign*end,num(0.5))
                if name in ("cexp","csinh","ccosh","ctanh"):
                    xy = xy[::-1]
                yield name,(*xy,0,0)
            if p==53:
                for i in range(4,33):
                    yield name,(num(i/32),-num((36-i)/32),0,0)
                for _ in range(count):
                    yield name,tuple(rng.choice((-1,1))*rng.randint(num(0.125),one) for _ in range(4))
        for _ in range(count):
            yield name,tuple(num(rng.randint(-8192,8192)/1024 or 0.5) for _ in range(4))


@functools.lru_cache(maxsize=1)
def vectors(count):
    original = lib.mpfr_get_emin(),lib.mpfr_get_emax()
    runs = {s:(bytearray(),[]) for s in ("special","complex")}
    for kind,(bits,bias,size) in FORMATS.items():
        x,y,z,r = [Float() for _ in range(4)]
        a,b,h = [Pair() for _ in range(3)]
        for v in (x,y,z,r): lib.mpfr_init2(v,bits)
        for v in (a,b,h): mpc.mpc_init2(v,192)
        def limits(low,high):
            if lib.mpfr_set_emin(low) or lib.mpfr_set_emax(high): raise ValueError("MPFR range")
        def raw(k):
            if k=="-0": return (1<<(8*size-1)).to_bytes(size,"little")
            return pack(k,bits,size)
        def load(v,k):
            if k=="-0": lib.mpfr_set_zero(v,-1)
            elif lib.mpfr_set_str(v,literal(k,bits,bias).encode(),0,0): raise ValueError(k)
        def emit(rc,mode):
            lib.mpfr_subnormalize(r,rc,mode)
            if lib.mpfr_nan_p(r): raise ValueError((name,operands))
            return encoded(r,bits,bias,size)
        try:
            for name,operands in points(bits,bias,count):
                isreal = name in REAL
                stream,rows = runs["special" if isreal else "complex"]
                payload = b"".join(raw(k).ljust(10,b"\0") for k in operands)
                args = " ".join("-0" if k=="-0" else literal(k,bits,bias) for k in operands[:len(operands) if isreal or name=="cpow" else 2])
                limits(3-bias-bits,bias+1)
                if isreal:
                    for v,k in zip((x,y,z),operands): load(v,k)
                    fn = getattr(lib,"mpfr_"+("gamma" if name=="tgamma" else name))
                    for mode in range(4):
                        q,sign = word(),integer()
                        if name=="fma": rc = fn(r,x,y,z,mode)
                        elif name=="remquo": rc = fn(r,c.byref(q),x,y,mode)
                        elif name=="lgamma": rc = fn(r,c.byref(sign),x,mode)
                        else: rc = fn(r,x,mode)
                        stream += bytes((REAL.index(name),size,mode))+payload.ljust(30,b"\0")
                        rows.append((name,kind,mode,args,emit(rc,mode)))
                        if name=="remquo":
                            n = abs(q.value)%8
                            rows.append(("quotient",kind,mode,args,bytes([8+(-n if q.value<0 else n)])))
                else:
                    limits(*original)
                    for v,k in zip((a[0],a[1],b[0],b[1]),operands): load(v,k)
                    if name=="cproj": out = a
                    else:
                        fn = getattr(mpc,"mpc_"+(name if name=="conj" else name[1:]))
                        if name=="cpow": fn(h,a,b,0)
                        elif name in COMPLEX[:4]:
                            fn(h[0],a,0)
                            lib.mpfr_set_zero(h[1],1)
                        else: fn(h,a,0)
                        out = h
                    stream += bytes((COMPLEX.index(name),size))+payload
                    limits(3-bias-bits,bias+1)
                    for i,label in enumerate(("re","im")):
                        rc = lib.mpfr_set(r,out[i],0)
                        rc = lib.mpfr_check_range(r,rc,0)
                        rows.append((name+"."+label,kind,0,args,emit(rc,0)))
        finally:
            limits(*original)
            for v in (x,y,z,r): lib.mpfr_clear(v)
            for v in (a,b,h): mpc.mpc_clear(v)
    return runs


lib.mpfr_check_range.argtypes = [ptr,integer,integer]


def check(path, group, library, count=40):
    data,rows = vectors(count)[group]
    proc = subprocess.run([path],input=data,capture_output=True,timeout=90)
    if proc.returncode or proc.stderr:
        raise SystemExit(f"{path} exit {proc.returncode}, stderr {proc.stderr[:100]!r}")
    if len(proc.stdout)!=sum(len(row[-1]) for row in rows):
        raise SystemExit(f"{path} wrong result length {len(proc.stdout)}")
    worst,counts = {},{}
    pos = 0
    for name,kind,mode,args,expected in rows:
        result = proc.stdout[pos:pos+len(expected)]
        pos += len(expected)
        bits,bias,_ = FORMATS[kind]
        limit = (2*bias+1) << (bits-1)
        steps = 0
        if result!=expected:
            a,b = ordinal(result),ordinal(expected)
            steps = abs(a-b)
            if min(abs(a),abs(b))==0 or max(abs(a),abs(b))>=limit or (a<0)!=(b<0):
                steps = float("inf")
        key = name,kind
        counts[key] = counts.get(key,0)+1
        if key not in worst or worst[key][0]<steps:
            worst[key] = steps,mode,args,result.hex(),expected.hex()
    bad=[]
    with open(str(path)+(".csv" if count==40 else ".stress.csv"),"w") as f:
        writer = csv.writer(f,lineterminator="\n")
        writer.writerow("function type cases steps mode operands actual_le expected_le".split())
        for key,row in worst.items():
            bound = 0 if key[0] in ("fma","remquo","quotient") else 1
            if row[0]>bound: bad.append((*key,*row))
            writer.writerow((*key,counts[key],*row))
    print(f"{path} {len(rows)} results, {len(bad)} groups outside bounds",flush=True)
    if bad and library=="npklibc":
        for row in bad[:15]: print(*row,flush=True)
        raise SystemExit(f"{path} outside {group} bounds")


def exercise(root,suite=False):
    callers = [("npklibc","npkcee")] if suite else [
        ("glibc","gcc"),("musl","gcc"),("npklibc","gcc"),("npklibc","clang")]
    for library,cc in callers:
        for name in ("special","complex","generic"):
            path = root / f"{name}-{library}-{cc}"
            flags = ["-frounding-math"]
            if library=="npklibc": flags.append("-DCHECK_NPK")
            compile_c(f"tests/{name}.c",path,library,"O2" if suite else root.name,cc=cc,flags=flags)
            if name=="generic":
                subprocess.run([path],timeout=10,check=True)
            else: check(path,name,library)
        demo = root / f"roots-{library}-{cc}"
        compile_c("examples/roots.c",demo,library,"O2" if suite else root.name,cc=cc)
        for args,status,out,err in [
            (("3","4"),0,b"2+1i\n-2-1i\n",b""),
            (("-4","0"),0,b"0+2i\n-0-2i\n",b""),
            (("-4","-0"),0,b"0-2i\n-0+2i\n",b""),
            (("1e300","0"),0,b"1e+150+0i\n-1e+150-0i\n",b""),
            (("1","NaN"),1,b"",b"expected finite coordinates\n"),
            ((),2,b"",b"usage: roots x y\n"),
        ]:
            p = subprocess.run([demo,*args],capture_output=True,timeout=10)
            if (p.returncode,p.stdout,p.stderr)!=(status,out,err):
                raise SystemExit(f"{demo} wrong complex roots for {args}: {p!r}")


if __name__ == "__main__":
    import sys
    if len(sys.argv)<2:
        raise SystemExit("usage: advanced.py build/O2/special-npklibc-gcc build/O2/complex-npklibc-gcc [...]")
    for path in map(Path,sys.argv[1:]):
        check(path,path.name.split("-")[0],"npklibc",1200)
