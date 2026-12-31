"""Public pthread lifecycle, synchronization, resource ownership and examples."""
from collections import Counter
from pathlib import Path
import signal
import subprocess
import tempfile

from cc import compile_c


def check(ok, message):
    if not ok:
        raise SystemExit(message)


def counts(path, run):
    with tempfile.TemporaryDirectory() as tmp:
        items = [b"", b"first\nnext", b"ab\0c d\v\r\n", b"x"*8193 + b" y\n",
                 b"\t\n"*5000, b"\xff\xf0a\n", b"words\fhere", b"abc", b"more\n"]
        files = []
        expected = b""
        for i, data in enumerate(items):
            name = f"input {i}"
            (Path(tmp) / name).write_bytes(data)
            files.append(name)
            lines = data.count(b"\n")
            expected += f"{lines} {len(data.split())} {len(data)} {name}\n".encode()
        check(run(path, *files, cwd=tmp) == expected, f"{path} parallel counts or argument order")
        p = subprocess.run([path.absolute(), "missing", files[0]], cwd=tmp,
                           capture_output=True, timeout=15)
        check((p.returncode, p.stderr, p.stdout) == (1, b"missing: error 2\n", b"0 0 0 input 0\n"),
              f"{path} failed open or partial output")


def callers(suite):
    return [("npklibc", "npkcee")] if suite else [
        ("npklibc", "gcc"), ("npklibc", "clang"), ("glibc", "gcc"), ("musl", "gcc")]


def synchronization(root, executable, run, suite=False):
    level = "O2" if suite else root.name
    for lib, cc in callers(suite):
        target = lib == "npklibc"
        flags = [] if target else ["-pthread"]
        if lib != "musl":
            flags.append("-DEXPLICIT_CLOCK")
        cases = ["sync", "sync_retry", "sync_time", "sync_exit", "sync_queue", "sync_mixed"]
        if target:
            cases.append("sync_np")
        for name in cases:
            path = root / f"{name}-{lib}-{cc}"
            compile_c(f"tests/{name}.c", path, lib, level, cc, flags=flags)
            if target:
                executable(path)
            check(run(path) == b"", f"{path} synchronization")
        path = root / f"histogram-{lib}-{cc}"
        compile_c("examples/histogram.c", path, lib, level, cc, flags=flags)
        if target:
            executable(path)
        for data in (b"", b"aba\0\xff", bytes(range(256)) * 4097 + b"x" * 2049):
            expected = "".join(f"{i:02x} {n}\n" for i, n in sorted(Counter(data).items()))
            check(run(path, data=data) == expected.encode(), f"{path} byte histogram")
        print(f"{root} {lib} {cc} mutexes, once, conditions and histogram passed", flush=True)


def exercise(root, executable, run, suite=False):
    level = "O2" if suite else root.name
    for lib, cc in callers(suite):
        target = lib == "npklibc"
        flags = ["-DNPK"] if target else ["-pthread"]
        for name in ["threads", "thread_keys", "thread_exit", "pcount", "thread_limits"]:
            if name == "thread_limits" and not target:
                continue
            src = "examples" if name == "pcount" else "tests"
            path = root / f"{name}-{lib}-{cc}"
            compile_c(f"{src}/{name}.c", path, lib, level, cc, flags=flags)
            if target:
                executable(path)
            if name == "threads":
                check(run(path) == b"threads ok\n", f"{path} lifecycle")
            elif name == "thread_keys":
                check(run(path) == b"", f"{path} key reuse")
            elif name == "thread_exit":
                check(run(path) == b"MA", f"{path} initial thread exit")
                check(run(path, "join") == b"MJWA", f"{path} initial thread join and last exit")
            elif name == "pcount":
                counts(path, run)
            else:
                check(run(path, limited=True) == b"", f"{path} lifetime under memory pressure")
                run(path, "reuse", limited=True)
                run(path, "guard", status=-signal.SIGSEGV)
                small = root / f"thread_min-{cc}"
                protect = [] if suite else ["-fstack-protector-all"]
                compile_c("tests/thread_min.c", small, lib, level, cc, flags=protect)
                executable(small)
                run(small, limited=True)
        print(f"{root} {lib} {cc} pthread lifecycle, keys and parallel counts passed", flush=True)
