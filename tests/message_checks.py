"""Exercise record transfers in isolated directories on each libc."""
from pathlib import Path
from random import Random
from struct import pack, unpack_from
from tempfile import TemporaryDirectory

from cc import compile_c


# Keep these in the order of enum operation in vector_model.c.
OPS = ("pread","pwrite","readv","writev","preadv","pwritev","preadv2","pwritev2","seek","truncate")


def model():
    rng = Random(607)
    requests = bytearray()
    contents = bytearray()
    position = 0
    replies = []
    for _ in range(10000):
        op = rng.choice(OPS+("preadv2","pwritev2"))
        off = rng.randrange(65536)
        size = 0 if op in ("seek","truncate") else rng.choice(
            (0,1,7,8,16,255,1024,2047,2048,2049,4096,rng.randrange(4096)))
        count = rng.randrange(1,33)
        if op in ("preadv2","pwritev2") and rng.randrange(2):
            off = -1
        flags = 16 if op=="pwritev2" and size and rng.randrange(3)==0 else 0  # RWF_APPEND
        requests.extend(pack("<5i",OPS.index(op),off,size,count,flags))
        data = b""
        if op=="seek":
            result = position = off
        elif op=="truncate":
            contents = contents[:off].ljust(off,b"\0")
            result = 0
        else:
            advance = op in ("readv","writev") or off==-1
            start = position if advance else off
            if flags:
                start = len(contents)
            if op in ("pwrite","writev","pwritev","pwritev2"):
                payload = rng.randbytes(size)
                requests.extend(payload)
                if size:
                    if start>len(contents):
                        contents.extend(bytes(start-len(contents)))
                    contents[start:start+size] = payload
                result = size
            else:
                data = contents[start:start+size]
                result = len(data)
                data = data.ljust(size,b"\xa5")
            if advance:
                position = start+result
        replies.append((op,result,position,data))
    return requests,replies,contents


def replay(path, directory, run, trace):
    requests,replies,contents = trace
    output = run(path,cwd=directory,data=requests)
    i = 0
    for step,(op,result,position,data) in enumerate(replies):
        if i+16>len(output):
            raise SystemExit(f"{path} {op} step {step} missing reply")
        actual = unpack_from("<2q",output,i)
        if actual!=(result,position):
            raise SystemExit(f"{path} {op} step {step} expected result and cursor {(result,position)}, got {actual}")
        i += 16
        if output[i:i+len(data)]!=data:
            raise SystemExit(f"{path} {op} step {step} changed data or the unread tail")
        i += len(data)
    if i!=len(output) or (directory/"model").read_bytes()!=contents:
        raise SystemExit(f"{path} unexpected trailing output or final file contents")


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
    trace = model()
    for lib,cc in callers:
        with TemporaryDirectory(dir=root) as tmp:
            for name in ("vectors","control","messages","vector_cancel","vector_threads","fdcat","vector_model"):
                path = root/f"{name}-{lib}-{cc}"
                flags = ["-DNPK"] if lib=="npklibc" else ["-pthread"]
                source = "examples" if name=="fdcat" else "tests"
                compile_c(f"{source}/{name}.c",path,lib,level,cc,flags=flags)
                if lib=="npklibc":
                    executable(path)
                if name=="fdcat":
                    fdcat(path,Path(tmp),run)
                elif name=="vector_model":
                    replay(path,Path(tmp),run,trace)
                elif run(path,cwd=tmp):
                    raise SystemExit(f"{path} unexpected output")
        print(f"{root} {lib} {cc} 10000 file operations, vectors, ancillary data, batches and fdcat passed",flush=True)
