"""Uncommon but valid libraries, compared with glibc and musl where they agree."""
import os
import shutil
import struct
import subprocess

from cc import LOCAL, MUSL, WARNINGS
from elf import check, headers
from loader_checks import build, library, program

SRC = "tests/loader/edges.c"
MANY = range(30)


def step(app, label, expected, *steps, error=b"", status=0, path=None, cwd=None):
    env = {} if path is None else {"LD_LIBRARY_PATH": path}
    p = subprocess.run([app.absolute(), *steps], cwd=cwd or app.parent, env=env, capture_output=True, timeout=10)
    if (p.returncode, p.stdout, p.stderr) != (status, expected, error):
        raise SystemExit(f"loader edge {app} {label} failed (status {p.returncode}, stdout {p.stdout[:160]!r}, "
                         f"stderr {p.stderr[:160]!r}, expected {expected!r})")


def libraries(out, ld, compile):
    def lib(name, *defines, needs=(), run=None, flags=(), soname=None):
        path = out/(name+".so")
        library(ld, path, compile(name, *defines), *needs, soname=soname, runpath=run, flags=flags)
        return path

    used = lib("used", "-DEVENT='B'", "-DVALUE=5")
    lib("user", '-DHOLD="used.so"', needs=[used], run="$ORIGIN")
    lib("self", '-DHOLD="self.so"', "-DVALUE=7")
    lib("one", "-DSHARED='1'")
    lib("two", "-DSHARED='2'")
    last = lib("last", "-DVALUE=3")
    middle = lib("middle", "-DVALUE=2", "-DNEXT")
    lib("group", "-DVALUE=1", needs=[middle, last], run="$ORIGIN")
    lib("dollar", "-DVALUE=8")
    for name in ("$x", "$ORIGINAL", "${x"):
        shutil.copy(out/"dollar.so", out/(name+".so"))
    # The dependency is named by its absolute path and has no SONAME.
    script = out/"odd.map"
    script.write_text("ZZZZZW9p { global: value; local: *; };\n")
    build(ld, "-shared", "--version-script", script, "-o", out/"plain.so", compile("plain", "-DVALUE=4"))
    build(ld, "-shared", "-soname", "versioned.so", "-o", out/"versioned.so",
          compile("versioned", "-DNEXT", '-DHOLD="./plain.so"'), (out/"plain.so").absolute())
    for style in ("sysv", "gnu"):
        odd = lib("odd-"+style, "-DVALUE=6", "-Dvalue=ZZZZZW9p", flags=["--hash-style="+style])
        lib("carry-"+style, "-DCARRY", needs=[odd], run="$ORIGIN")
    near = out/"near"
    near.mkdir()
    library(ld, near/"beside.so", compile("beside"))
    library(ld, near/"origin.so", compile("origin", "-DLATER"), runpath="$ORIGIN")
    for flag in ("nodelete", "nodlopen", "global", "interpose", "initfirst", "nodefaultlib"):
        lib(flag, "-DEVENT='F'", "-DVALUE=9", flags=["-z", flag])


def importer(out, ld, cc, opts):
    """Many versioned imports, no exports and only a GNU hash table."""
    def source(name, body):
        (out/(name+".c")).write_text(body)
        build(cc, *opts, "-c", out/(name+".c"), "-o", out/(name+".o"))
        return out/(name+".o")

    many = out/"many.so"
    (out/"many.map").write_text("MANY_1 { global: f*; local: *; };\n")
    library(ld, many, source("many", "".join(f"int f{i}(void) {{ return {i}; }}\n" for i in MANY)),
            flags=["--version-script", out/"many.map"])
    calls = "".join(f"extern int f{i}(void);\n" for i in MANY)
    body = calls+"extern int seen;\n__attribute__((constructor)) static void sum(void) { seen="+"+".join(f"f{i}()" for i in MANY)+"; }\n"
    library(ld, out/"importer.so", source("importer", body), many, runpath="$ORIGIN", flags=["--hash-style=gnu"])
    library(ld, out/"seen.so", source("seen", "int seen; int total(void) { return seen; }\n"))


def unique(out, ld):
    """GCC gives the static of an inline function STB_GNU_UNIQUE binding."""
    (out/"unique.cpp").write_text("inline int &count() { static int n=41; return n; }\n"
                                  'extern "C" int value() { return ++count(); }\n')
    build("g++", "-std=c++17", "-fPIC", "-ffreestanding", "-fno-exceptions", "-fno-rtti", "-fno-stack-protector",
          "-c", out/"unique.cpp", "-o", out/"unique.o")
    library(ld, out/"unique.so", out/"unique.o")
    check(" UNIQUE " in subprocess.check_output(["readelf", "-sW", out/"unique.so"], text=True), "no unique symbol")


def common(out, app, musl=False, gnu=True):
    """Cases with one answer. Musl keeps every library loaded."""
    step(app, "nested close in a destructor", b"BT+"+(b"-yt5b" if musl else b"t5b-n"), "+user.so", "-", "?used.so")
    step(app, "library closing itself", b"T+-"+b"t7", "+self.so", "-")
    step(app, "constructor bound to another library", b"1+1+", "*one.so", "+two.so")
    step(app, "imports without exports", b"++435", "*seen.so", "+importer.so", "@total")
    step(app, "SysV hash carry", b"+6", "+carry-sysv.so", "=carry")
    step(app, "GNU hash of the same name", b"+6", "+carry-gnu.so", "=carry")
    step(app, "second path to a versioned library", b"+T+4t4", "+./plain.so", "+versioned.so", "=value")
    step(app, "next in the group", b"+3", "+group.so", "=next")
    step(app, "empty library path", b"!", "+origin.so", path="", cwd=out/"near")
    step(app, "NODEFLIB", b"F+f", "+nodefaultlib.so")
    if gnu:
        step(app, "unique symbol", b"+42", "+unique.so", "=value")
    if not musl:
        step(app, "origin after chdir", b"+1", "+./near/origin.so", "/..", "=later")
        step(app, "empty path component", b"+", "+origin.so", path=":", cwd=out/"near")
        step(app, "NODELETE", b"F+-yf", "+nodelete.so", "-", "?nodelete.so")
        step(app, "NODLOPEN", b"!", "+nodlopen.so")
        for name in ("$x", "$ORIGINAL", "${x"):
            step(app, "dollar sign in "+name, b"+8", f"+./{name}.so", "=value")


