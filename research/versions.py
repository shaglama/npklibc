"""Inspect reference policy with the C and ELF fixtures from scripts/test.sh."""
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path("tests").resolve()))
from cc import LOCAL, MUSL, WARNINGS
from loader_checks import build, program

root = Path("build/O2")
out = Path("build/bench/versions")
out.mkdir(parents=True, exist_ok=True)
musl = (MUSL/"lib/x86_64-linux-musl").absolute()
print("linker,override,library,old,default,plain")
for override in (False, True):
    obj = out/("override.o" if override else "caller.o")
    flags = ["-DOVERRIDE"] if override else []
    build("gcc", *WARNINGS, *LOCAL, "-fPIC", "-fno-builtin", "-O2", *flags, "-c", "research/versions.c", "-o", obj)
    for ld in ("ld.bfd", "ld.lld"):
        folder = (root/f"binding-gcc-{ld}").absolute()
        libs = [folder/"plain.so", folder/"client.so"]
        for name in ("glibc", "musl", "npklibc"):
            app = out/f"{ld}-{int(override)}-{name}"
            if name == "npklibc":
                program(root, ld, app, obj, *libs, flags=["-E"], search=f"{folder}:{root.absolute()}")
            else:
                start, end = [], []
                if name == "musl":
                    start = ["-nostdlib", "-Wl,--dynamic-linker,"+str(musl/"libc.so"), musl/"Scrt1.o", musl/"crti.o"]
                    end = ["-L"+str(musl), "-lc", "-lgcc", musl/"crtn.o"]
                build("gcc", "-fuse-ld="+ld[3:], "-pie", "-Wl,-E,-z,now,--allow-shlib-undefined,-rpath,"+str(folder),
                      *start, obj, *libs, *end, "-o", app)
            values = subprocess.check_output([app], env={}, timeout=10, text=True).strip()
            print(f"{ld},{int(override)},{name},{values}")
