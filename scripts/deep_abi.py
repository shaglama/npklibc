"""Q224 constants and the C entry points of the Bessel functions."""
from decimal import Decimal as D, localcontext
from fractions import Fraction
from math import comb, factorial

from trans_abi import atan_ratio, table


def euler():
    # Brent and McMillan: sum (n^k/k!)^2 (H_k - ln n) / sum (n^k/k!)^2,
    # with an error near exp(-4n).
    n = 48
    top, bottom, h, t = D(0), D(0), D(0), D(1)
    for k in range(1, 320):
        top += t*h
        bottom += t
        t = t*n*n/(k*k)
        h += D(1)/k
    return top/bottom - D(n).ln()


def emit_table():
    with localcontext() as ctx:
        ctx.prec = 100
        scale = 1 << 300
        pi = D(16*atan_ratio(1, 5, scale) - 4*atan_ratio(1, 239, scale))/scale
        vals = [D(2).ln(), euler(), pi/2, (2*pi).ln()/2] + [D(0)]*4
        vals += [D(1)/factorial(k) for k in range(40)]
        vals += [D(0)] + [D(1)/k for k in range(1, 128)]
        # B(2k) / (2k(2k-1)) for Stirling's series.
        b = [Fraction(1)]
        for n in range(1, 41):
            b.append(-sum(comb(n+1, j)*v for j, v in enumerate(b))/(n+1))
        vals += [D(b[2*k].numerator)/(b[2*k].denominator*2*k*(2*k-1)) for k in range(1, 21)]
        table("deep", 256, [round(v*(1 << 224)) for v in vals])


def emit():
    for second, letter in enumerate("jy"):
        for order in "01n":
            args, value = ("i32 %n, ", "%n") if order == "n" else ("", order)
            print(f"""define double @{letter}{order}({args}double %x) "split-stack" {{
  %slot = alloca double, align 16
  store double %x, ptr %slot
  call i32 @__npk_bessel(ptr %slot, i32 {value}, i32 {second})
  %r = load double, ptr %slot
  ret double %r
}}""")
