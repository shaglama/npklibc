"""Stage 4 behavioral checks with static drivers and isolated child processes."""
import os
from pathlib import Path
import pty
import subprocess
import tempfile

from cc import compile_c

ENV = {"PATH": "/usr/bin:/bin", "LC_ALL": "C", "TZ": "UTC0"}


def check(path, *args, cwd=None, status=0, stdin=subprocess.DEVNULL):
    p = subprocess.run([path.absolute(), *args], cwd=cwd, env=ENV, stdin=stdin,
                       capture_output=True, timeout=15)
    if p.returncode != status or (status == 0 and p.stderr):
        raise SystemExit(f"{path} {args} exited {p.returncode}, expected {status}. stderr {p.stderr[:300]!r}")
    return p.stdout, p.stderr


def services(root, suite=False):
    assembler, linker = ("npkasm", "npkld") if suite else ("nasm", "ld.lld")
    jump = root / "jump"
    subprocess.run([assembler, "-f", "elf64", "tests/jump.asm", "-o", root / "jump.o"], check=True)
    subprocess.run([linker, "-static", "--gc-sections", "-o", jump, root / "crt1.o",
                    root / "jump.o", root / "libc.a"], check=True)
    check(jump)
    fallback = root / "clock-fallback"
    compile_c("tests/clock_fallback.c", fallback, "npklibc", "O2" if suite else root.name,
              "npkcee" if suite else "gcc")
    check(fallback)
    for name in ("paths", "calendar", "signals", "process", "resources", "literals", "launch", "matching"):
        reference = None
        for lib in (("glibc", "npklibc") if suite else ("glibc", "musl", "npklibc")):
            cc = "npkcee" if suite and lib == "npklibc" else "gcc"
            path = root / (name + "-" + (cc if suite else lib))
            compile_c(f"tests/{name}.c", path, lib, "O2" if suite else root.name, cc,
                      flags=["-DNPK"] if lib == "npklibc" else [])
            with tempfile.TemporaryDirectory(dir=root) as d:
                if name == "resources":
                    master, slave = pty.openpty()
                    try:
                        trace, _ = check(path, cwd=d, stdin=slave)
                    finally:
                        os.close(slave)
                        os.close(master)
                else:
                    trace, _ = check(path, cwd=d)
                if list(Path(d).iterdir()):
                    raise SystemExit(f"{path} left files in the sandbox")
            if len(trace) != (88380 if name == "calendar" else 0):
                raise SystemExit(f"{path} incomplete transcript")
            if reference is None:
                reference = trace
            if trace != reference:
                raise SystemExit(f"{path} {name} differs from glibc")
        print(f"{root} {name} passed", flush=True)


def walk(path):
    with tempfile.TemporaryDirectory(dir=path.parent) as d:
        work = Path(d)
        (work / "sub").mkdir()
        (work / "sub/.hidden").touch()
        (work / "sub/loop").symlink_to("..")
        (work / "broken").symlink_to("gone")
        names = [f"item-{i:04d}" for i in range(420)] + ["z" * 255]
        for name in reversed(names):
            (work / name).touch()
        expected = (["l broken"] + ["f " + n for n in names[:-1]] +
                    ["d sub", "f sub/.hidden", "l sub/loop", "f " + names[-1]])
        output, _ = check(path, ".", cwd=work)
        if output != ("\n".join(expected) + "\n").encode():
            raise SystemExit(f"{path} directory walk mismatch")
        _, error = check(path, "missing", status=1, cwd=work)
        if b"No such file or directory" not in error:
            raise SystemExit(f"{path} missing directory diagnostic")


def driver(path, root, linker, executable):
    with tempfile.TemporaryDirectory(dir=path.parent) as d:
        work = Path(d)
        (work / "value.h").write_text("#define VALUE 37\n")
        (work / "fixture.c").write_text(
            '#include "value.h"\nint puts(const char *);\n'
            'int main(void) { puts("compiled here"); return VALUE + EXTRA; }\n')
        args = ["-DEXTRA=5", "fixture.c"]
        source, _ = check(path, "-E", *args, cwd=work)
        if b"37 + 5" not in source or b"EXTRA" in source:
            raise SystemExit(f"{path} preprocessing mismatch {source!r}")
        check(path, "-c", *args, "-o", "fixture.o", cwd=work)
        app = work / "fixture"
        subprocess.run([linker, "-static", "--gc-sections", "-o", app, root / "crt1.o",
                        work / "fixture.o", root / "libc.a"], check=True)
        executable(app)
        output, _ = check(app, cwd=work, status=42)
        if output != b"compiled here\n":
            raise SystemExit(f"{path} compiled program mismatch")
        (work / "broken.c").write_text("int main(void) { return bad; }\n")
        _, error = check(path, "-c", "broken.c", "-o", "bad.o", cwd=work, status=1)
        if b"undefined variable" not in error or (work / "bad.o").exists():
            raise SystemExit(f"{path} compiler diagnostic mismatch {error!r}")
        return source, output, error


def applications(root, executable, suite=False):
    reference = None
    for lib in (("glibc", "npklibc") if suite else ("glibc", "musl", "npklibc")):
        cc = "npkcee" if suite and lib == "npklibc" else "gcc"
        label = cc if suite else lib
        level = "O2" if suite else root.name
        walker = root / ("walk-" + label)
        compile_c("examples/walk.c", walker, lib, level, cc)
        if lib == "npklibc":
            executable(walker)
        walk(walker)
        compiler = root / ("chibicc-" + label)
        # The upstream compiler uses its own warning policy. Keep our
        # freestanding target flags and compile the untouched translation units.
        compile_c(sorted(Path("build/chibicc").glob("*.c")), compiler, lib, level, cc, flags=["-w"])
        if lib == "npklibc":
            executable(compiler)
        trace = driver(compiler, root, "npkld" if suite else "ld.lld", executable)
        if reference is None:
            reference = trace
        if trace != reference:
            raise SystemExit(f"{compiler} output or diagnostic differs from glibc")
        print(f"{walker} and {compiler} passed", flush=True)
