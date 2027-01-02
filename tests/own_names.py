"""ISO C leaves every name outside its headers to the program (C17 7.1.3).

One strict C17 program defines all of them itself. It must link, and the
library must keep using its own functions."""
from pathlib import Path
import json
import os
import subprocess
import sys
from cc import LOCAL

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from archive_names import C17, PREFIX, belongs_to_program  # noqa: E402

STARTUP = ("environ", "getpagesize")


def reserved():
    """The C17 functions and objects of the ledger."""
    data = json.loads(Path("roadmap/inventory.json").read_text())
    ours = {h for h, meta in data["headers"].items() if meta["standard"].startswith("C17")}
    return {d["name"] for d in data["declarations"]
            if d["header"] in ours and d["profile"] == "c17" and d["status"] == "tested"}


def bindings(path):
    found = {}
    for line in subprocess.check_output(["nm", "-P", "-g", "--defined-only", path], text=True).splitlines():
        if line and not line.endswith(":"):
            found[line.split()[0]] = line.split()[1]
    return found


def check_symbols(root, public):
    listed = {n for n in reserved() & set(public) if not n.startswith("_")}
    if listed != C17:
        raise SystemExit(f"scripts/archive_names.py and the ledger disagree about C17: {sorted(listed ^ C17)}")
    for archive, entry in (("libc.a", "crt1.o"), ("libc-pie.a", "rcrt1.o")):
        found = {**bindings(root / archive), **bindings(root / entry)}
        for name, kind in found.items():
            if belongs_to_program(name) and (kind not in "WV" or PREFIX + name not in found):
                raise SystemExit(f"{root / archive}: {name} would clash with a program's own {name}")
            if name in C17 and kind in "WV":
                raise SystemExit(f"{root / archive}: a program could replace {name} without an error")


def exercise(root):
    from run import PUBLIC
    check_symbols(root, PUBLIC)
    names = [n for n in sorted({*PUBLIC, *STARTUP}) if belongs_to_program(n)]
    for cc, mode in (("gcc", "static"), ("clang", "static"), ("clang", "pie"), ("gcc", "shared")):
        path = root / f"own-names-{cc}-{mode}"
        # The shared library reads the startup object's environ.
        mine = [n for n in names if n != "environ" or mode != "shared"]
        source = path.with_suffix(".c")
        source.write_text("int own_calls;\n" + "".join(f"int {n}(void) {{ own_calls++; return 0; }}\n" for n in mine))
        flags = {"static": ["-fno-pie"], "pie": ["-fPIE"], "shared": ["-fPIC"]}[mode]
        objects = []
        for src, extra in ((source, ["-w"]), (Path("tests/own_names.c"), ["-Wall", "-Wextra", "-Werror"])):
            objects.append(f"{path}-{src.stem}.o")
            subprocess.run([cc, "-std=c17", *LOCAL, *flags, *extra, "-fno-builtin", "-" + root.name,
                            "-c", src, "-o", objects[-1]], check=True)
        link = {"static": ["-static", root / "crt1.o", *objects, root / "libc.a"],
                "pie": ["-pie", "--no-dynamic-linker", "-z", "text", root / "rcrt1.o", *objects, root / "libc-pie.a"],
                "shared": ["-pie", "--dynamic-linker", (root / "ld-npk.so.1").resolve(), "-rpath", root.resolve(),
                           root / "dcrt1.o", *objects, root / "libnpkc.so.1"]}[mode]
        subprocess.run(["ld.lld", "-o", path, *link], check=True)
        p = subprocess.run([path.resolve()], capture_output=True, timeout=30,
                           env={"OWN": "yes", "PATH": os.environ["PATH"], "TZ": "Europe/Dublin"})
        if (p.returncode, p.stdout, p.stderr) != (0, b"own names ok\n", b""):
            raise SystemExit(f"{path} failed {p.returncode, p.stdout, p.stderr}")
    print(f"{root} own names passed ({len(names)} names defined by the program)")
