"""Emit real and complex C17 calls, and private Q108 coefficients."""
from decimal import Decimal
from fractions import Fraction
from math import comb

from math_abi import FORMATS
from trans_abi import table, tables
import deep_abi
import fast_abi
import series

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


def extra_tables(pi):
    g = coefficients(pi)
    table("coeff",128,[round(v*(1<<108)) for v in g])
    series.emit(g)
    series.tails()
    deep_abi.emit_table()


def short(t, name, op):
    # Near zero a table row is best. Further out, combine exact pieces.
    body = f"""  %first = call i32 @__npk_ordinary(ptr %xd, i32 {op}) alwaysinline
  %found = icmp ne i32 %first, 0
  br i1 %found, label %picked, label %next
next:"""
    other = "null"
    if name in ("asinh", "acosh"):
        print("  %rootp = alloca double, align 8")
        sign, other = "fadd" if name=="asinh" else "fsub", "%rootp"
        v = "%x" if t=="double" else "%xw"
        body += f"""
  %square = fmul double {v}, {v}
  %moved.one = {sign} double %square, 1.0
  %root = call double @llvm.sqrt.f64(double %moved.one)
  store double %root, ptr %rootp"""
    body += f"""
  %second = call i32 @__npk_paired(ptr %xd, ptr {other}, i32 {op}) alwaysinline
  br label %picked
picked:
  %taken = phi i32 [ 1, %try ], [ %second, %next ]
  %short = load double, ptr %xd"""
    sign = "  store atomic i32 1, ptr @gamma_sign monotonic, align 4"
    fast_abi.attempt(t, "x", body, finish=sign if name=="lgamma" else "")


def emit():
    tables(extra_tables)
    fast_abi.declare()
    # Weak because strict ISO C leaves the name to the program. Then lgamma
    # still writes its own object. Results never depend on it.
    print("@gamma_sign = internal global i32 0, align 4")
    print("@signgam = weak alias i32, ptr @gamma_sign")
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
            if width<16 and op<10:
                short(t, name, op)
            if name=="fma" and width==4:
                fast_abi.attempt(t, args, """  %product = fmul double %xw, %yw
  %short = fadd double %product, %zw
  %taken = add i32 0, 1""", final=False)
            b = "%yp" if len(args)>1 else "null"
            z = {"fma":"%zp", "remquo":"%q"}.get(name,"null")
            print(f"  %s = call i32 @__npk_special(ptr %xp, ptr {b}, ptr {z}, i64 {width}, i32 {op})")
            if name == "lgamma":
                print("  store atomic i32 %s, ptr @gamma_sign monotonic, align 4")
            print(f"  %r = load {t}, ptr %xp")
            print(f"  ret {t} %r\n}}")
        for op,name in enumerate(COMPLEX):
            plane(t,suffix,width,op,name)
    deep_abi.emit()


def halves(name):
    # Three steps with a hardware root between them, or two for clog.
    print("  %csr = alloca i32, align 4\n  %w = alloca [3 x double], align 8")
    print("  %v = alloca { double, double }, align 8")
    fast_abi.begin()
    print("""  store double %ax, ptr %v
  %vi = getelementptr double, ptr %v, i64 1
  store double %ay, ptr %vi
  %q = getelementptr double, ptr %w, i64 2""")
    steps = (0,1,2) if name=="csqrt" else (0,3)
    for i,step in enumerate(steps):
        print(f"""  %t{i} = call i32 @__npk_halves(ptr %v, ptr %w, i32 {step}) alwaysinline
  %ok{i} = icmp ne i32 %t{i}, 0
  br i1 %ok{i}, label %after{i}, label %back
after{i}:""")
        if name=="csqrt" and i<2:
            print(f"""  %s{i} = load double, ptr %w
  %q{i} = call double @llvm.sqrt.f64(double %s{i})
  store double %q{i}, ptr %q""")
    if name=="clog":
        print("  %angle = call double @atan2(double %ay, double %ax)\n  store double %angle, ptr %vi")
    print("  %short = load { double, double }, ptr %v\n  ret { double, double } %short")
    fast_abi.refuse()


def plane(t,suffix,width,op,name):
    # SysV passes a pair of floats in one XMM register, two doubles in
    # separate registers and two extended values by value on the stack.
    pair = "<2 x float>" if width==4 else f"{{ {t}, {t} }}"
    ret = t if op<4 else pair
    slots = "ab" if name=="cpow" else "a"
    forms = {4:"<2 x float> %{0}v", 8:"double %{0}x, double %{0}y",
             16:"ptr byval({ x86_fp80, x86_fp80 }) align 16 %"}
    args = [forms[16]+s if width==16 else forms[width].format(s) for s in slots]
    if op<2:
        scalar = ("hypot" if op==0 else "atan2")+suffix
        print(f"declare {t} @{scalar}({t}, {t})")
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
    if op<2:
        print(f"  %second = getelementptr {t}, ptr %a, i64 1")
        print(f"  %x = load {t}, ptr %a")
        print(f"  %y = load {t}, ptr %second")
        print(f"  %r = call {t} @{scalar}({t} %y, {t} %x)")
        print(f"  ret {t} %r\n}}")
        return
    if width==8 and name in ("cexp","csin","ccos","csinh","ccosh"):
        print(f"""  %mode = call i32 @fegetround()
  %nearest = icmp eq i32 %mode, 0
  br i1 %nearest, label %try, label %full
try:
  %taken = call i32 @__npk_fast_plane(ptr %a, i32 {op}) alwaysinline
  %ok = icmp ne i32 %taken, 0
  br i1 %ok, label %finish, label %full
finish:
  %short = load {pair}, ptr %a
  ret {pair} %short
full:""")
    if width==8 and name in ("csqrt","clog"):
        halves(name)
    b = "%b" if name=="cpow" else "null"
    print(f"  call i32 @__npk_plane(ptr %a, ptr {b}, i64 {width}, i32 {op})")
    print(f"  %r = load {ret}, ptr %a")
    print(f"  ret {ret} %r\n}}")
