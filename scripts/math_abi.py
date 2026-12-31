"""Emit SysV entry points and the typed calls into math.npk."""

FORMATS = [("float", "f32", "f", 4), ("double", "f64", "", 8), ("x86_fp80", "f80", "l", 16)]
OPS = ("ceil", "floor", "trunc", "round", "rint", "nearbyint", "lround", "lrint",
       "scalbln", "frexp", "modf", "ilogb", "logb", "nextafter")


def emit():
    for t, kind, suffix, width in FORMATS:
        for op, name in enumerate(OPS, 1):
            ret = {"lround": "i64", "lrint": "i64", "ilogb": "i32"}.get(name, t)
            extra = {"scalbln": ", i64 %amount", "modf": ", ptr %ptr", "frexp": ", ptr %ptr",
                     "nextafter": ", x86_fp80 %toward"}.get(name, "")
            function = ("nexttoward" if name == "nextafter" else name) + suffix
            print(f'define {ret} @{function}({t} %x{extra}) "split-stack" {{')
            print(f"  %slot = alloca {t}, align 16")
            param, target = "0", "null"
            if name in ("modf", "frexp"):
                target = "%ptr"
            elif name == "scalbln":
                param = "%amount"
            elif name == "nextafter":
                wide = "%x"
                if width != 16:
                    print(f"  %wide = fpext {t} %x to x86_fp80")
                    wide = "%wide"
                print(f"""  %unequal = fcmp one x86_fp80 {wide}, %toward
  br i1 %unequal, label %step, label %same
same:
  %na = fcmp uno x86_fp80 {wide}, %toward
  %sum = fadd x86_fp80 {wide}, %toward
  %answer = select i1 %na, x86_fp80 %sum, x86_fp80 %toward""")
                if width != 16:
                    print(f"  %narrow = fptrunc x86_fp80 %answer to {t}\n  ret {t} %narrow")
                else:
                    print("  ret x86_fp80 %answer")
                print(f"""step:
  %less = fcmp olt x86_fp80 {wide}, %toward
  %direction = select i1 %less, i64 1, i64 -1""")
                param = "%direction"
            print(f"""  store {t} %x, ptr %slot
  %v = call i64 @__npk_element(ptr %slot, i64 {width}, i32 {op}, i64 {param}, ptr {target})""")
            if ret == "i64":
                print("  ret i64 %v")
            elif ret == "i32":
                print("  %i = trunc i64 %v to i32\n  ret i32 %i")
            else:
                print(f"  %result = load {t}, ptr %slot\n  ret {t} %result")
            print("}")
        for name in ("lrint", "lround"):
            print(f"@l{name}{suffix} = alias i64 ({t}), ptr @{name}{suffix}")
        print(f"""define {t} @scalbn{suffix}({t} %x, i32 %k) "split-stack" {{
  %n = sext i32 %k to i64
  %y = call {t} @scalbln{suffix}({t} %x, i64 %n)
  ret {t} %y
}}
@ldexp{suffix} = alias {t} ({t}, i32), ptr @scalbn{suffix}""")
        if width == 16:
            print("@nextafterl = alias x86_fp80 (x86_fp80, x86_fp80), ptr @nexttowardl")
        else:
            print(f"""define {t} @nextafter{suffix}({t} %x, {t} %y) "split-stack" {{
  %wide = fpext {t} %y to x86_fp80
  %r = call {t} @nexttoward{suffix}({t} %x, x86_fp80 %wide)
  ret {t} %r
}}""")
        for name in ("fabs", "copysign"):
            params = f"{t} %x" + (f", {t} %y" if name == "copysign" else "")
            print(f"""declare {t} @llvm.{name}.{kind}({params})
define {t} @{name}{suffix}({params}) "split-stack" {{
  %r = call {t} @llvm.{name}.{kind}({params})
  ret {t} %r
}}""")
        for name, op in (("fmin", "olt"), ("fmax", "ogt")):
            print(f"""define {t} @{name}{suffix}({t} %x, {t} %y) "split-stack" {{
  %cmp = fcmp {op} {t} %x, %y
  %nan = fcmp uno {t} %y, %y
  %take = or i1 %cmp, %nan
  %r = select i1 %take, {t} %x, {t} %y
  ret {t} %r
}}""")
        zero = "0xK00000000000000000000" if width == 16 else "0.0"
        qnan = "0xK7FFFC000000000000000" if width == 16 else "0x7FF8000000000000"
        print(f"""define {t} @fdim{suffix}({t} %x, {t} %y) "split-stack" {{
  %le = fcmp ole {t} %x, %y
  br i1 %le, label %zero, label %diff
zero:
  ret {t} {zero}
diff:
  %d = fsub {t} %x, %y
  ret {t} %d
}}
define {t} @nan{suffix}(ptr %tag) "split-stack" {{
  ret {t} {qnan}
}}""")


def conversions():
    for name, (t, _, _, width) in zip(("strtof", "strtod", "strtold"), FORMATS):
        print(f"""define {t} @{name}(ptr %s, ptr %end) "split-stack" {{
  %slot = alloca {t}, align 16
  call i32 @__npk_parse_real(ptr %s, ptr %end, ptr %slot, i64 {width})
  %result = load {t}, ptr %slot
  ret {t} %result
}}""")
    print("""define double @atof(ptr %s) "split-stack" {
  %value = call double @strtod(ptr %s, ptr null)
  ret double %value
}""")
