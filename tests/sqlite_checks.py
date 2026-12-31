"""Build the pinned SQLite engine once per caller and link the CLI and tests to it."""
from pathlib import Path
from select import select
import sqlite3
import subprocess
from tempfile import TemporaryDirectory

import pie_checks
from cc import LOCAL, MUSL, compile_c

SOURCE = Path("build/sqlite")
FLAGS = ["-Ibuild/sqlite", "-D_GNU_SOURCE", "-DSQLITE_OMIT_LOAD_EXTENSION=1",
         "-DSQLITE_THREADSAFE=1", "-DSQLITE_ENABLE_FTS5", "-DSQLITE_ENABLE_RTREE",
         "-DSQLITE_ENABLE_DBSTAT_VTAB", "-DSQLITE_ENABLE_MATH_FUNCTIONS",
         "-DHAVE_PREAD=1", "-DHAVE_PWRITE=1", "-DHAVE_FDATASYNC=1", "-DHAVE_UTIME=1",
         "-DHAVE_FCHMOD=1", "-DHAVE_FCHOWN=1", "-DHAVE_READLINK=1", "-DHAVE_LSTAT=1",
         "-DHAVE_LOCALTIME_R=1", "-DHAVE_GMTIME_R=1", "-DHAVE_ISNAN=1"]


def engine(root, lib, cc="gcc"):
    level = "O2" if cc=="npkcee" else root.name
    obj = root/f"sqlite-engine-{lib}-{cc}.o"
    headers = [*LOCAL, "-fPIE"] if lib=="npklibc" else []
    if lib=="musl":
        headers = ["-nostdinc", "-isystem", MUSL/"include/x86_64-linux-musl"]
    subprocess.run([cc, "-std=c17", "-"+level, "-fno-builtin", "-U_FORTIFY_SOURCE",
                    *headers, *FLAGS, "-c", SOURCE/"sqlite3.c", "-o", obj], check=True)
    return obj


def build(root, lib, cc, executable):
    obj = engine(root, lib, cc)
    level = "O2" if cc=="npkcee" else root.name
    cli = root/f"sqlite3-{lib}-{cc}"
    work = root/f"sqlite_work-{lib}-{cc}"
    # Keep the project's strict warning policy on our own callers.
    flags = [*FLAGS, "-w"]
    if lib=="npklibc":
        flags.append("-fPIE")
    compile_c(SOURCE/"shell.c", cli, lib, level, cc, flags=flags, extra_objects=[obj])
    compile_c("tests/sqlite_work.c", work, lib, level, cc, flags=FLAGS, extra_objects=[obj])
    for path in (cli, work):
        if lib=="npklibc":
            executable(path)
        symbols = subprocess.check_output(["nm","-P",path],text=True)
        if any(line.split()[0] in ("sqlite3_load_extension","sqlite3_enable_load_extension")
               for line in symbols.splitlines() if line):
            raise SystemExit(f"{path} exports extension loading")
    return cli.absolute(),work.absolute()


def environment(tmp):
    return {"LC_ALL":"C","TZ":"UTC","HOME":str(tmp.absolute()),"SQLITE_TMPDIR":str(tmp.absolute())}


def invoke(path, tmp, *args, data=b"", status=0, error=b""):
    p = subprocess.run([path.absolute(), *args], cwd=tmp, input=data, capture_output=True,
                       env=environment(tmp), timeout=30)
    if p.returncode!=status or (error not in p.stderr if error else p.stderr):
        raise SystemExit(f"{path.name} {args} exited {p.returncode}, expected {status}. stderr {p.stderr[:300]!r}")
    return p.stdout


def interfaces(root, lib, cc, executable):
    level = "O2" if cc=="npkcee" else root.name
    for name in (["sqlite_os","accounts"] if lib=="npklibc" else ["sqlite_os"]):
        path = root/f"{name}-{lib}-{cc}"
        compile_c(f"tests/{name}.c",path,lib,level,cc)
        if lib=="npklibc":
            executable(path)
        with TemporaryDirectory(dir=root) as temp:
            tmp = Path(temp)
            (tmp/"accounts").write_text(
                "# comment\nbad:x:12z:34::/bad:/bin/sh\nbad:x:4294967296:0::/:/bin/sh\n"
                "bad:x:1234:0:truncated\nbad:x:1:-1::/:/bin/sh\nbad:x:1:4294967296::/:/bin/sh\n"
                "bad:x:1234:0::/:/bin/sh:extra\nalice:x:1234:5678:Alice #1:/demo:/bin/false\n"
                "bob::4000000000:42::/home/bob:/bin/sh")
            if invoke(path,tmp):
                raise SystemExit(f"{path.name} unexpected output")


