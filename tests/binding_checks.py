"""Binding, version, TLS and callback fixtures for the startup interpreter."""
from pathlib import Path
import shutil
import struct
import subprocess

from cc import LOCAL, MUSL, WARNINGS
from elf import check, headers
from loader_checks import build, library, program, launch, reject, PACK

SRC = Path("tests/binding")
TRACE = b"PIABDCMTTTxcdbai"


def compile_obj(folder, cc, level, unit, *opts, suffix="", native=False):
    obj = folder/(unit+suffix+".o")
    flags = ["-std=c17"] if cc == "npkcee" else WARNINGS
    headers = [] if native else [*LOCAL, "-DNPK"]
    build(cc, *flags, *headers, "-fno-builtin", "-"+level, "-fPIC", *opts, "-c", SRC/(unit+".c"), "-o", obj)
    return obj


def pair(folder, ld, compile, opts=(), flags=()):
    base = folder/"base.so"
    parent = folder/"parent.so"
    library(ld, base, compile("base", *opts), flags=[*flags, "-init", "boot", "-fini", "halt"])
    library(ld, parent, compile("parent", *opts), base, runpath="$ORIGIN", flags=flags)
    return base, parent


def references(root):
    folder = root/"binding-reference"
    folder.mkdir(exist_ok=True)

    def compile(*args):
        return compile_obj(folder, "gcc", root.name, *args, native=True)

    _, parent = pair(folder, "ld.bfd", compile)
    lib = MUSL/"lib/x86_64-linux-musl"
    for name in ("glibc", "musl"):
        path = folder/name
        options, tail = ["-pthread"], []
        if name == "musl":
            options = ["-nostdlib", "-nostdinc", "-isystem", MUSL/"include/x86_64-linux-musl",
                       "-Wl,--dynamic-linker,"+str((lib/"libc.so").absolute()), lib/"Scrt1.o", lib/"crti.o"]
            tail = ["-L"+str(lib), "-lc", "-lgcc", lib/"crtn.o"]
        build("gcc", *WARNINGS, "-"+root.name, *options, "-fPIC", "-pie", SRC/"events.c", parent,
              "-Wl,-rpath,$ORIGIN,-z,now,--allow-shlib-undefined", *tail, "-o", path)
        launch(path, name+" dynamic TLS", b"IABDCMxcdbai")


def damaged(app, path, cases):
    original = path.read_bytes()
    tags = {}
    loads = [h for _, h in headers(path) if h[0] == 1]
    dynamic = next(h for _, h in headers(path) if h[0] == 2)
    for i in range(dynamic[2], dynamic[2]+dynamic[5], 16):
        key, value = struct.unpack_from("<QQ", original, i)
        if not key:
            break
        tags[key] = (i+8, value)

    def offset(key):
        v = tags[key][1]
        return next(h[2]+v-h[3] for h in loads if h[3] <= v < h[3]+h[5])

    try:
        for label, pos, fmt, value in cases(tags, offset, original):
            changed = bytearray(original)
            struct.pack_into("<"+fmt, changed, pos, value)
            path.write_bytes(changed)
            reject(app, label, "invalid object", path.name)
    finally:
        path.write_bytes(original)


def callback_errors(tags, offset, data):
    yield "non-executable init", tags[12][0], "Q", 8
    yield "non-executable fini", tags[13][0], "Q", 8
    yield "partial callback", tags[27][0], "Q", 7
    yield "bad fini array", tags[26][0], "Q", 8
    yield "DSO preinit", tags[25][0]-8, "Q", 32


def tls_errors(tags, offset, data):
    for i in range(offset(7), offset(7)+tags[8][1], 24):
        if struct.unpack_from("<I", data, i+8)[0] == 17:
            yield "TLS offset outside module", i+16, "Q", 1 << 40
            yield "unknown TLS symbol", i+8, "Q", (123456 << 32) | 16
            return
    raise SystemExit("missing DTPOFF record")


def definition_errors(tags, offset, data):
    d = offset(0x6ffffffc)
    yield "definition revision", d, "H", 2
    yield "definition chain", d+16, "I", 1
    yield "definition hash", d+8, "I", 1
    yield "definition name", d+20, "I", 0xffffffff
    yield "symbol version extent", tags[0x6ffffff0][0], "Q", 1 << 48
    yield "unknown definition", offset(0x6ffffff0)+2, "H", 0x7ffe


