"""Exercise Linux IPC with fresh object names and bounded child lifetimes."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import uuid

from cc import LOCAL, WARNINGS, compile_c
from loader_checks import program
from pie_checks import link

CASES = ("named", "queues", "scheduling", "async", "concurrent_io")


def callers(root, suite, name, source):
    level = "O2" if suite else root.name
    for lib in ("glibc", "musl"):
        out = root/f"{name}-{lib}-gcc"
        compile_c(source, out, lib, level, flags=["-DMUSL"] if lib == "musl" else [])
        yield out
    ld = "npkld" if suite else "ld.lld"
    for cc in (["npkcee"] if suite else ["gcc", "clang"]):
        out = root/f"{name}-npklibc-{cc}"
        compile_c(source, out, "npklibc", level, cc=cc, flags=["-DNPK"])
        yield out
        obj = root/(out.name+"-pic.o")
        flags = ["-std=c17"] if suite else WARNINGS
        subprocess.run([cc, *flags, *LOCAL, "-fno-builtin", "-DNPK", "-"+level, "-fPIC",
                        "-c", source, "-o", obj], check=True)
        pie = root/(out.name+"-pie")
        link(root, obj, pie, ld)
        yield pie
        shared = root/(out.name+"-shared")
        program(root, ld, shared, obj)
        yield shared


def exercise(root, suite=False):
    for name in CASES:
        expected = None
        for out in callers(root, suite, name, f"tests/{name}.c"):
            leaf = "npklibc-"+uuid.uuid4().hex
            try:
                with TemporaryDirectory(dir=root) as tmp:
                    p = subprocess.run([out.absolute(), "/"+leaf], cwd=tmp, capture_output=True,
                                       timeout=30, env={"LC_ALL": "C"})
                if p.returncode or p.stderr or not p.stdout:
                    raise SystemExit(f"{out} failed ({p.returncode}, {p.stderr[:160]!r})")
                if expected is None:
                    expected = p.stdout
                if p.stdout != expected:
                    raise SystemExit(f"{out} output {p.stdout[:80]!r} expected {expected[:80]!r}")
            finally:
                (Path("/dev/shm")/(leaf+"-mem")).unlink(missing_ok=True)
                for folder,prefix in (("/dev/shm",""), ("/dev/shm","sem."), ("/dev/mqueue","")):
                    (Path(folder)/(prefix+leaf)).unlink(missing_ok=True)
        print(f"{root} {name} matched all {len(expected)} bytes", flush=True)

    for cc in (["npkcee"] if suite else ["gcc", "clang"]):
        out = root/f"aio-pressure-{cc}"
        compile_c("tests/aio_pressure.c", out, "npklibc", "O2" if suite else root.name, cc=cc)
        subprocess.run([out], env={}, timeout=30, check=True)
    print(f"{root} AIO launch failure and 64-worker recovery passed", flush=True)

    for out in callers(root, suite, "handoff", "examples/handoff.c"):
        for size in (0, 2047, 2048, 2049, 4080, 4081, 65539):
            data = (b"a\0b\nc\n"*(size//6+1))[:size]
            expected = b"%d lines, %d bytes\n" % (data.count(b"\n"), size)
            p = subprocess.run([out], input=data, capture_output=True, timeout=30, env={})
            if p.returncode or p.stdout != expected or p.stderr:
                raise SystemExit(f"{out} handoff failed for {size} bytes, {p!r}")
    print(f"{root} handoff matched seven binary inputs", flush=True)
