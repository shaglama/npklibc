"""Real PT_INTERP launches with isolated dependency trees."""
import os
from pathlib import Path
import shutil
import signal
import struct
import subprocess

from cc import LOCAL, MUSL, WARNINGS
from elf import check, headers

LOADER = "ld-npk.so.1"
LIBC = "libnpkc.so.1"
LD = ["-z", "now", "-z", "text", "-z", "relro"]
PACK = ["-z", "pack-relative-relocs"]
TRACE = b"I:42:41:24\nF"


def build(*args):
    subprocess.run(args, check=True)


def launch(path, label, output=TRACE, argument="run", library_path=None, status=0, error=b""):
    env = {"TOKEN": "ok"}
    if library_path is not None:
        env["LD_LIBRARY_PATH"] = str(library_path)
    p = subprocess.run([path.absolute(), argument], cwd=path.parent.parent, capture_output=True,
                       timeout=10, env=env)
    if p.returncode != status or p.stdout != output or p.stderr != error:
        raise SystemExit(f"loader {label} failed (status {p.returncode}, stdout {p.stdout[:64]!r}, stderr {p.stderr[:96]!r})")


def library(ld, path, *objects, soname=None, runpath=None, flags=()):
    options = ["-rpath", runpath] if runpath is not None else []
    build(ld, "-shared", *LD, *flags, "-soname", soname or path.name,
          *options, "-o", path, *objects)


def program(root, ld, path, obj, *libraries, search="$ORIGIN", flags=()):
    build(ld, "-pie", *LD, "--allow-shlib-undefined", "-dynamic-linker", (root/LOADER).absolute(),
          "-rpath", search, *flags, "-o", path, root/"dcrt1.o", obj, *libraries, root/LIBC)


def references(root, level):
    folder = root/"loader-reference"
    folder.mkdir(exist_ok=True)
    flags = ["gcc", *WARNINGS, "-"+level, "-fPIC", "-ftls-model=initial-exec"]
    for unit in ("leaf", "bridge"):
        build(*flags, "-c", f"tests/loader/{unit}.c", "-o", folder/(unit+".o"))
    leaf = folder/"libleaf.so"
    bridge = folder/"libbridge.so"
    library("ld.bfd", leaf, folder/"leaf.o")
    library("ld.bfd", bridge, folder/"bridge.o", leaf, runpath="$ORIGIN")
    lib = MUSL/"lib/x86_64-linux-musl"
    for name in ("glibc", "musl"):
        path = folder/name
        options = ["-pthread"]
        if name == "musl":
            options = ["-nostdlib", "-nostdinc", "-isystem", MUSL/"include/x86_64-linux-musl",
                       "-Wl,--dynamic-linker,"+str((lib/"libc.so").absolute()), lib/"Scrt1.o", lib/"crti.o"]
        build(*flags, "-pie", *options, "tests/loader/main.c", bridge, "-Wl,-rpath,$ORIGIN,-z,now",
              *(["-L"+str(lib), "-lc", "-lgcc", lib/"crtn.o"] if name == "musl" else []), "-o", path)
        launch(path, name)


def inspect(root):
    for file in (LOADER, LIBC):
        path = root/file
        check(path.is_file(), f"missing {file}")
        kinds = [p[0] for _, p in headers(path)]
        check(path.read_bytes()[16:18] == b"\3\0" and 3 not in kinds and 0x6474e552 in kinds,
              f"invalid {file} headers")
        check(all(p[1] & 3 != 3 for _, p in headers(path) if p[0] in (1, 0x6474e551)), f"{file} permissions")
        dyn = subprocess.check_output(["readelf", "-dW", path], text=True)
        check("(NEEDED)" not in dyn and "(TEXTREL)" not in dyn and f"[{file}]" in dyn, f"{file} host dependency")
        imports = subprocess.check_output(["nm", "-Du", path], text=True)
        expected = [] if file == LOADER else ["__npk_fini", "__npk_secure", "__npk_signal_frame", "__npk_vdso", "environ"]
        check(sorted(line.split()[-1] for line in imports.splitlines()) == expected, f"{file} unexpected imports")
    check("R_X86_64" not in subprocess.check_output(["readelf", "-rW", root/LOADER], text=True),
          "bootstrap needs relocation")