def shell(cli,tmp):
    def query(statement, expected, db=":memory:", error=b""):
        result = invoke(cli,tmp,"-batch","-bail","-init","/dev/null",db,
                        data=statement, status=1 if error else 0, error=error)
        if result!=expected:
            raise SystemExit(f"{cli.name} SQL output {result[:160]!r}, expected {expected[:160]!r}")

    query(Path("examples/inventory.sql").read_bytes(),
          b"eraser|8|$6.00\nnotebook|6|$19.50\npencil|11|$5.50\ntotal|25|$31.00\n","stock.db")
    query(b"SELECT sum(quantity*price) FROM stock;\nPRAGMA integrity_check;\n",b"3100\nok\n","stock.db")
    query(b"SELECT load_extension('disabled');\n",b"",error=b"no such function: load_extension")
    query(b".load disabled\n",b"",error=b'unknown command or invalid arguments:  "load"')
    query(b"""
CREATE VIRTUAL TABLE docs USING fts5(body);
INSERT INTO docs VALUES('green red'),('blue green'),('yellow');
SELECT rowid FROM docs WHERE docs MATCH 'green NOT red';
CREATE VIRTUAL TABLE boxes USING rtree(id,x1,x2);
INSERT INTO boxes VALUES(1,0,10),(2,12,15);
SELECT id FROM boxes WHERE x1<=14 AND x2>=14;
SELECT json_extract('{"a":[4,7]}','$.a[1]'),sqrt(81),sqlite_version();
SELECT count(*)>0 FROM dbstat;
SELECT writefile('copy.bin',x'0001feff',33152,1000000000),hex(readfile('copy.bin'));
""", b"2\n2\n7|9.0|3.50.4\n1\n4|0001FEFF\n")
    copy=tmp/"copy.bin"
    if copy.read_bytes()!=bytes([0,1,254,255]) or copy.stat().st_mtime_ns!=10**18:
        raise SystemExit(f"{cli.name} writefile contents or timestamp")


def check_rows(path,delta):
    # Open only after the program under test has closed its connections.
    db=sqlite3.connect(path.absolute().as_uri()+"?mode=ro",uri=True)
    try:
        rows=db.execute("SELECT id,balance,label,payload FROM accounts ORDER BY id").fetchall()
        integrity=db.execute("PRAGMA integrity_check").fetchall()
    finally:
        db.close()
    if integrity!=[("ok",)] or len(rows)!=96:
        raise SystemExit("SQLite reopened ledger failed integrity or row count")
    for i,row in enumerate(rows,1):
        n=(0,1,2047,2048,2049,8193)[(i-1)%6]
        balance=1000+i+({1:7+delta,2:-7-delta}.get(i,0))
        payload=bytes((13*i+29*j)&255 for j in range(n))
        if row!=(i,balance,f"row-{i:03d}",payload):
            raise SystemExit(f"SQLite reopened ledger differs at row {i}")


def transactions(work,tmp):
    def run(mode,status=0):
        if invoke(work,tmp,mode,status=status):
            raise SystemExit(f"{work.name} unexpected output in {mode}")

    run("seed")
    path=tmp/"ledger.db"
    check_rows(path,0)
    # SQLite tracks same-process locks itself. Force the second connection
    # through the kernel and allow the holder to release only after BUSY.
    with subprocess.Popen([work,"hold"],cwd=tmp,env=environment(tmp),stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE) as owner:
        try:
            if not select([owner.stdout],[],[],10)[0] or owner.stdout.read(1)!=b"L":
                raise SystemExit(f"{work.name} lock holder failed to start")
            run("contend")
            out,err=owner.communicate(b"R",timeout=10)
            if owner.returncode or out or err:
                raise SystemExit(f"{work.name} lock release failed {err!r}")
        finally:
            if owner.poll() is None:
                owner.kill()
                owner.wait()
    run("recover")
    before=path.read_bytes()
    run("dirty",29)
    journal=tmp/"ledger.db-journal"
    if not journal.exists() or journal.read_bytes()[:8]!=bytes.fromhex("d9d505f920a163d7"):
        raise SystemExit(f"{work.name} missing hot rollback journal")
    if path.read_bytes()==before:
        raise SystemExit(f"{work.name} no uncommitted pages reached disk")
    run("recover")
    if journal.exists():
        raise SystemExit(f"{work.name} recovered journal still present")
    check_rows(path,0)
    run("parallel")
    run("reopen")
    check_rows(path,8)
    if list(tmp.glob("ledger.db-*")):
        raise SystemExit(f"{work.name} unexpected ledger sidecar after checkpoint")


def exercise(root,executable,suite=False):
    targets=[("npklibc","npkcee")] if suite else [
        ("npklibc","gcc"),("npklibc","clang"),("glibc","gcc"),("musl","gcc")]
    for lib,cc in targets:
        interfaces(root,lib,cc,executable)
    for lib,cc in targets:
        cli,work=build(root,lib,cc,executable)
        with TemporaryDirectory(dir=root) as temp:
            tmp=Path(temp)
            shell(cli,tmp)
            transactions(work,tmp)
        if lib=="npklibc":
            # Relink the exact same engine and shell objects as static PIE.
            pie = root/f"sqlite3-pie-{cc}"
            ld = "npkld" if suite else "ld.lld"
            pie_checks.link(root, Path(str(cli)+".o"), pie, ld, pie_checks.PACK,
                            extra=[root/f"sqlite-engine-{lib}-{cc}.o"])
            pie_checks.inspect(pie, True)
            with TemporaryDirectory(dir=root) as temp:
                shell(pie, Path(temp))
            print(f"{pie} packed PIE SQLite shell passed", flush=True)
        print(f"{root} {lib} {cc} SQLite shell, locks, journal recovery, WAL readers and reopen passed",flush=True)
