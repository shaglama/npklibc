"""Pinned static Lua interpreter, language suite and byte-for-byte I/O tests."""
from collections import Counter
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
from cc import compile_c

LUA = Path("build/lua")
ENV = {"LC_ALL": "C", "TZ": "UTC0", "PATH": "/usr/bin:/bin",
       "LUA_PATH": "./?.lua;./?/init.lua", "LUA_CPATH": "./?.so"}
FILES = """main gc db calls tpack attrib gengc locals constructs code big cstack
nextvar pm utf8 api events vararg closure coroutine goto errors math sort bitwise
verybig files""".split()


def build(root, lib, cc="gcc", internal=False):
    level = root.name if root.name in ("O0", "O2") else "O2"
    suffix = "internal" if internal else f"{lib}-{cc}"
    path = root / ("lua-" + suffix)
    flags = ["-DLUA_USE_POSIX", '-DLUA_TMPNAMTEMPLATE="./lua_XXXXXX"']
    if internal:
        # ltests.h changes the allocator and interpreter configuration.
        flags.append('-DLUA_USER_H="ltests.h"')
        source = sorted(LUA.glob("l*.c"))
    else:
        flags.append("-DLUA_COMPAT_5_3")
        source = LUA / "onelua.c"
    compile_c(source, path, lib, level, cc, flags=flags)
    return path


def run(path, folder, args, data=b"", timeout=15):
    return subprocess.run([path.absolute(), *args], cwd=folder, env=ENV, input=data,
                          capture_output=True, timeout=timeout)


def unlocked(root, lib, cc, executable):
    path = root / f"unlocked-{lib}-{cc}"
    flags = ["-Wl,-u,_IO_wfile_doallocate"] if lib == "glibc" else []
    compile_c("tests/unlocked.c", path, lib, "O2" if cc == "npkcee" else root.name, cc, flags=flags)
    if lib == "npklibc":
        executable(path)
    data = bytes(range(256)) * 33
    p = run(path, root, [], data)
    if (p.returncode, p.stdout, p.stderr) != (0, data, b""):
        raise SystemExit(f"{path} unlocked byte stream failed ({p.returncode}) {p.stderr[:200]!r}")


def command_line(path, folder):
    p = run(path, folder, ["-v"])
    if p.returncode or p.stderr or not p.stdout.startswith(b"Lua 5.4.7  Copyright"):
        raise SystemExit(f"{path} unexpected interpreter version")
    p = run(path, folder, ["-e", "io.stderr:write('done'); os.exit(29, true)"])
    if (p.returncode, p.stdout, p.stderr) != (29, b"", b"done"):
        raise SystemExit(f"{path} exit status or diagnostic failed")
    p = run(path, folder, ["-"], b"return )\n")
    if p.returncode != 1 or p.stdout or b"stdin:1: unexpected symbol" not in p.stderr:
        raise SystemExit(f"{path} invalid stdin program accepted or misreported")

    (folder / "helper.lua").write_text("return function(s) return s:reverse() end\n")
    lines = [(b"\x00\xffabc" * size)[:size-1] + b"\n" for size in (2047, 2048, 2049, 16384)]
    (folder / "input.bin").write_bytes(b"".join(lines))
    p = run(path, folder, ["-l", "helper", Path("tests/lua_io.lua").absolute(), "input.bin", "copy.bin"])
    if (p.returncode, p.stdout, p.stderr) != (0, b"217.50\n", b""):
        raise SystemExit(f"{path} Lua module or I/O failure ({p.returncode}) {p.stderr[:300]!r}")
    if (folder / "copy.bin").read_bytes() != b"".join(line[::-1] for line in lines):
        raise SystemExit(f"{path} Lua binary line copies differ")

    for data in (b"", b"Nitpick\n", bytes(range(256))*129 + b"\xff"):
        counts = Counter(data)
        rows = [f"{byte:02X}\t{counts[byte]}\n" for byte in sorted(counts)]
        expected = ("".join(rows) + f"total\t{len(data)}\n").encode()
        p = run(path, folder, [Path("examples/bytes.lua").absolute()], data)
        if (p.returncode, p.stdout, p.stderr) != (0, expected, b""):
            raise SystemExit(f"{path} byte histogram failed on {len(data)} bytes")


