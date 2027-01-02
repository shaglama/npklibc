"""Check documented edge rules on npklibc, glibc and musl from one source."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import subprocess
from cc import compile_c, LOCAL

TESTS = ("config", "emitted", "format", "memory", "order", "process", "streams", "threads", "xsi")
FLAGS = ["-D_GNU_SOURCE", "-DCHECK_NPK"]
HOSTED = {"emitted": ["-fhosted", "-fbuiltin", "-O2"]}  # the compiler may call the library


def check(path, name):
    """Use a normal environment: these programs start shells and children."""
    try:
        p = subprocess.run([Path(path).absolute()], capture_output=True, timeout=120,
                           env={"PATH": "/usr/bin:/bin", "TZ": "UTC0", "LC_ALL": "C"})
    except subprocess.TimeoutExpired as e:
        raise SystemExit(f"{path} did not finish: {e.stderr!r}")
    if p.returncode or p.stderr or p.stdout != f"{name} ok\n".encode():
        raise SystemExit(f"{path} exited {p.returncode}: {p.stdout!r} {p.stderr!r}")


def static(root, name, lib, cc):
    flags = ["-D_GNU_SOURCE", *(["-pthread"] if lib != "npklibc" else []),
             "-DCHECK_" + {"npklibc": "NPK", "glibc": "GLIBC", "musl": "MUSL"}[lib], *HOSTED.get(name, [])]
    path = root / f"rules-{name}-{lib}-{cc}"
    compile_c(f"tests/rules/{name}.c", path, lib, root.name, cc=cc, flags=flags)
    check(path, name)


def moved(root, name, cc, shared):
    """Link the same program as a static PIE or against the shared library."""
    path = root / f"rules-{name}-{cc}-{'shared' if shared else 'pie'}"
    obj = path.with_suffix(".o")
    subprocess.run([cc, "-std=c17", *LOCAL, "-Wall", "-Wextra", "-Werror", "-fno-builtin", "-U_FORTIFY_SOURCE",
                    "-" + root.name, "-fPIC" if shared else "-fPIE", *FLAGS, *HOSTED.get(name, []),
                    "-c", f"tests/rules/{name}.c", "-o", obj], check=True)
    link = ["ld.lld", "-pie", "-z", "text", "-z", "now", "-z", "relro", "--gc-sections", "-o", path]
    if shared:
        link += ["--dynamic-linker", (root / "ld-npk.so.1").resolve(), "-rpath", root.resolve(),
                 root / "dcrt1.o", obj, root / "libnpkc.so.1"]
    else:
        link += ["--no-dynamic-linker", root / "rcrt1.o", obj, root / "libc-pie.a"]
    subprocess.run(link, check=True)
    check(path, name)


def exercise(root):
    with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
        jobs = []
        for name in TESTS:
            for lib, cc in (("npklibc", "gcc"), ("npklibc", "clang"), ("glibc", "gcc"), ("musl", "gcc")):
                jobs.append(pool.submit(static, root, name, lib, cc))
            jobs.append(pool.submit(moved, root, name, "clang", False))
            jobs.append(pool.submit(moved, root, name, "gcc", True))
        for job in jobs:
            job.result()
    print(f"{root} rules passed ({len(TESTS)} programs on three libraries, static, PIE and shared)")
