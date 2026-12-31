"""Compile one isolated C executable using the selected headers, crt and libc."""
from pathlib import Path
import subprocess

MUSL = Path("build/musl/usr")
WARNINGS = ["-std=c17", "-Wall", "-Wextra", "-Werror"]
LOCAL = ["-ffreestanding", "-fno-stack-protector", "-nostdinc", "-Iinclude"]


def compile_c(source, out, library, level="O2", cc="gcc", standard="c17", flags=(), extra_objects=()):
    args = [cc, "-std=" + standard, *WARNINGS[1:], "-fno-builtin", "-U_FORTIFY_SOURCE", "-" + level, *flags]
    sources = source if isinstance(source, list) else [source]
    if library == "glibc":
        subprocess.run([*args, "-static", *sources, *extra_objects, "-lm", "-o", out], check=True)
    elif library == "musl":
        lib = MUSL / "lib/x86_64-linux-musl"
        subprocess.run([*args, "-nostdinc", "-isystem", MUSL / "include/x86_64-linux-musl",
                        "-static", "-nostdlib", "-no-pie", lib / "crt1.o", lib / "crti.o",
                        *sources, *extra_objects, lib / "libc.a", "-lgcc", lib / "crtn.o", "-o", out], check=True)
    elif library == "npklibc":
        suite = cc == "npkcee"
        root = Path("build") / ("suite" if suite else level)
        linker = "npkld" if suite else "ld.lld"
        if suite:
            args = [cc, "-std=" + standard, "-fno-builtin", "-" + level, *flags]
        # Explicit test flags can override the freestanding defaults.
        args[1:1] = LOCAL
        objects = []
        for src in sources:
            obj = str(out) + (f"-{Path(src).stem}" if len(sources) > 1 else "") + ".o"
            subprocess.run([*args, "-c", src, "-o", obj], check=True)
            objects.append(obj)
        subprocess.run([linker, "-static", "--gc-sections", "-o", out,
                        root / "crt1.o", *objects, *extra_objects, root / "libc.a"], check=True)
    else:
        raise ValueError(library)
