"""Static ELF TLS, private thread records, stack checks and destructor lifetime."""
import signal
import struct
import subprocess

from cc import compile_c, LOCAL

PHDR = struct.Struct("<II6Q")
WORKER = ["tests/tls.c", "tests/tls_image.c"]


def check(ok, message):
    if not ok:
        raise SystemExit(message)


def headers(path):
    data = path.read_bytes()
    start, = struct.unpack_from("<Q", data, 32)
    size, count = struct.unpack_from("<HH", data, 54)
    check(size == PHDR.size, f"{path} unexpected ELF64 program headers")
    return [(pos, PHDR.unpack_from(data, pos)) for pos in range(start, start+size*count, size)]


def image(path):
    segments = [ph for _, ph in headers(path) if ph[0] == 7]
    check(len(segments) == 1, f"{path} expected a single PT_TLS")
    return segments[0][5:]  # filesz, memsz, align


def malformed(path, run):
    # Only modify copies in the build tree. The kernel maps the unchanged
    # PT_LOAD segments. crt1 must reject each TLS header before entering main.
    entries = headers(path)
    pos, ph = next(entry for entry in entries if entry[1][0] == 7)
    other = next(offset for offset, entry in entries if entry[0] in (6, 0x6474e552))  # PHDR or RELRO
    for case, fields in {
        "oversized-file": {5: ph[6]+1},
        "bad-alignment": {7: 3},
        "unmapped": {3: 4096},
        "wrong-file-offset": {2: ph[2]+1},
        "exhaustion": {6: 64 << 20},
        "duplicate": {},
    }.items():
        target = path.with_name("tls-bad-" + case)
        data = bytearray(path.read_bytes())
        changed = list(ph)
        for field, value in fields.items():
            changed[field] = value
        PHDR.pack_into(data, pos if fields else other, *changed)
        target.write_bytes(data)
        target.chmod(0o700)
        check(run(target, status=126, limited=True) == b"", f"{target} reached main")


def teardown(path, run):
    for args, status, expected in [([], 0, b"T+DA"), (["exit"], 3, b"T+DA"),
                                   (["quick"], 4, b"Q"), (["immediate"], 5, b"")]:
        check(run(path, *args, status=status) == expected, f"{path} TLS teardown {args}")


def exercise(root, executable, run, suite=False):
    level = "O2" if suite else root.name
    flags = ["-DTLS_ALIGN=8192"]
    obj = root / "tls-clone.o"
    subprocess.run(["npkasm" if suite else "nasm", "-f", "elf64", "tests/tls_clone.asm",
                    "-o", obj], check=True)
    for cc in (["npkcee"] if suite else ["gcc", "clang"]):
        path = root / ("tls-workers-" + cc)
        compile_c(WORKER, path, "npklibc", level, cc, flags=["-DNPK", *flags], extra_objects=[obj])
        executable(path)
        n, size, alignment = image(path)
        check(0 < n < size and alignment == 8192, f"{path} mixed TLS image")
        check(run(path, limited=True) == b"", f"{path} worker output")
        run(path, "stack", status=125)
        if cc == "gcc":
            malformed(path, run)
        for mode, shape in [("EMPTY", None), ("DATA_ONLY", (3, 3, 1)), ("BSS_ONLY", (0, 2051, 64))]:
            path = root / ("tls-" + cc + "-" + mode.lower())
            protect = [] if suite else ["-fstack-protector-all"]
            compile_c("tests/tls_layout.c", path, "npklibc", level, cc, flags=["-D"+mode, *protect])
            executable(path)
            if shape:
                check(image(path) == shape, f"{path} unexpected TLS segment")
            else:
                check(all(ph[0] != 7 for _, ph in headers(path)), f"{path} unexpected PT_TLS")
            check(run(path, limited=True) == b"", f"{path} layout or reclamation")
            run(path, "guard", status=-signal.SIGSEGV)
            run(path, "memory")
            if not suite:
                run(path, "canary", status=125)
        path = root / ("tls-teardown-" + cc)
        compile_c("tests/tls_exit.c", path, "npklibc", level, cc, flags=["-DNPK"])
        executable(path)
        teardown(path, run)
    linker = "npkld" if suite else "ld.lld"
    for cc in ("gcc", "clang"):
        path = root / ("tls-cpp-" + cc)
        subprocess.run([cc, "-std=c++17", "-"+level, *LOCAL, "-fno-builtin", "-fno-rtti",
                        "-fno-exceptions", "-c", "examples/tls.cpp", "-o", path.with_suffix(".o")],
                       check=True)
        subprocess.run([linker, "-static", "--gc-sections", "-o", path, root / "crt1.o",
                        path.with_suffix(".o"), root / "libc.a"], check=True)
        executable(path)
        check(run(path) == b"OK\n", f"{path} C++ thread_local destructors")
    if not suite:
        for lib in ("glibc", "musl"):
            path = root / ("tls-workers-" + lib)
            compile_c(WORKER, path, lib, level, flags=["-pthread", "-fuse-ld=lld", *flags])
            check(run(path) == b"", f"{lib} pthread reference")
        path = root / "tls-teardown-glibc"
        compile_c("tests/tls_exit.c", path, "glibc", level)
        teardown(path, run)
    print(f"{root} static TLS images, guards, worker isolation and destructor order passed")
