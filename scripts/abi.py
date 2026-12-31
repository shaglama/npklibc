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
    "io": {"read": "i64 i32 ptr i64", "write": "i64 i32 ptr i64", "close": "i32 i32"},
}


def emit(module, ir):
    print('target triple = "x86_64-unknown-linux-gnu"')
    print('declare void @npk_trap(i32) noreturn')
    if module == "io":
        print('declare ptr @__errno_location()')
    for name, sig in SIGNATURES[module].items():
        ret, *args = sig.split()
        result = f"{{ {ret}, i32 }}"
        symbol = f"npk.{module}.c_{name}"
        inputs = ", ".join(f"{t} %a{i}" for i, t in enumerate(args))
        actuals = inputs
        if name == "memmove":
            args.append("i8")
            actuals += ", i8 %a3"
        expected = f'define {result} @"{symbol}"({actuals}) "split-stack" null_pointer_is_valid {{'
        if expected not in ir:
            sys.exit(f"Nitpick ABI mismatch, expected {expected}")
        print(f'declare {result} @{symbol}({", ".join(args)})')
        print(f'define {ret} @{name}({inputs}) "split-stack" null_pointer_is_valid {{')
        if name == "memmove":
            print("  %above = icmp ugt ptr %a0, %a1")
            print("  %a3 = zext i1 %above to i8")
        print(f"""  %r = call {result} @{symbol}({actuals})
  %err = extractvalue {result} %r, 1
  %ok = icmp eq i32 %err, 0
  br i1 %ok, label %success, label %failed
success:
  %value = extractvalue {result} %r, 0
  ret {ret} %value
failed:""")
        if module == "io":
            print(f"""  %errno = sub i32 0, %err
  %slot = call ptr @__errno_location()
  store i32 %errno, ptr %slot
  ret {ret} -1""")
        else:
            print("  call void @npk_trap(i32 %err)\n  unreachable")
        print("}")


if __name__ == "__main__":
    emit(sys.argv[1], set(Path(sys.argv[2]).read_text().splitlines()))