def graph(root, folder, ld, compile_obj):
    # Use separate counters at link time, hard links to one file at run time.
    objects = {name: compile_obj("graph", "-D"+name, suffix=name) for name in ("LEFT","RIGHT","COUNTER","APP")}
    counter = folder/"counter.so"
    alias = folder/"alias.so"
    left, right = folder/"left.so", folder/"right.so"
    library(ld, counter, objects["COUNTER"])
    library(ld, alias, objects["COUNTER"])
    library(ld, left, objects["LEFT"], counter, runpath="$ORIGIN")
    library(ld, right, objects["RIGHT"], left, alias, runpath="$ORIGIN")
    library(ld, left, objects["LEFT"], right, counter, runpath="$ORIGIN")
    alias.unlink()
    os.link(counter, alias)
    # GNU ld can set GNU_HASH symoffset to one for an import-only
    # object even when the last relocation references a higher index.
    importer = folder/"import.so"
    library(ld, importer, compile_obj("graph", "-DIMPORT", suffix="import"), flags=["--hash-style=gnu"])
    path = folder/"cycle"
    program(root, ld, path, objects["APP"], left, importer, search="$ORIGIN:$ORIGIN/..")
    launch(path, "cyclic graph and inode identity", b"KRLlrk")


def reject(path, label, reason, name, **kw):
    launch(path, label, b"", status=126, error=f"ld-npk: {reason}: {name}\n".encode(), **kw)


def malformed(path, leaf):
    original = leaf.read_bytes()
    ph = headers(leaf)
    dynamic = next(p for _, p in ph if p[0] == 2)
    tls = next(i for i, p in ph if p[0] == 7)
    loads = [(i, p) for i, p in ph if p[0] == 1]
    tags = {}
    for i in range(dynamic[2], dynamic[2]+dynamic[5], 16):
        k, v = struct.unpack_from("<QQ", original, i)
        if not k:
            break
        tags[k] = i, v
    rel = tags[7][1]
    roff = next(p[2]+rel-p[3] for _, p in loads if p[3] <= rel < p[3]+p[5])
    try:
        for label, off, value in [
            ("wrong class", 4, b"\1"), ("machine", 18, b"\3\0"),
            ("version", 20, b"\2"),
            ("writable code", next(i for i,p in loads if p[1] == 5)+4, struct.pack("<I", 7)),
            ("bad file offset", loads[-1][0]+8, struct.pack("<Q", 1 << 55)),
            ("oversized image", loads[-1][0]+40, struct.pack("<Q", 1 << 55)),
            ("invalid TLS alignment", tls+48, struct.pack("<Q", 3)),
            ("invalid TLS template", tls+32, struct.pack("<Q", 1 << 40)),
            ("bad string table", tags[5][0]+8, struct.pack("<Q", 1 << 55)),
            ("bad symbol width", tags[11][0]+8, struct.pack("<Q", 32)),
            ("unsupported relocation", roff+8, struct.pack("<Q", 37)),
            ("dynamic metadata target", roff, struct.pack("<Q", dynamic[3])),
            ("read-only target", roff, struct.pack("<Q", 8)),
        ]:
            changed = bytearray(original)
            changed[off:off+len(value)] = value
            leaf.write_bytes(changed)
            reject(path, label, "invalid object", leaf.name)
        leaf.write_bytes(original[:48])
        reject(path, "truncated image", "invalid object", leaf.name)
    finally:
        leaf.write_bytes(original)


