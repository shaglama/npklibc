#!/usr/bin/env python3
"""Emit the C side of the pinned Nitpick ABI. Never rewrite compiler output."""
from pathlib import Path
import sys

# Literal IR types keep the public signatures independent of compiler output.
SIGNATURES = {
    "bytes": {
        "memcpy": "ptr ptr ptr i64", "memmove": "ptr ptr ptr i64",
        "memset": "ptr ptr i32 i64", "memcmp": "i32 ptr ptr i64",
        "memchr": "ptr ptr i32 i64",
    },
    "strings": {
        "strlen": "i64 ptr", "strnlen": "i64 ptr i64",
        "strcmp": "i32 ptr ptr", "strncmp": "i32 ptr ptr i64",
        "strchr": "ptr ptr i32", "strrchr": "ptr ptr i32",
        "strcpy": "ptr ptr ptr", "strncpy": "ptr ptr ptr i64",
    },
    "ctype": dict.fromkeys(
        "isalnum isalpha isblank iscntrl isdigit isgraph islower isprint "
        "ispunct isspace isupper isxdigit tolower toupper".split(), "i32 i32"),
    "heap": {
        "malloc": "addr i64:heap errno", "free": "void addr:heap",
        "calloc": "addr i64 i64:heap errno", "realloc": "addr addr i64:heap errno",
        "aligned_alloc": "addr i64 i64:heap errno",
        "posix_memalign": "i32 ptr i64 i64:heap",
    },
    "io": {
        "read": "i64 i32 ptr i64", "write": "i64 i32 ptr i64", "close": "i32 i32",
        "mmap": "addr addr i64 i32 i32 i32 i64", "mprotect": "i32 addr i64 i32",
        "munmap": "i32 addr i64",
    },
}


def params(types):
    return ", ".join(f"{t} %a{i}" for i, t in enumerate(types))


def wrapper(module, name, sig, ir):
    # 'addr' crosses as a C pointer and an LP64 integer in Nitpick.
    # Arguments after a colon are private context, absent from the C prototype.
    api, _, context = sig.partition(":")
    ret, *args = api.split()
    ctype = {"addr": "ptr"}
    native = {"addr": "i64", "void": "i32"}
    c_ret, n_ret = ctype.get(ret, ret), native.get(ret, ret)
    c_args = [ctype.get(t, t) for t in args]
    n_args = [native.get(t, t) for t in args]
    result = f"{{ {n_ret}, i32 }}"
    symbol = f"npk.{module}.c_{name}"
    if name == "memmove":
        n_args.append("i8")
    n_args.extend(["ptr"] * len(context.split()))
    expected = f'define {result} @"{symbol}"({params(n_args)}) "split-stack" null_pointer_is_valid {{'
    if expected not in ir:
        sys.exit(f"Nitpick ABI mismatch, expected {expected}")
    print(f'declare {result} @{symbol}({", ".join(n_args)})')
    print(f'define {c_ret} @{name}({params(c_args)}) "split-stack" null_pointer_is_valid {{')
    values = []
    for i, t in enumerate(args):
        if t == "addr":
            print(f"  %addr{i} = ptrtoint ptr %a{i} to i64")
            values.append(f"i64 %addr{i}")
        else:
            values.append(f"{t} %a{i}")
    if name == "memmove":
        print("  %above = icmp ugt ptr %a0, %a1")
        print("  %back = zext i1 %above to i8")
        values.append("i8 %back")
    for arg in context.split():
        if arg == "errno":
            print("  %slot = call ptr @__errno_location()")
            values.append("ptr %slot")
        else:
            values.append(f"ptr @{arg}")
    print(f"""  %r = call {result} @{symbol}({", ".join(values)})
  %err = extractvalue {result} %r, 1
  %ok = icmp eq i32 %err, 0
  br i1 %ok, label %success, label %failed
success:""")
    if ret == "void":
        print("  ret void")
    else:
        print(f"  %value = extractvalue {result} %r, 0")
        if ret == "addr":
            print("  %p = inttoptr i64 %value to ptr\n  ret ptr %p")
        else:
            print(f"  ret {ret} %value")
    print("failed:")
    if module == "io":
        invalid = "ptr inttoptr (i64 -1 to ptr)" if ret == "addr" else f"{ret} -1"
        print(f"""  %errno = sub i32 0, %err
  %slot = call ptr @__errno_location()
  store i32 %errno, ptr %slot
  ret {invalid}""")
    else:
        print("  call void @npk_trap(i32 %err)\n  unreachable")
    print("}")


def emit(unit, ir):
    print('target triple = "x86_64-unknown-linux-gnu"')
    print('declare void @npk_trap(i32) noreturn')
    print('declare ptr @__errno_location()')
    modules = [unit]
    if unit == "core":
        modules = ["heap"]
        for struct, shape in {"Heap": "{ [14 x i64], i64 }",
                              "Block": "{ i64, i64, i64, i64 }",
                              "Links": "{ i64, i64 }"}.items():
            if f'%"npk.heap.{struct}" = type {shape}' not in ir:
                sys.exit(f"unexpected heap layout for {struct}")
        print("@heap = internal global { [14 x i64], i64 } zeroinitializer")
    for module in modules:
        for name, sig in SIGNATURES[module].items():
            wrapper(module, name, sig, ir)


if __name__ == "__main__":
    emit(sys.argv[1], set(Path(sys.argv[2]).read_text().splitlines()))