def requirement_errors(tags, offset, data):
    n = offset(0x6ffffffe)
    yield "requirement revision", n, "H", 2
    yield "missing dependency name", n+4, "I", 0
    yield "missing version list", n+8, "I", 0
    yield "bad version count", n+2, "H", 32767
    yield "bad requirement hash", n+16, "I", 0


def events(root, folder, ld, compile, descriptors):
    app = folder/"events"
    obj = compile("events", "-DPREINIT")
    opts = ["-mtls-dialect=gnu2"] if descriptors else []
    base, parent = pair(folder, ld, compile, opts, PACK if descriptors else [])
    dyn = subprocess.check_output(["readelf", "-dW", base], text=True)
    check("(INIT)" in dyn and "(FINI)" in dyn, f"{ld} legacy callbacks missing")
    rel = subprocess.check_output(["readelf", "-rW", parent], text=True)
    kinds = ["TLSDESC"] if descriptors else ["DTPMOD64", "DTPOFF64"]
    for kind in kinds:
        check("R_X86_64_"+kind in rel, f"{ld} missing {kind}")
    program(root, ld, app, obj, parent, search="$ORIGIN:$ORIGIN/..")
    launch(app, "descriptors" if descriptors else "dynamic TLS and callback order", TRACE)
    launch(app, "immediate exit", b"PIABDCM", "quick", status=19)
    if not descriptors:
        damaged(app, base, callback_errors)
        damaged(app, parent, tls_errors)
    library(ld, parent, compile("parent", *opts, "-DEARLY"), base, runpath="$ORIGIN")
    launch(app, "exit from constructor", b"PIABDdbai", status=27)


def scope(root, folder, ld, compile):
    cost = folder/"libcost.so"
    client = folder/"client.so"
    old = folder/"plain.so"
    left, right, deep = (folder/(name+".so") for name in ("left", "right", "deep"))
    library(ld, cost, compile("version"), flags=["--version-script="+str(SRC/"version.map")])
    library(ld, client, compile("client"), cost, runpath="$ORIGIN")
    library(ld, old, compile("scope", "-DUNVERSIONED"))
    # Keep definitions across translation units so O2 cannot fold away
    # the references whose binding order this test needs to observe.
    library(ld, deep, compile("scope", "-DDEEP"), compile("scope", "-DDEEP_CALL", suffix="-deep"))
    library(ld, left, compile("scope", "-DLEFT"), compile("scope", "-DDEFS", suffix="-defs"), deep,
            runpath="$ORIGIN")
    for path, name in ((left, "offered"), (deep, "choose")):
        rel = subprocess.check_output(["readelf", "-rW", path], text=True)
        check(" "+name+" " in rel, f"{path} lost reference to {name}")
    library(ld, right, compile("scope", "-DRIGHT"))
    app = folder/"scope"
    for flags in ([], ["-DOVERRIDE"]):
        program(root, ld, app, compile("scope", *flags), left, right, old, client,
                search="$ORIGIN:$ORIGIN/..", flags=["-E"])
        launch(app, "interposition and version lookup", b"")
    damaged(app, cost, definition_errors)
    damaged(app, client, requirement_errors)
    # Preserve the SONAME and the default, but remove the old interface.
    script = folder/"new.map"
    script.write_text("COST_2 { global: price; local: *; };\n")
    newer = folder/"new.c"
    newer.write_text("int price(void) { return 42; }\n")
    build("gcc", "-fPIC", "-c", newer, "-o", folder/"new.o")
    library(ld, cost, folder/"new.o", flags=["--version-script="+str(script)])
    reject(app, "missing version despite executable override", "version not found", "COST_1")


def exercise(root, suite=False):
    if not suite:
        references(root)
    for cc in (["npkcee"] if suite else ["gcc", "clang"]):
        for ld in (["npkld"] if suite else ["ld.lld", "ld.bfd"]):
            folder = root/f"binding-{cc}-{ld}"
            if folder.exists():
                shutil.rmtree(folder)
            folder.mkdir()

            def compile(unit, *opts, suffix=""):
                return compile_obj(folder, cc, "O2" if suite else root.name, unit, *opts, suffix=suffix)

            events(root, folder, ld, compile, False)
            if cc == "gcc":
                events(root, folder, ld, compile, True)
            scope(root, folder, ld, compile)
            print(f"{root} {cc} {ld} versioned lookup, interposition, dynamic TLS and callbacks passed", flush=True)