def startup(out, link, musl=False, npk=False):
    """Flags that change the startup order."""
    used, front, first = (out/(n+".so") for n in ("used", "interpose", "initfirst"))
    app = link("order", first, used) # unmarked siblings would start with the last one
    # The GNU ld manual also puts its finalizers last. Glibc runs them in the usual order.
    step(app, "INITFIRST", b"FB9fb" if not (musl or npk) else b"FB9bf", "@value")
    app = link("front", used, front)
    step(app, "INTERPOSE", b"BF5fb" if musl else b"FB9bf" if npk else b"FB5bf", "@value")
    app = link("names", out/"one.so", out/"two.so")
    step(app, "constructors with one name", b"11")


def references(root):
    out = root/"edges-native"
    if out.exists():
        shutil.rmtree(out)
    out.mkdir()
    opts = [*WARNINGS, "-"+root.name, "-fPIC"]

    def compile(name, *defines):
        build("gcc", *opts, *defines, "-c", SRC, "-o", out/(name+".o"))
        return out/(name+".o")

    libraries(out, "ld.bfd", compile)
    importer(out, "ld.bfd", "gcc", opts)
    unique(out, "ld.bfd")
    lib = MUSL/"lib/x86_64-linux-musl"
    for name in ("glibc", "musl"):
        start, end = [], ["-ldl"]
        if name == "musl":
            start = ["-nostdlib", "-nostdinc", "-isystem", MUSL/"include/x86_64-linux-musl",
                     "-Wl,--dynamic-linker,"+str((lib/"libc.so").absolute()), lib/"Scrt1.o", lib/"crti.o"]
            end = ["-L"+str(lib), "-lc", "-lgcc", lib/"crtn.o"]

        def link(case, *libs):
            path = out/(name+"-"+case)
            build("gcc", *opts, "-pie", *start, "-DDRIVER", SRC, "-Wl,--no-as-needed", *libs,
                  "-Wl,-rpath,$ORIGIN,-z,now", *end, "-o", path)
            return path

        common(out, link("plain"), musl=name == "musl")
        startup(out, link, musl=name == "musl")


def wild_tag(out):
    """Set the top byte of one d_tag."""
    data = bytearray((out/"dollar.so").read_bytes())
    at = next(h[2] for _, h in headers(out/"dollar.so") if h[0] == 2)
    data[at+7] = 0x80
    (out/"wild.so").write_bytes(data)


def npk(out, app, link):
    def refused(label, reason, *steps, before=b"", name=None):
        step(app, label, before+b"!"+reason.encode()+b": "+(name or steps[-1][1:]).encode(), *steps, ".")

    refused("top bit in a tag", "invalid object", "+wild.so")
    refused("NODLOPEN text", "not available to dlopen", "+nodlopen.so")
    refused("literal dollar text", "not found", "+./$y.so")
    step(app, "GLOBAL", b"F+9f-!", "+global.so", "@value", "-", "@value")
    step(app, "INTERPOSE in a module", b"B+F+5f-+-b-", "*used.so", "*interpose.so", "@value", "-", "+used.so", "-", "-")
    # The executable and libc leave room for 62 more.
    for i in range(63):
        shutil.copy(out/"dollar.so", out/f"copy{i}.so")
        data = bytearray((out/f"copy{i}.so").read_bytes())
        pos = data.index(b"dollar.so\0")
        data[pos:pos+9] = b"copy%02d.so" % i
        (out/f"copy{i}.so").write_bytes(data)
    refused("object limit", "too many objects", *(f"+./copy{i}.so" for i in range(63)), before=b"+"*62)
    for i in range(63):
        (out/f"copy{i}.so").unlink()


def exercise(root, suite=False):
    if not suite:
        references(root)
    for cc in (["npkcee"] if suite else ["gcc", "clang"]):
        for ld in (["npkld"] if suite else ["ld.lld", "ld.bfd"]):
            out = root/f"edges-{cc}-{ld}"
            if out.exists():
                shutil.rmtree(out)
            out.mkdir()
            opts = [*(["-std=c17"] if suite else WARNINGS), *LOCAL, "-fno-builtin",
                    "-O2" if suite else "-"+root.name, "-fPIC"]

            def compile(name, *defines):
                build(cc, *opts, *defines, "-c", SRC, "-o", out/(name+".o"))
                return out/(name+".o")

            def link(case, *libs):
                program(root, ld, out/case, compile(case, "-DDRIVER"), *libs, search="$ORIGIN:$ORIGIN/..")
                return out/case

            libraries(out, ld, compile)
            importer(out, ld, cc, opts)
            if not suite:
                unique(out, ld)
            wild_tag(out)
            app = link("plain")
            common(out, app, gnu=not suite)
            startup(out, link, npk=True)
            npk(out, app, link)
            print(f"{root} {cc} {ld} uncommon libraries, flags and paths passed", flush=True)
