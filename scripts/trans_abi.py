"""Build private tables from integer series and emit typed SysV entry points."""
from decimal import Decimal, localcontext
from math import factorial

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


def tables():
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


def table(name,width,values):
    data = ", ".join(f"i{width} {v}" for v in values)
    print(f"@{name} = private constant [{len(values)} x i{width}] [{data}], align 16")


def emit():
    tables()
    for t, _, suffix, width in FORMATS:
        for op, name in enumerate(NAMES):
            pair = name in ("pow","hypot","atan2")
            params = f"{t} %x" + (f", {t} %y" if pair else "")
            print(f'define {t} @{name}{suffix}({params}) "split-stack" {{')
            print(f"  %a = alloca {t}, align 16\n  store {t} %x, ptr %a")
            if pair:
                print(f"  %b = alloca {t}, align 16\n  store {t} %y, ptr %b")
            b = "%b" if pair else "null"
            print(f"""  call i32 @__npk_trans(ptr %a, ptr {b}, i64 {width}, i32 {op})
  %result = load {t}, ptr %a
  ret {t} %result
}}""")
