"""Compile one isolated C executable using the selected headers, crt and libc."""
from pathlib import Path
import subprocess

MUSL = Path("build/musl/usr")
WARNINGS = ["-std=c17", "-Wall", "-Wextra", "-Werror"]
LOCAL = ["-ffreestanding", "-fno-stack-protector", "-nostdinc", "-Iinclude"]


def compile_c(source, out, library, level="O2", cc="gcc", standard="c17", flags=()):
    args = [cc, "-std=" + standard, *WARNINGS[1:], "-fno-builtin", "-U_FORTIFY_SOURCE", "-" + level, *flags]
    if library == "glibc":
        subprocess.run([*args, "-static", source, "-o", out], check=True)
    elif library == "musl":
        lib = MUSL / "lib/x86_64-linux-musl"
        subprocess.run([*args, "-nostdinc", "-isystem", MUSL / "include/x86_64-linux-musl",
                        "-static", "-nostdlib", "-no-pie", lib / "crt1.o", lib / "crti.o",
                        source, lib / "libc.a", "-lgcc", lib / "crtn.o", "-o", out], check=True)
    elif library == "npklibc":
        root = Path("build") / level
        obj = str(out) + ".o"
        subprocess.run([*args, *LOCAL, "-c", source, "-o", obj], check=True)
        subprocess.run(["ld.lld", "-static", "--gc-sections", "-o", out,
                        root / "crt1.o", obj, root / "libc.a"], check=True)
    else:
        raise ValueError(library)