def exercise(root, suite=False):
    level = "O2" if suite else root.name
    if not suite:
        references(root, level)
    inspect(root)
    for cc in (["npkcee"] if suite else ["gcc", "clang"]):
        flags = [cc, *(["-std=c17"] if suite else WARNINGS), *LOCAL, "-fno-builtin",
                 "-"+level, "-fPIC", "-ftls-model=initial-exec", "-DNPK"]
        for ld in (["npkld"] if suite else ["ld.lld","ld.bfd"]):
            folder = root/f"loader-{cc}-{ld}"
            if folder.exists():
                shutil.rmtree(folder)
            sub = folder/"deps"
            alt = folder/"alternate"
            sub.mkdir(parents=True)
            alt.mkdir()

            def compile_obj(unit, *options, suffix=""):
                obj = folder/(unit+suffix+".o")
                build(*flags, *options, "-c", "tests/loader/"+unit+".c", "-o", obj)
                return obj

            main = compile_obj("main")
            bridge, leaf = folder/"libbridge.so", sub/"libleaf.so"
            bridge_obj, leaf_obj = compile_obj("bridge"), compile_obj("leaf")
            library(ld, alt/leaf.name, compile_obj("leaf","-DVALUE=52",suffix="-alt"))
            app = folder/"program"
            search = "$ORIGIN:$ORIGIN/..:$ORIGIN/deps"
            for extra in ([], PACK):
                library(ld, leaf, leaf_obj, flags=[*extra, "--hash-style=sysv"])
                library(ld, bridge, bridge_obj, leaf, runpath="${ORIGIN}/deps",
                        flags=[*extra, "--hash-style=gnu"])
                program(root, ld, app, main, bridge, search=search, flags=extra)
                dynamic = subprocess.check_output(["readelf", "-dW", leaf], text=True)
                check(("(RELR)" in dynamic) == bool(extra), f"{ld} packed relocation selection")
                launch(app, "shared startup")
                launch(app, "RELRO", b"I", "protect", status=-signal.SIGSEGV)
                launch(app, "environment precedence", b"I:57:41:24\nF", library_path=alt.absolute())
            library(ld, leaf, leaf_obj)
            malformed(app, leaf)
            library(ld, bridge, bridge_obj, leaf)
            reject(app, "non-inherited RUNPATH", "not found", leaf.name)
            launch(app, "executable origin in environment", library_path="$ORIGIN/deps")
            program(root, ld, app, main, bridge, search=search, flags=["--disable-new-dtags"])
            launch(app, "inherited RPATH", library_path=alt.absolute())
            leaf.unlink()
            reject(app, "missing transitive dependency", "not found", leaf.name)
            library(ld, leaf, compile_obj("graph", "-DMISSING", suffix="missing"))
            reject(app, "missing symbol", "undefined symbol", "amount")
            # A slash in DT_NEEDED bypasses even a conflicting environment entry.
            library(ld, leaf, leaf_obj, soname="$ORIGIN/deps/libleaf.so")
            library(ld, bridge, bridge_obj, leaf)
            program(root, ld, app, main, bridge, search="$ORIGIN:$ORIGIN/..")
            launch(app, "direct dependency", library_path=alt.absolute())
            graph(root, folder, ld, compile_obj)
            for unit in ("price", "receipt", "quote"):
                build(*flags, "-c", f"examples/{unit}.c", "-o", folder/(unit+".o"))
            lib = folder/"libprice.so"
            library(ld, lib, folder/"price.o")
            demo = folder/"receipt"
            program(root, ld, demo, folder/"receipt.o", lib, search="$ORIGIN:$ORIGIN/..")
            launch(demo, "receipt", b"5 items, $8.00\n")
            quote = folder/"quote"
            program(root, ld, quote, folder/"quote.o", search="$ORIGIN:$ORIGIN/..")
            launch(quote, "runtime quote", b"notebook $3.25\n", "libprice.so")
            launch(quote, "missing price plugin", b"", "none.so", status=1, error=b"not found: none.so\n")
            print(f"{root} {cc} {ld} shared libc, TLS, relocations, search and cycles passed", flush=True)
