"""Late-loaded DSOs, independent references and real extension consumers."""
from pathlib import Path
import os
import shutil
import struct
import subprocess

from cc import LOCAL, MUSL, WARNINGS
from elf import check
from pie_checks import link
from loader_checks import build, library, program, launch, PACK
from sqlite_checks import FLAGS

SRC = Path("tests/modules")


def obj(out, cc, source, name, *extra, native=False):
    flags = ["-std=c17"] if cc == "npkcee" else WARNINGS
    level = "-O0" if out.parent.name=="O0" else "-O2"
    headers = [] if native else LOCAL
    path = out/(name+".o")
    build(cc, *flags, "-fPIC", "-fno-builtin", level,
          "-U_FORTIFY_SOURCE", *headers, *extra, "-c", source, "-o", path)
    return path


def plugins(out, cc, ld, native=False):
    def compile(name):
        return obj(out, cc, SRC/"plugin.c", name, "-D"+name.upper(), *([] if native else ["-DNPK"]), native=native)

    leaf = out/"leaf.so"
    plugin = out/"plugin.so"
    library(ld, leaf, compile("leaf"))
    library(ld, plugin, compile("plugin"), leaf, runpath="$ORIGIN", flags=[] if native else PACK)
    os.link(plugin, out/"alias.so")
    for name in ("client", "broken"):
        library(ld, out/(name+".so"), compile(name))


def references(root):
    out = root/"modules-native"
    if out.exists():
        shutil.rmtree(out)
    out.mkdir()
    plugins(out, "gcc", "ld.bfd", native=True)
    lib = MUSL/"lib/x86_64-linux-musl"
    for name in ("glibc", "musl"):
        app = out/name
        opts, end = ["-pthread"], ["-ldl"]
        if name == "musl":
            opts = ["-DMUSL", "-nostdlib", "-nostdinc", "-isystem", MUSL/"include/x86_64-linux-musl",
                    "-Wl,--dynamic-linker,"+str((lib/"libc.so").absolute()), lib/"Scrt1.o", lib/"crti.o"]
            end = ["-L"+str(lib), "-lc", "-lgcc", lib/"crtn.o"]
        build("gcc", *WARNINGS, "-fPIC", "-pie", "-"+root.name, *opts, SRC/"main.c",
              "-Wl,-E,-rpath,$ORIGIN,-z,now", *end, "-o", app)
        launch(app, name+" modules", b"LPpl" if name=="musl" else b"LPplLPpl")


def more(root, out, cc, ld):
    # Reuse the startup cycle and version fixtures in a later transaction.
    counter, left, right = (out/(name+".so") for name in ("counter", "left", "right"))
    def graph(part):
        return obj(out, cc, "tests/loader/graph.c", part, "-D"+part.upper())
    library(ld, counter, graph("counter"))
    lobj = graph("left")
    library(ld, left, lobj, counter, runpath="$ORIGIN")
    library(ld, right, graph("right"), left, counter, runpath="$ORIGIN")
    library(ld, left, lobj, right, counter, runpath="$ORIGIN")
    cost = out/"cost.so"
    library(ld, cost, obj(out, cc, "tests/binding/version.c", "cost"),
            flags=["--version-script=tests/binding/version.map"])
    library(ld, out/"customer.so", obj(out, cc, "tests/binding/client.c", "customer"), cost, runpath="$ORIGIN")
    program(root, ld, out/"more", obj(out, cc, SRC/"more.c", "more"), search="$ORIGIN:$ORIGIN/..")
    launch(out/"more", "module cycles and versions", b"KRLlrkKRLlrk")


def rejected_tls(out, ld):
    for flag, kind in (("-ftls-model=initial-exec", "TPOFF64"), ("-mtls-dialect=gnu2", "TLSDESC")):
        module = out/(kind+".so")
        source = obj(out, "gcc", SRC/"plugin.c", kind, "-DNPK", flag)
        library(ld, module, source, out/"leaf.so", runpath="$ORIGIN")
        relocs = subprocess.check_output(["readelf", "-rW", module], text=True)
        check("R_X86_64_"+kind in relocs, f"{ld} missing late {kind} test relocation")
        launch(out/"driver", "reject late "+kind, b"LPpl", module.name)


