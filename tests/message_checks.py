"""Exercise record transfers in isolated directories on each libc."""
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory

from cc import compile_c


def fdcat(path, directory, run):
    rng = Random(607)
    data = [rng.randbytes(n) for n in (0,1,2047,2048,2049,16383,16384,16385,1048576)]
    for i,record in enumerate(data):
        (directory/str(i)).write_bytes(record)
    order = [1,0,6,8,2,3,4,5,7,2,0]
    if run(path,*map(str,order),cwd=directory)!=b"".join(data[i] for i in order):
        raise SystemExit(f"{path} descriptor transfer changed the concatenated files")
    if run(path,"2","missing",status=1,cwd=directory)!=data[2]:
        raise SystemExit(f"{path} missing file changed the earlier transfer")
    if run(path,".",status=1,cwd=directory):
        raise SystemExit(f"{path} directory read produced output")


def exercise(root, executable, run, suite=False):
    level = "O2" if suite else root.name
    callers = [("npklibc","npkcee")] if suite else [
        ("npklibc","gcc"), ("npklibc","clang"), ("glibc","gcc"), ("musl","gcc")]
    for lib,cc in callers:
        with TemporaryDirectory(dir=root) as tmp:
            for name in ("vectors","control","messages","vector_cancel","vector_threads","fdcat"):
                path = root/f"{name}-{lib}-{cc}"
                flags = ["-DNPK"] if lib=="npklibc" else ["-pthread"]
                source = "examples" if name=="fdcat" else "tests"
                compile_c(f"{source}/{name}.c",path,lib,level,cc,flags=flags)
                if lib=="npklibc":
                    executable(path)
                if name=="fdcat":
                    fdcat(path,Path(tmp),run)
                elif run(path,cwd=tmp):
                    raise SystemExit(f"{path} unexpected output")
        print(f"{root} {lib} {cc} vectors, offsets, ancillary data, batches and fdcat passed",flush=True)
