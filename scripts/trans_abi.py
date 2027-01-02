"""Build private tables from integer series and emit typed SysV entry points."""
from decimal import Decimal, localcontext
from math import factorial
import struct

import fast_abi
from math_abi import FORMATS

NAMES = "exp exp2 expm1 log log2 log10 log1p pow cbrt hypot sin cos tan asin acos atan atan2".split()


def atan_ratio(n, d, scale):
    # Integer arctangent series with guard bits. All ratios are <= 1/2.
    term, total, odd = scale*n//d, 0, 1
    while term:
        total += term//odd if odd%4==1 else -(term//odd)
        term = term*n*n//(d*d)
        odd += 2
    return total


def tables(extra=None):
    # Machin's identity. Retain enough 2/pi limbs for exponent 16383,
    # a full 64-bit significand and the 244-bit reduction window.
    scale = 1 << (16768+192)
    pi = 16*atan_ratio(1,5,scale) - 4*atan_ratio(1,239,scale)
    digits = (2*scale << 16768)//pi
    limbs = [(digits >> (64*i)) & (2**64-1) for i in range(262)] + [0]*5
    table("digits",64,limbs)
    with localcontext() as ctx:
        ctx.prec = 64
        log2 = Decimal(2).ln()
        circle = Decimal(pi)/scale
        vals = [log2, 1/log2, 1/Decimal(10).ln(), circle/2, circle/4,
                Decimal(2).sqrt(), Decimal(1)/3, circle] + [0]*72
        for i in range(29):
            vals[8+i] = Decimal(1)/factorial(i)
        for i in range(40):
            vals[40+i] = Decimal(1)/(2*i+1)
        for i in range(17):
            s = 1 << 224
            if i<=8:
                vals.append(Decimal(atan_ratio(i,16,s))/s)
            else:
                vals.append(circle/4 - Decimal(atan_ratio(16-i,16+i,s))/s)
        table("constants",128,[round(v*(1<<108)) for v in vals])

        # Split log coefficients into a multiple of 2^-36 and the
        # residual. Index 128 contains ln(2)/128.
        def parts(v):
            h = Decimal(round(v*(1<<36)))/(1<<36)
            return h, v-h
        fast = [(log2*i/128).exp() for i in range(128)]
        fast.extend(parts(log2/128))
        near = [Decimal(round(Decimal(128*4096)/i))/4096 for i in range(96,193)]
        for v in near:
            fast.extend(parts(-v.ln()))
        # Correction for rounding each exponential scale factor.
        fast.extend(v/Decimal(float(v))-1 for v in fast[:128])
        fast.extend(near)
        assert len(fast)==549
        if extra:
            doubles("fast",fast)
            extra(circle)
            return
        # (1+r)^(1/3) about the nearest 1/64 grid point, with the
        # exponent mod 3 absorbed into that point.
        for rem in range(3):
            for i in range(64,129):
                v = (Decimal(i<<rem)/64).ln()
                v = (v/3).exp()
                fast.extend([v, v-Decimal(float(v))])
        # Fold atan into four quadrants. Round each base angle only
        # after adding the small correction in the caller.
        def atan(z):
            s = 1<<224
            if z>Decimal("0.5"):
                t = (1-z)/(1+z)
                return circle/4 - Decimal(atan_ratio(round(t*s),s,s))/s
            return Decimal(atan_ratio(round(z*s),s,s))/s
        for j in range(4):
            for i in range(65):
                v = atan(Decimal(i)/64)
                if j&1: v = circle/2-v
                if j&2: v = circle-v
                fast.extend([v,v-Decimal(float(v))])
        # asin series about i/64, i in [0,56]. Differentiate
        # (1-x^2)y'' - x y' = 0 to obtain successive coefficients.
        assert len(fast)==1459
        for i in range(57):
            a = Decimal(i)/64
            b = 1-a*a
            root = b.sqrt()
            angle = atan(a/root) if a<=root else circle/2-atan(root/a)
            for v in (angle, circle/2-angle, circle/2+angle):
                fast.extend([v,v-Decimal(float(v))])
            co = [angle,1/root]
            for n in range(13):
                co.append((a*(n+1)*(2*n+1)*co[-1]+n*n*co[-2])/(b*(n+1)*(n+2)))
            fast.extend(co[1:])
        assert len(fast)==1459+20*57
        doubles("fast",fast)


def doubles(name,values):
    table(name,64,[struct.unpack("<Q",struct.pack("<d",float(v)))[0] for v in values])


def table(name,width,values):
    data = ", ".join(f"i{width} {v}" for v in values)
    print(f"@{name} = private constant [{len(values)} x i{width}] [{data}], align 16")


def quick(t, name, op, args):
    kernel, x, y = "single" if t == "float" else "quick", "%xd", "%yd" if len(args) > 1 else "null"
    before, after = "", "  %short = load double, ptr %xd"
    if name == "hypot":
        after = "  %square = load double, ptr %xd\n  %short = call double @llvm.sqrt.f64(double %square)"
    if t == "float" and name in ("asin", "acos"):
        # The angle of (x, sqrt(1-x*x)). Both factors are exact.
        before = """  %more = fadd double 1.0, %xw
  %less = fsub double 1.0, %xw
  %square = fmul double %more, %less
  %root = call double @llvm.sqrt.f64(double %square)
  store double %root, ptr %other
"""
        print("  %other = alloca double, align 8")
        op, y = NAMES.index("atan2"), "%other"
        if name == "acos":
            x, y, after = y, x, "  %short = load double, ptr %other"
    fast_abi.attempt(t, args, f"{before}  %taken = call i32 @__npk_{kernel}(ptr {x}, ptr {y}, i32 {op}) alwaysinline\n{after}")


def emit():
    tables()
    fast_abi.declare()
    for t, _, suffix, width in FORMATS:
        for op, name in enumerate(NAMES):
            pair = name in ("pow","hypot","atan2")
            params = f"{t} %x" + (f", {t} %y" if pair else "")
            print(f'define {t} @{name}{suffix}({params}) "split-stack" {{')
            print(f"  %a = alloca {t}, align 16\n  store {t} %x, ptr %a")
            if pair:
                print(f"  %b = alloca {t}, align 16\n  store {t} %y, ptr %b")
            b = "%b" if pair else "null"
            if width < 16:
                quick(t, name, op, "xy" if pair else "x")
            print(f"""  call i32 @__npk_trans(ptr %a, ptr {b}, i64 {width}, i32 {op})
  %result = load {t}, ptr %a
  ret {t} %result
}}""")
        # Compilers emit this call for hosted GNU targets. It is weak, since
        # the name belongs to the program in ISO C.
        print(f"""define weak void @sincos{suffix}({t} %x, ptr %s, ptr %c) "split-stack" {{
  %sine = call {t} @sin{suffix}({t} %x)
  %cosine = call {t} @cos{suffix}({t} %x)
  store {t} %sine, ptr %s
  store {t} %cosine, ptr %c
  ret void
}}""")
