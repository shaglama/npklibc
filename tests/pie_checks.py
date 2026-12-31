"""Static PIE entry without an interpreter. Keep ordinary ET_EXEC checks separate."""
from pathlib import Path
import re
import signal
import struct
import subprocess

from cc import LOCAL, MUSL, WARNINGS
from tls_checks import check, headers

PIE = ["-static", "-pie", "--no-dynamic-linker", "-z", "text", "-z", "now", "-z", "relro"]
PACK = ["-z", "pack-relative-relocs"]
DYN = struct.Struct("<QQ")


def native(path, lib, level, source="tests/pie.c"):
    args = ["gcc", *WARNINGS, "-fno-builtin", "-fPIE", "-static-pie", "-"+level]
    if lib == "glibc":
        args += ["-pthread", source]
    else:
        m = MUSL / "lib/x86_64-linux-musl"
        args += ["-nostdinc", "-isystem", MUSL / "include/x86_64-linux-musl", "-nostdlib",
                 m / "rcrt1.o", m / "crti.o", source, m / "libc.a", "-lgcc", m / "crtn.o"]
    subprocess.run([*args, "-o", path], check=True)


def link(root, obj, path, linker, flags=(), fixed=False, whole=False, extra=()):
    entry, archive = ("crt1.o", "libc.a") if fixed else ("rcrt1.o", "libc-pie.a")
    sections = ["--whole-archive"] if whole else ["--gc-sections"]
    subprocess.run([linker, *(["-static"] if fixed else PIE), *flags, "-o", path,
                    root / entry, obj, *extra, *sections, root / archive], check=True)


def inspect(path, packed):
    data = path.read_bytes()
    ph = [p for _, p in headers(path)]
    kinds = [p[0] for p in ph]
    check(data[16:18] == b"\3\0" and 3 not in kinds and kinds.count(2) == 1
          and 0x6474e552 in kinds and all(p[1] & 3 != 3 for p in ph if p[0] == 1)
          and any(p[0] == 0x6474e551 and not p[1] & 1 for p in ph), f"{path} invalid PIE headers")
    check(not subprocess.check_output(["nm", "-u", path]), f"{path} unresolved PIE symbol")
    tags = subprocess.check_output(["readelf", "-dW", path], text=True)
    check("(NEEDED)" not in tags and "(TEXTREL)" not in tags and ("(RELR)" in tags) == packed,
          f"{path} unexpected PIE dynamic tags")
    relocs = subprocess.check_output(["readelf", "-rW", path], text=True)
    check(set(re.findall(r"R_X86_64_\w+", relocs)) <= {"R_X86_64_RELATIVE"},
          f"{path} unsupported PIE relocation")


def trace(path, native_lib=False, fixed=False):
    bases = set()
    modes = {"r": (43, b"MACba"), "e": (42, b"MACba"), "q": (40, b"MQ"), "i": (41, b"M")}
    if not native_lib:
        modes["n"] = (44, b"MACba")
    if not (native_lib or fixed):
        modes["p"] = (-signal.SIGSEGV, b"M")
    for mode, (status, tail) in modes.items():
        p = subprocess.run([path, "test"], env={"MODE": mode}, capture_output=True, timeout=10)
        prefix = b"12" if native_lib else b"P12"
        start = len(prefix)
        check(p.returncode == status and not p.stderr and p.stdout.startswith(prefix)
              and p.stdout[start+8:] == tail and len(p.stdout) == start+8+len(tail),
              f"{path.name} {mode} startup or exit trace mismatch (status {p.returncode})")
        base, = struct.unpack_from("<Q", p.stdout, start)
        check(base and not base % 4096, f"{path.name} bad load address")
        bases.add(base)
    if fixed:
        check(len(bases) == 1, "fixed image changed address")
    elif Path("/proc/sys/kernel/randomize_va_space").read_text().strip() != "0":
        check(len(bases) >= 2, f"{path.name} no load address variation")


