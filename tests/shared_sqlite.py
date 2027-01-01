"""Optional application check using a shared SQLite engine and shared libc."""
import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

from cc import LOCAL, WARNINGS
from loader_checks import build, library, program, PACK, LIBC
from sqlite_checks import FLAGS, SOURCE, shell, transactions


def exercise(root, cc, ld):
    out = root / f"shared-sqlite-{cc}"
    out.mkdir(exist_ok=True)
    for src in (SOURCE/"sqlite3.c", SOURCE/"shell.c", Path("tests/sqlite_work.c")):
        flags = WARNINGS if src.parent == Path("tests") and cc != "npkcee" else ["-std=c17"]
        if src.name == "shell.c":
            flags = [*flags, "-w"]
        build(cc, *flags, "-O2", "-fPIC", "-ftls-model=initial-exec", "-fno-builtin",
              "-U_FORTIFY_SOURCE", *LOCAL, *FLAGS, "-c", src, "-o", out/(src.stem+".o"))
    engine = out/"libsqlite3.so"
    library(ld, engine, out/"sqlite3.o", root/LIBC, runpath="$ORIGIN/..", flags=PACK)
    for stem, check in (("shell", shell), ("sqlite_work", transactions)):
        path = out/stem
        program(root, ld, path, out/(stem+".o"), engine, search="$ORIGIN:$ORIGIN/..", flags=PACK)
        with TemporaryDirectory(dir=out) as tmp:
            check(path.absolute(), Path(tmp))
        print(f"{path} shared engine and libc passed", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--suite", action="store_true", help="use the outputs of scripts/suite.sh")
    if parser.parse_args().suite:
        exercise(Path("build/suite"), "npkcee", "npkld")
    else:
        exercise(Path("build/O2"), "gcc", "ld.lld")
        exercise(Path("build/O2"), "clang", "ld.bfd")
