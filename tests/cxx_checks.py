"""Use the public headers from C++.

Every header compiles alone with g++ and clang++. The address of every listed
function links with C linkage, so no declaration is outside extern "C". A
freestanding program then calls the library."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import json
import os
import subprocess
from cc import compile_c

COMPILERS = ("g++", "clang++")
STANDARDS = ("c++11", "c++17", "c++2b")
FLAGS = ["-fno-exceptions", "-fno-rtti", "-nostdinc++"]
CHECK = ["-ffreestanding", "-nostdinc", "-Iinclude", "-Wall", "-Wextra", "-Werror", *FLAGS, "-x", "c++", "-"]
C_ONLY = {"stdatomic.h"}


def unit(cxx, flags, text, out=None):
    mode = ["-c", "-o", str(out)] if out else ["-fsyntax-only"]
    p = subprocess.run([cxx, *flags, *mode, *CHECK], input=text, capture_output=True, text=True)
    return p.stderr if p.returncode else ""


def check_headers():
    headers = sorted(str(p.relative_to("include")) for p in Path("include").rglob("*.h"))
    usable = [h for h in headers if h not in C_ONLY]
    jobs = [(cxx, ["-std=" + std, *extra], h) for cxx in COMPILERS for std in STANDARDS for extra in ([], ["-U_GNU_SOURCE"]) for h in usable]
    jobs += [(cxx, ["-std=c++17"], "\n".join(f"#include <{h}>" for h in order)) for cxx in COMPILERS for order in (usable, usable[::-1])]
    with ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
        errors = list(pool.map(lambda j: unit(j[0], j[1], j[2] + "\n" if "#" in j[2] else f"#include <{j[2]}>\nint unit;\n"), jobs))
    bad = [f"{cxx} {' '.join(flags)} {text[:60]}: {error[:400]}" for (cxx, flags, text), error in zip(jobs, errors) if error]
    for cxx in COMPILERS:
        if "needs C" not in unit(cxx, ["-std=c++17"], "#include <stdatomic.h>\n"):
            bad.append(f"{cxx}: <stdatomic.h> lacks its diagnostic")
    if bad:
        raise SystemExit("\n".join(bad))
    return len(jobs)


def check_linkage(root):
    data = json.loads(Path("roadmap/inventory.json").read_text())
    names = {}
    for d in data["declarations"]:
        hidden = d["profile"] == "c23" and "gnu" in d.get("hidden_in", ())
        if d["kind"] == "function" and d["status"] == "tested" and d["header"] not in C_ONLY and not hidden:
            names.setdefault(d["header"], set()).add(d["name"])
    text = "".join(f"#include <{h}>\n" for h in sorted(names))
    table = sorted(set().union(*names.values()))
    # Type-generic and function-like macros would hide a declaration.
    text += "".join(f"#undef {n}\n" for n in table)
    text += "extern void *const table[];\nvoid *const table[] = {\n" + "".join(f"    reinterpret_cast<void *>(&{n}),\n" for n in table) + "};\n"
    for cxx in COMPILERS:
        obj = root / f"linkage-{cxx}.o"
        error = unit(cxx, ["-std=c++2b", "-Wno-deprecated-declarations"], text, obj)
        if error:
            raise SystemExit(f"{cxx} function table: {error[:2000]}")
        undefined = subprocess.run(["nm", "-u", obj], check=True, capture_output=True, text=True).stdout.split()
        mangled = [n for n in undefined if n.startswith("_Z")]
        if mangled:
            raise SystemExit(f"{cxx}: declared outside extern \"C\": {' '.join(mangled)}")
    return len(table)


def exercise(root):
    counts = (check_headers(), check_linkage(root)) if root.name == "O0" else None
    for cxx in COMPILERS:
        for standard in ("c++11", "c++2b"):
            path = root / f"cxx-{cxx}-{standard}"
            compile_c("tests/cxx.cpp", path, "npklibc", root.name, cc=cxx, standard=standard, flags=FLAGS)
            p = subprocess.run([path.resolve()], capture_output=True, timeout=20)
            if (p.returncode, p.stdout, p.stderr) != (0, b"C++ ok\n", b""):
                raise SystemExit(f"{path} failed {p.returncode, p.stdout, p.stderr}")
    print(f"{root} C++ passed" + (f" ({counts[0]} header compiles, {counts[1]} functions with C linkage)" if counts else ""))
