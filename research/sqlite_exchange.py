"""After test.sh and suite.sh, pass one database between all nine shell builds."""
from contextlib import closing
from pathlib import Path
import random
import sqlite3
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path("tests").resolve()))
from sqlite_checks import invoke


def verify(path, model):
    with closing(sqlite3.connect(path.as_uri()+"?mode=ro", uri=True)) as db:
        rows = db.execute("SELECT id,txt,b,v FROM t ORDER BY id").fetchall()
        integrity = db.execute("PRAGMA integrity_check").fetchall()
    if integrity != [("ok",)] or rows != [(i, *model[i]) for i in sorted(model)]:
        raise SystemExit("Reopened file differs from the model")


def exercise(tmp, shells):
    def run(exe, sql):
        return invoke(exe, tmp, "-batch", "-bail", "-init", "/dev/null", "shared.db",
                      data=(sql+"\n").encode())

    path = tmp/"shared.db"
    model = {}
    rng = random.Random(609)
    if run(shells[0], "PRAGMA page_size=4096; CREATE TABLE t(id INTEGER PRIMARY KEY,txt TEXT,b BLOB,v INTEGER);"
                      "CREATE INDEX by_value ON t(v,txt);"):
        raise SystemExit("Unexpected output creating database")
    query = "PRAGMA integrity_check; SELECT id,hex(txt),hex(b),v FROM t ORDER BY id;"
    for exe in shells*2:
        sql = ["BEGIN IMMEDIATE;"]
        for _ in range(120):
            i = rng.randrange(1,321)
            v = rng.randrange(-2147483648,2147483648)
            if rng.randrange(4)==0:
                sql.append(f"DELETE FROM t WHERE id={i};")
                model.pop(i, None)
            else:
                n = rng.choice([0,1,31,127,2047,2048,2049,8193])
                text = "x"*(n-6)+"π𐐀" if n>=6 else "x"*n
                blob = rng.randbytes(rng.choice([1,2047,2048,2049,4097]))
                model[i] = (text, blob, v)
                sql.append(f"INSERT OR REPLACE INTO t VALUES({i},'{text}',x'{blob.hex()}',{v});")
        sql.extend(["SAVEPOINT trial; DELETE FROM t; ROLLBACK TO trial; RELEASE trial; COMMIT;", query])
        expected = b"ok\n"+b"".join(
            f"{i}|{text.encode().hex().upper()}|{blob.hex().upper()}|{v}\n".encode()
            for i, (text, blob, v) in sorted(model.items()))
        if run(exe, "\n".join(sql)) != expected:
            raise SystemExit(f"{exe} wrote an unexpected result")
        verify(path, model)
    for exe in shells:
        if run(exe, query) != expected:
            raise SystemExit(f"{exe} could not reproduce the final result")
    print(f"{2*len(shells)} commits, {240*len(shells)} mutations, {len(model)} rows, "
          f"{len(shells)} matching readers")


if __name__ == "__main__":
    programs = [Path("build")/level/("sqlite3-"+pair) for level in ("O0","O2")
                for pair in ("glibc-gcc","npklibc-gcc","musl-gcc","npklibc-clang")]
    programs.append(Path("build/suite/sqlite3-npklibc-npkcee"))
    for program in programs:
        if not program.is_file():
            raise SystemExit(f"Missing {program}. Run scripts/test.sh and scripts/suite.sh first.")
    with TemporaryDirectory(dir="build") as work:
        exercise(Path(work).absolute(), programs)
