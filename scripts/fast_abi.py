"""Nearest-mode attempts at a short binary64 kernel, for both widths."""

# A binary32 result this close to a representable value or a midpoint, in
# binary64 ulps, takes the full path. Every kernel used here errs by far less.
MARGIN = 1 << 10
OK = """  %ok = icmp ne i32 %taken, 0
  br i1 %ok, label {}, label %back"""


def declare():
    print("declare void @llvm.x86.sse.stmxcsr(ptr)")
    print("declare void @llvm.x86.sse.ldmxcsr(ptr)")
    print("declare double @llvm.sqrt.f64(double)")


def begin():
    # Slots come first so that every alloca stays in the entry block.
    print("""  call void @llvm.x86.sse.stmxcsr(ptr %csr)
  %saved = load i32, ptr %csr
  %control = and i32 %saved, 24576
  %nearest = icmp eq i32 %control, 0
  br i1 %nearest, label %try, label %full
try:""")


def refuse():
    print("""back:
  store i32 %saved, ptr %csr
  call void @llvm.x86.sse.ldmxcsr(ptr %csr)
  br label %full
full:""")


def attempt(t, args, body, finish="", final=True):
    """Run body on binary64 copies %xw and slots %xd of the arguments. It
    leaves its success in %taken and its result in %short. In a directed
    mode, or when the kernel refuses, continue after the label full with
    the original arguments and flags. A binary32 result is rounded once,
    and only if that cannot go wrong: it must be a normal number, and not
    nearly exact or halfway. With final unset the sum behind it was rounded
    once already, so only an apparent midpoint is in doubt."""
    single = t == "float"
    print("  %csr = alloca i32, align 4")
    for a in args:
        print(f"  %{a}d = alloca double, align 8")
    begin()
    for a in args:
        if single:
            print(f"  %{a}w = fpext float %{a} to double")
        print(f"  store double %{a}{'w' if single else ''}, ptr %{a}d")
    print(body)
    print(OK.format("%test" if single else "%finish"))
    if single:
        add, mask, least = (MARGIN, (1<<28)-1, 2*MARGIN) if final else ((1<<29)-(1<<28), (1<<29)-1, 1)
        print(f"""test:
  %bits = bitcast double %short to i64
  %moved = add i64 %bits, {add}
  %rest = and i64 %moved, {mask}
  %clear = icmp uge i64 %rest, {least}
  %size = and i64 %bits, {(1<<63)-1}
  %above = sub i64 %size, {897<<52}
  %normal = icmp ult i64 %above, {(1150-897)<<52}
  %good = and i1 %clear, %normal
  br i1 %good, label %finish, label %back""")
    print("finish:")
    if finish:
        print(finish)
    if single:
        print("  %narrow = fptrunc double %short to float")
    print(f'  ret {t} {"%narrow" if single else "%short"}')
    refuse()
