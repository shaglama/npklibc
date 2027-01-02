"""Emit SysV entry points and the typed calls into math.npk."""

FORMATS = [("float", "f32", "f", 4), ("double", "f64", "", 8), ("x86_fp80", "f80", "l", 16)]
OPS = ("ceil", "floor", "trunc", "round", "rint", "nearbyint", "lround", "lrint",
       "scalbln", "frexp", "modf", "ilogb", "logb", "nextafter")


def whole(t, kind, name, width, op):
    sign, inf = (0x7fffffff, 0x7f800000) if width == 4 else (0x7fffffffffffffff, 0x7ff0000000000000)
    bits = "i32" if width == 4 else "i64"
    print(f"""define {t} @{name}({t} %x) strictfp "split-stack" {{
  %b = bitcast {t} %x to {bits}
  %mag = and {bits} %b, {sign}
  %finite = icmp ult {bits} %mag, {inf}
  br i1 %finite, label %normal, label %special
special:
  %quiet = call {t} @llvm.experimental.constrained.fadd.{kind}({t} %x, {t} %x, metadata !"round.dynamic", metadata !"fpexcept.strict") strictfp
  ret {t} %quiet
normal:""")
    arg = "%b"
    if width == 4:
        print("  %wide = zext i32 %b to i64")
        arg = "%wide"
    mode = "0"
    if op == 6:
        print("  %mode = call i32 @fegetround()")
        mode = "%mode"
    print(f"  %val = call i64 @__npk_whole(i64 {arg}, i64 {width}, i32 {op}, i32 {mode})")
    value = "%val"
    if width == 4:
        print("  %low = trunc i64 %val to i32")
        value = "%low"
    print(f"  %result = bitcast {bits} {value} to {t}\n  ret {t} %result\n}}")


def split(t, kind, name, suffix):
    # The fraction is exact. Give a zero the sign of the argument.
    zero, inf = "0.0", "0x7FF0000000000000"
    print(f"""define {t} @{name}{suffix}({t} %x, ptr %ptr) strictfp "split-stack" {{
  %mag = call {t} @llvm.fabs.{kind}({t} %x)
  %infinite = call i1 @llvm.experimental.constrained.fcmp.{kind}({t} %mag, {t} {inf}, metadata !"oeq", metadata !"fpexcept.strict") strictfp
  br i1 %infinite, label %limit, label %other
limit:
  store {t} %x, ptr %ptr
  %none = call {t} @llvm.copysign.{kind}({t} {zero}, {t} %x)
  ret {t} %none
other:
  %whole = call {t} @trunc{suffix}({t} %x)
  store {t} %whole, ptr %ptr
  %part = call {t} @llvm.experimental.constrained.fsub.{kind}({t} %x, {t} %whole, metadata !"round.dynamic", metadata !"fpexcept.strict") strictfp
  %r = call {t} @llvm.copysign.{kind}({t} %part, {t} %x)
  ret {t} %r
}}""")


def emit():
    for t, kind, suffix, width in FORMATS:
        # An ordinary fadd may be speculated even if only NaNs need it.
        # Keep unused arithmetic from changing the caller's exception flags.
        for opcode in ("fadd", "fsub"):
            print(f"declare {t} @llvm.experimental.constrained.{opcode}.{kind}({t}, {t}, metadata, metadata)")
        print(f"declare i1 @llvm.experimental.constrained.fcmp.{kind}({t}, {t}, metadata, metadata)")
        for op, name in enumerate(OPS, 1):
            # Hardware conversions. See fenv.asm.
            if name in ("rint", "lrint"):
                continue
            if name in ("ceil", "floor", "trunc", "round", "nearbyint") and width < 16:
                whole(t, kind, name+suffix, width, op)
                continue
            if name == "modf" and width < 16:
                split(t, kind, name, suffix)
                continue
            ret = {"lround": "i64", "ilogb": "i32"}.get(name, t)
            extra = {"scalbln": ", i64 %amount", "modf": ", ptr %ptr", "frexp": ", ptr %ptr",
                     "nextafter": ", x86_fp80 %toward"}.get(name, "")
            function = ("nexttoward" if name == "nextafter" else name) + suffix
            attr = "strictfp " if name == "nextafter" else ""
            print(f'define {ret} @{function}({t} %x{extra}) {attr}"split-stack" {{')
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
  br i1 %na, label %nan, label %result_pair