def applications(root, out, cc, ld):
    flags = ["-Ibuild/lua", "-Ibuild/sqlite"]
    lua = obj(out, cc, "build/lua/onelua.c", "lua", "-w", "-DMAKE_LIB", "-DLUA_USE_POSIX", "-DLUA_USE_DLOPEN")
    sql = obj(out, cc, "build/sqlite/sqlite3.c", "sqlite", "-w",
              *(arg for arg in FLAGS if "OMIT_LOAD_EXTENSION" not in arg))
    for name, options in (("lua", ["-DLUA_PLUGIN"]), ("sql", [])):
        library(ld, out/(name+".so"), obj(out, cc, SRC/"bonus.c", name+"-module", *flags, *options))
    app = out/"apps"
    program(root, ld, app, obj(out, cc, SRC/"apps.c", "apps", *flags), lua, sql,
            search="$ORIGIN/..", flags=["-E"])
    run = subprocess.run([app.absolute(), (out/"lua.so").absolute(), (out/"sql.so").absolute()],
                         cwd=out, capture_output=True, timeout=20, env={"LC_ALL": "C"})
    if (run.returncode, run.stdout, run.stderr) != (0, b"LlSsLlSs", b""):
        raise SystemExit(f"Lua and SQLite reload failed ({run.returncode}, {run.stdout[:64]!r}, {run.stderr[:128]!r})")
    print(f"{root} {cc} {ld} Lua and SQLite extensions loaded twice", flush=True)


def exercise(root, suite=False, apps=True):
    if not suite:
        references(root)
    for cc in (["npkcee"] if suite else ["gcc", "clang"]):
        for ld in (["npkld"] if suite else ["ld.lld", "ld.bfd"]):
            out = root/f"modules-{cc}-{ld}"
            if out.exists():
                shutil.rmtree(out)
            out.mkdir()
            source = obj(out, cc, SRC/"more.c", "static", "-DSTATIC")
            for fixed in (True, False):
                path = out/("static" if fixed else "pie")
                link(root, source, path, ld, fixed=fixed)
                launch(path, path.name+" dlfcn diagnostic", b"")
            plugins(out, cc, ld)
            app = out/"driver"
            program(root, ld, app, obj(out, cc, SRC/"main.c", "driver", "-DNPK"),
                    search="$ORIGIN:$ORIGIN/..", flags=["-E"])
            launch(app, "modules", b"LPplLPpl")
            launch(app, "resident modules", b"LPpl", "exit")
            launch(app, "nodelete", b"LPpl", "keep")
            for callback, trace in (("retain", b"LPXpl"), ("retain_quick", b"LPX"),
                                    ("retain_fork", b"LPXpl"), ("retain_key", b"LPTpl"),
                                    ("retain_tls", b"LPTpl")):
                launch(app, "module callback "+callback, trace, callback)
            # Spoil PT_DYNAMIC after the image has passed load mapping.
            damaged = bytearray((out/"plugin.so").read_bytes())
            count, = struct.unpack_from("<H", damaged, 56)
            pos = next(64+56*i for i in range(count) if struct.unpack_from("<I", damaged, 64+56*i)[0]==2)
            struct.pack_into("<Q", damaged, pos+32, 7)
            (out/"invalid.so").write_bytes(damaged)
            launch(app, "repeated module transactions", b"LPpl"*70, "repeat")
            more(root, out, cc, ld)
            if cc == "gcc":
                rejected_tls(out, ld)
            print(f"{root} {cc} {ld} module lookup, errors, TLS and reload passed", flush=True)
            if apps and (suite or (root.name=="O2" and cc=="gcc" and ld=="ld.lld")):
                applications(root, out, cc, ld)