def language(path, folder, lib, large=False, internal=False):
    cwd = folder / "testes"
    shutil.copytree(LUA / "testes", cwd)
    setup = "_port=true" if large else "_port=true; _soft=true"
    if lib == "musl":
        # musl can accept pt_BR but retain a dot. literals.lua assumes a comma
        # whenever the locale name succeeds. Report the native result first.
        setup += """
local set = os.setlocale
print("musl pt_BR probe", set("pt_BR"), tonumber("3,4"))
assert(set("C"))
os.setlocale = function(name, category)
  if name == "pt_BR" or name == "ptb" then return nil end
  return set(name, category)
end
"""
    p = run(path, cwd, ["-e", setup, "all.lua"], timeout=240)
    log = path.with_suffix(".log")
    omissions = [
        "main.lua and host-specific cases: _port skips shell and platform assumptions",
        "lib1.so lib11.so lib2.so lib21.so lib2-v2.so: no dynamic loader",
        "heavy.lua: standalone resource exhaustion test outside all.lua",
    ]
    if not large:
        omissions.append("big.lua and stress cases: _soft bounds memory and run time")
    if not internal:
        omissions.append("T (including code.lua and api.lua): separate ltests.h build")
    if lib == "musl":
        omissions.append("pt_BR and ptb: musl may accept names without comma decimals")
    header = "\n".join("Skipped " + line for line in omissions) + "\n--- stdout ---\n"
    log.write_bytes(header.encode() + p.stdout + b"\n--- stderr ---\n" + p.stderr)
    if p.returncode:
        raise SystemExit(f"{path} all.lua failed ({p.returncode}), see {log} {p.stderr[-400:]!r}")
    out = p.stdout.decode(errors="replace")
    labels = re.findall(r"^\*{5} FILE '(\w+)\.lua'\*{5}$", out, re.M)
    if labels != [name for name in FILES if large or name != "big"]:
        raise SystemExit(f"{path} incomplete Lua file sequence in {log}")
    markers = ["testing strings and string library", "testing scanner", "testing require",
               "testing UTF-8 library", "testing i/o", "testing date/time", "64-bit integers, 64-bit floats",
               "final OK !!!", ">>> closing state <<<"]
    if large:
        markers += ["testing large tables", "testing large programs (>64k)", "testing large files (> BUFSIZ)"]
    if internal:
        markers += ["testing code generation and optimizations", "testing C API", "testing panic function"]
    for marker in markers:
        if marker not in out:
            raise SystemExit(f"{path} missing {marker!r} in {log}")
    if (b"#This is an expected warning" not in p.stderr or b"#This is another one" not in p.stderr
            or b"SHOULD NOT APPEAR" in p.stderr):
        raise SystemExit(f"{path} Lua warning routing failed in {log}")
    print(f"{path} passed all.lua ({len(labels)} file labels, portable, _soft={not large})", flush=True)


def exercise(root, executable, suite=False):
    targets = [("npklibc", "npkcee")] if suite else [
        ("npklibc", "gcc"), ("npklibc", "clang"), ("glibc", "gcc"), ("musl", "gcc")]
    for lib, cc in targets:
        unlocked(root, lib, cc, executable)
    for lib, cc in targets:
        path = build(root, lib, cc)
        if lib == "npklibc":
            executable(path)
        with tempfile.TemporaryDirectory(dir=root) as tmp:
            command_line(path, Path(tmp))
            language(path, Path(tmp), lib, large=root.name == "O2" and cc == "gcc")
    if root.name == "O2":
        path = build(root, "npklibc", internal=True)
        executable(path)
        with tempfile.TemporaryDirectory(dir=root) as tmp:
            language(path, Path(tmp), "npklibc", internal=True)