def malformed(path, packed):
    # The kernel still maps the original LOAD segments. No init function
    # may run, even if the offending entry is the last in a long table.
    data = path.read_bytes()
    ph = headers(path)
    pos, dyn = next((off, p) for off, p in ph if p[0] == 2)
    tags = {}
    for off in range(dyn[2], dyn[2]+dyn[5], DYN.size):
        tag, val = DYN.unpack_from(data, off)
        if tag == 0:
            break
        tags[tag] = (off, val)

    def file_offset(addr):
        return next(p[2]+addr-p[3] for _, p in ph if p[0] == 1 and p[3] <= addr < p[3]+p[5])

    def reject(case, *changes):
        modified = bytearray(data)
        for where, value in changes:
            struct.pack_into("<Q", modified, where, value)
        bad = path.with_name("bad-pie")
        bad.write_bytes(modified)
        bad.chmod(0o700)
        p = subprocess.run([bad, "test"], capture_output=True, timeout=5)
        check(p.returncode == 126 and not p.stdout and not p.stderr,
              f"PIE {case} must stop before callbacks with status 126")

    if packed:
        table = file_offset(tags[36][1])
        reject("RELR target", (table, 0))
        end = max(p[3]+p[6] for _, p in ph if p[0] == 1 and p[1] == 6) & ~7
        reject("bitmap past load", (table, end-8), (table+8, 3))
        # Corrupt an implicit addend in a run of 63 occupied slots.
        cursor = None
        for off in range(table, table+tags[35][1], 8):
            word, = struct.unpack_from("<Q", data, off)
            if word == (1 << 64)-1:
                reject("dense addend", (file_offset(cursor+496), (1 << 63)-1))
                break
            cursor = cursor+504 if word & 1 else word+8
        else:
            raise SystemExit("no full RELR bitmap")
        reject("RELR width", (tags[37][0]+8, 16))
        reject("RELR size", (tags[35][0]+8, 7))
        reject("RELR extent", (tags[36][0]+8, 1 << 55))
        return
    # Leave all real pointer fixups intact. Use the reserved null dynsym
    # slot as a one-word RELR stream and repurpose three unused tags.
    # Replacing the first real entry could also break a callback address,
    # masking a missing check for a bitmap with no preceding address.
    reject("leading bitmap", (tags[6][0], 36), (file_offset(tags[6][1]), 3),
           (tags[5][0], 35), (tags[5][0]+8, 8), (tags[11][0], 37), (tags[11][0]+8, 8))
    rela = file_offset(tags[7][1])
    last = rela+tags[8][1]-24
    reject("unsupported relocation", (last+8, 37))
    reject("symbol reference", (rela+8, (1 << 32)+8))
    reject("read-only destination", (rela, 64))
    reject("dynamic destination", (rela, dyn[3]))
    reject("straddling dynamic table", (last, dyn[3]-4))
    reject("destination overflow", (rela, (1 << 63)-1))
    reject("addend overflow", (rela+16, (1 << 63)-1))
    reject("RELA width", (tags[9][0]+8, 8))
    reject("RELA size", (tags[8][0]+8, tags[8][1]-1))
    if 0x6ffffff9 in tags:
        reject("RELA count", (tags[0x6ffffff9][0]+8, tags[8][1]//24+1))
    reject("RELA extent", (tags[7][0]+8, 1 << 55))
    reject("duplicate RELA", (tags[5][0], 7))
    reject("unterminated dynamic table", (pos+32, off-dyn[2]))
    reject("dynamic offset", (pos+8, dyn[2]+8))
    reject("dynamic address", (pos+16, (1 << 63)-1))
    reject("missing init array size", (tags[27][0], 5))
    reject("init array length", (tags[27][0]+8, 9))
    init = next(i for i in range(rela, last+1, 24) if DYN.unpack_from(data, i)[0] == tags[25][1])
    reject("non-code callback", (init+16, 64))
    for tag in (1, 17, 22, 23):
        reject(f"unsupported tag {tag}", (tags[5][0], tag))
    relro = next(off for off, p in ph if p[0] == 0x6474e552)
    reject("RELRO extent", (relro+40, 1 << 55))


def minimal(root, args, linker):
    # Empty arrays, no application TLS and no RELRO requested.
    path = root / "shout-pie"
    obj = root / "shout-pie.o"
    subprocess.run([*args, "examples/shout.c", "-o", obj], check=True)
    link(root, obj, path, linker, ["-z", "norelro"])
    check(subprocess.check_output([path, "static", "pie"], timeout=5) == b"STATIC PIE\n",
          "plain PIE without constructors failed")
    for flags, entry in [(PIE, "crt1.o"), (["-static"], "rcrt1.o")]:
        subprocess.run([linker, *flags, "--gc-sections", "-o", path, root / entry, obj,
                        root / "libc-pie.a"], check=True)
        p = subprocess.run([path], capture_output=True, timeout=5)
        check(p.returncode == 126 and not p.stdout and not p.stderr, f"{entry} accepted wrong ELF type")


def exercise(root, suite=False):
    level = "O2" if suite else root.name
    if not suite:
        for lib in ("glibc", "musl"):
            path = root / ("pie-"+lib)
            native(path, lib, level)
            trace(path, native_lib=True)
    for cc in (["npkcee"] if suite else ["gcc", "clang"]):
        args = [cc, *(["-std=c17"] if suite else WARNINGS), *LOCAL, "-fno-builtin",
                "-"+level, "-DNPK", "-fPIE", "-c"]
        obj = root / f"pie-{cc}.o"
        subprocess.run([*args, "tests/pie.c", "-o", obj], check=True)
        # With 8 KiB alignment GNU ld can put the TLS template and
        # .dynamic in separate RW loads under one RELRO header.
        wide = root / f"wide-pie-{cc}.o"
        image = root / f"wide-image-{cc}.o"
        subprocess.run([*args, "-DWIDE_TLS", "tests/pie.c", "-o", wide], check=True)
        subprocess.run([*args, "-DTLS_ALIGN=8192", "tests/tls_image.c", "-o", image], check=True)
        for ld in (["npkld"] if suite else ["ld.lld", "ld.bfd"]):
            path = root / f"pie-{cc}-{ld}"
            link(root, obj, path, ld, fixed=True)
            trace(path, fixed=True)
            for packed in (False, True):
                link(root, obj, path, ld, PACK if packed else [])
                inspect(path, packed)
                trace(path)
                if cc != "clang":
                    malformed(path, packed)
            # Include all archive members and discard the symbol table.
            link(root, obj, path, ld, ["-s"], whole=True)
            trace(path)
            wide_path = root / f"wide-pie-{cc}-{ld}"
            link(root, wide, wide_path, ld, PACK, extra=[image])
            check(any(p[0] == 7 and p[7] == 8192 for _, p in headers(wide_path)), "PIE TLS alignment lost")
            trace(wide_path)
            minimal(root, args, ld)
        example = root / "relocate"
        subprocess.run([*args, "examples/relocate.c", "-o", obj], check=True)
        link(root, obj, example, "npkld" if suite else "ld.lld", PACK)
        check(any(p[0] == 7 and p[5] >= 8 for _, p in headers(example)), "demo lost its TLS initializer")
        line = subprocess.check_output([example], timeout=5)
        check(re.fullmatch(rb"base 0x[0-9a-f]+  counter \+0x[0-9a-f]+  value 2\n", line),
              "relocation demo failed")
    print(f"{root} static PIE, packed relatives, TLS, lifecycle, RELRO and rejection passed")
