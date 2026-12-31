"""Emit real and complex C17 calls, and private Q108 coefficients."""
from decimal import Decimal
from fractions import Fraction
from math import comb

from math_abi import FORMATS
from trans_abi import tables

REAL = "sinh cosh tanh asinh acosh atanh erf erfc tgamma lgamma fma remquo".split()
COMPLEX = ("cabs carg creal cimag conj cproj csqrt cexp clog cpow csin ccos "
           "ctan csinh ccosh ctanh casin cacos catan casinh cacosh catanh").split()


def coefficients(pi):
    g = [2/pi.sqrt(), (2*pi).ln()/2, pi.ln()] + [0]*30
    # Compute B_2k / (2k(2k-1)) exactly before converting to Q108.
    bernoulli = [Fraction(1)]
    for n in range(1,27):
        b = -sum(comb(n+1,j)*v for j,v in enumerate(bernoulli))/(n+1)
        bernoulli.append(b)
        if n%2 == 0:
            g[3+n//2] = Decimal(b.numerator)/(b.denominator*n*(n-1))
    # Taylor coefficients of log Gamma(1+x), through x^7.
    g[25:32] = [-Decimal("0.577215664901532860606512090082402431"),
                pi*pi/12, -Decimal("1.202056903159594285399738161511449991")/3,
                pi**4/360, -Decimal("1.036927755143369926331365486457034168")/5,
                pi**6/5670, -Decimal("1.008349277381922826839797549849796760")/7]
    return g + [Decimal(1)/(2*i+1) for i in range(1,73)]


def emit():
    tables(advanced=True)
    for t, _, suffix, width in FORMATS:
        for op,name in enumerate(REAL):
            args = "xyz" if name == "fma" else "xy" if name == "remquo" else "x"
            sig = ", ".join(f"{t} %{v}" for v in args)
            if name == "remquo":
                sig += ", ptr %q"
            print(f'define {t} @{name}{suffix}({sig}) "split-stack" {{')
            for a in args:
                print(f"  %{a}p = alloca {t}, align 16")
                print(f"  store {t} %{a}, ptr %{a}p")
            b = "%yp" if len(args)>1 else "null"
            z = {"fma":"%zp", "remquo":"%q"}.get(name,"null")
            print(f"  call i32 @__npk_special(ptr %xp, ptr {b}, ptr {z}, i64 {width}, i32 {op})")
            print(f"  %r = load {t}, ptr %xp")
            print(f"  ret {t} %r\n}}")
        for op,name in enumerate(COMPLEX):
            plane(t,suffix,width,op,name)


def plane(t,suffix,width,op,name):
    # SysV passes a pair of floats in one XMM register, two doubles in
    # separate registers and two extended values by value on the stack.
    pair = "<2 x float>" if width==4 else f"{{ {t}, {t} }}"
    ret = t if op<4 else pair
    slots = "ab" if name=="cpow" else "a"
    forms = {4:"<2 x float> %{0}v", 8:"double %{0}x, double %{0}y",
             16:"ptr byval({ x86_fp80, x86_fp80 }) align 16 %"}
    args = [forms[16]+s if width==16 else forms[width].format(s) for s in slots]
    print(f'define {ret} @{name}{suffix}({", ".join(args)}) "split-stack" {{')
    for s in slots:
        if width==16:
            continue
        print(f"  %{s} = alloca {pair}, align 16")
        if width==4:
            print(f"  store {pair} %{s}v, ptr %{s}")
        else:
            print(f"  store double %{s}x, ptr %{s}")
            print(f"  %{s}i = getelementptr double, ptr %{s}, i64 1")
            print(f"  store double %{s}y, ptr %{s}i")
    b = "%b" if name=="cpow" else "null"
    print(f"  call i32 @__npk_plane(ptr %a, ptr {b}, i64 {width}, i32 {op})")
    print(f"  %r = load {ret}, ptr %a")
    print(f"  ret {ret} %r\n}}")