nan:
  %sum = call x86_fp80 @llvm.experimental.constrained.fadd.f80(x86_fp80 {wide}, x86_fp80 %toward, metadata !"round.dynamic", metadata !"fpexcept.strict") strictfp
  br label %result_pair
result_pair:
  %answer = phi x86_fp80 [ %sum, %nan ], [ %toward, %same ]""")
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
        print(f"@llround{suffix} = alias i64 ({t}), ptr @lround{suffix}")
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
        bits = {4: "i32", 8: "i64", 16: "i80"}[width]
        for name, op in (("fmin", "olt"), ("fmax", "ogt")):
            eq_pick = f"{t} %x, {t} %y" if name == "fmin" else f"{t} %y, {t} %x"
            print(f"""define {t} @{name}{suffix}({t} %x, {t} %y) strictfp "split-stack" {{
  %y_nan = call i1 @llvm.experimental.constrained.fcmp.{kind}({t} %y, {t} %y, metadata !"uno", metadata !"fpexcept.strict") strictfp
  br i1 %y_nan, label %y_is_nan, label %check_x
y_is_nan:
  %x_also_nan = call i1 @llvm.experimental.constrained.fcmp.{kind}({t} %x, {t} %x, metadata !"uno", metadata !"fpexcept.strict") strictfp
  br i1 %x_also_nan, label %both_nan, label %ret_x
both_nan:
  %q = call {t} @llvm.experimental.constrained.fadd.{kind}({t} %x, {t} %y, metadata !"round.dynamic", metadata !"fpexcept.strict") strictfp
  ret {t} %q
check_x:
  %x_nan = call i1 @llvm.experimental.constrained.fcmp.{kind}({t} %x, {t} %x, metadata !"uno", metadata !"fpexcept.strict") strictfp
  br i1 %x_nan, label %ret_y, label %ordered
ordered:
  %cmp = call i1 @llvm.experimental.constrained.fcmp.{kind}({t} %x, {t} %y, metadata !"{op}", metadata !"fpexcept.strict") strictfp
  br i1 %cmp, label %ret_x, label %not_cmp
not_cmp:
  %eq = call i1 @llvm.experimental.constrained.fcmp.{kind}({t} %x, {t} %y, metadata !"oeq", metadata !"fpexcept.strict") strictfp
  br i1 %eq, label %equal, label %ret_y
equal:
  %bx = bitcast {t} %x to {bits}
  %xneg = icmp slt {bits} %bx, 0
  %z = select i1 %xneg, {eq_pick}
  ret {t} %z
ret_x:
  ret {t} %x
ret_y:
  ret {t} %y
}}""")
        zero = "0xK00000000000000000000" if width == 16 else "0.0"
        qnan = "0xK7FFFC000000000000000" if width == 16 else "0x7FF8000000000000"
        print(f"""define {t} @fdim{suffix}({t} %x, {t} %y) strictfp "split-stack" {{
  %le = fcmp ole {t} %x, %y
  br i1 %le, label %zero, label %diff
zero:
  ret {t} {zero}
diff:
  %d = call {t} @llvm.experimental.constrained.fsub.{kind}({t} %x, {t} %y, metadata !"round.dynamic", metadata !"fpexcept.strict") strictfp
  ret {t} %d
}}
define {t} @nan{suffix}(ptr %tag) "split-stack" {{
  ret {t} {qnan}
}}""")


def conversions(wide=False):
    parser = "__npk_parse_wide" if wide else "__npk_parse_real"
    for name, (t, _, _, width) in zip(("strtof", "strtod", "strtold"), FORMATS):
        if wide:
            name = "wcs" + name.removeprefix("str")
        for suffix,extra in (("",""),("_l",", ptr %locale")):
            locale = (extra or ", ptr null") if wide else ""
            print(f"""define {t} @{name}{suffix}(ptr %s, ptr %end{extra}) "split-stack" {{
  %slot = alloca {t}, align 16
  call i32 @{parser}(ptr %s, ptr %end, ptr %slot, i64 {width}{locale})
  %result = load {t}, ptr %slot
  ret {t} %result
}}""")
    if wide:
        return
    print("""define double @atof(ptr %s) "split-stack" {
  %value = call double @strtod(ptr %s, ptr null)
  ret double %value
}""")
