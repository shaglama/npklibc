"""End-to-end programs. The third-party inputs are unpacked by reference.sh."""
import gzip
from pathlib import Path
import subprocess
import tempfile

from cc import compile_c

ZLIB = ("adler32 crc32 compress deflate gzclose gzlib gzread gzwrite infback inffast "
        "inflate inftrees trees uncompr zutil test/minigzip").split()
ZFLAGS = ["-Ibuild/zlib", "-D_POSIX_C_SOURCE=200809L", "-DZ_HAVE_UNISTD_H",
          "-DZ_NO_ADLER32_SIMD", "-DZ_NO_PCLMUL"]


def build(root, lib, cc="gcc"):
    level = "O2" if cc == "npkcee" else root.name
    name = cc if cc == "npkcee" else lib
    checksum = root / ("xxh64-" + name)
    mini = root / ("minigzip-" + name)
    compile_c("examples/xxh64.c", checksum, lib, level, cc, flags=["-I.tools/programs"])
    compile_c([Path("build/zlib") / (s + ".c") for s in ZLIB], mini, lib, level, cc, flags=ZFLAGS)
    return checksum, mini


def reject(path, *args, data=b"", status=1, message):
    p = subprocess.run([path, *args], input=data, capture_output=True, timeout=10, env={"LC_ALL": "C"})
    if p.returncode != status or message not in p.stderr:
        raise SystemExit(f"{path} expected {message!r}, got {p.returncode} {p.stderr!r}")


def exercise(run, checksum, mini):
    for data, digest in ((b"", "ef46db3751d8e999"), (b"abc", "44bc2cf5ad770999")):
        if run(checksum, data=data) != (digest + "\n").encode():
            raise SystemExit(f"{checksum} wrong XXH64 vector for {data!r}")
        run(checksum, "-c", digest.upper(), "-", data=data)
    reject(checksum, "-c", "0123456789abcdeg", status=2, message=b"16 hexadecimal digits")
    reject(checksum, "-c", "ef46db3751d8e999", data=b"!", message=b"expected ef46db3751d8e999")
    traces = []
    with tempfile.TemporaryDirectory(dir=mini.parent) as directory:
        src = Path(directory) / "binary"
        zipped = src.with_suffix(".gz")
        for n in (0, 1, 2047, 2048, 2049, 16383, 16384, 16385, 262149):
            data = bytes((i * 179 ^ i // 43 ^ (i >> 12)) & 255 for i in range(n))
            src.write_bytes(data)
            digest = run(checksum, data=data)
            if len(digest) != 17 or digest != run(checksum, src):
                raise SystemExit(f"{checksum} file and pipe disagree at {n}")
            run(checksum, "-c", digest.strip().decode(), src)
            encoded = run(mini, data=data)
            if gzip.decompress(encoded) != data or run(mini, "-d", data=encoded) != data:
                raise SystemExit(f"{mini} binary pipe mismatch at {n}")
            if run(mini, "-d", data=gzip.compress(data, mtime=0)) != data:
                raise SystemExit(f"{mini} failed to decode external gzip at {n}")
            if run(mini, src) or src.exists() or zipped.read_bytes() != encoded:
                raise SystemExit(f"{mini} file compression mismatch at {n}")
            if run(mini, "-d", zipped) or zipped.exists() or src.read_bytes() != data:
                raise SystemExit(f"{mini} file decompression mismatch at {n}")
            traces.extend((digest, encoded))
        src.unlink()
        reject(checksum, src, status=2, message=b"No such file or directory")
    broken = bytearray(encoded)
    broken[-8] ^= 1
    reject(mini, "-d", data=broken, message=b"incorrect data check")
    reject(mini, "-d", data=encoded[:-4], message=b"failed gzclose")
    print(f"{checksum} and {mini} passed vectors, pipes, files and damaged inputs")
    return traces
