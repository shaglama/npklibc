"""Closed-file checks shared between the hosted and local toolchains."""
from pathlib import Path
import tempfile
from pixels import BLACK


def exercise(run, copy, qoi, encoder):
    total = 0
    with tempfile.TemporaryDirectory(dir=copy.parent) as directory:
        work = Path(directory)
        src = work / "source"
        dst = work / "dest"
        for size in (0, 1, 2047, 2048, 2049, 4095, 4096, 4097, 16383, 16384, 16385, 262149):
            raw = bytes((i * 79 ^ i // 129) & 255 for i in range(size))
            src.write_bytes(raw)
            if run(copy, "source", "dest", cwd=work) or dst.read_bytes() != raw:
                raise SystemExit(f"{copy} file copy mismatch at size {size}")
            if run(copy, "dest", "-", cwd=work) != raw:
                raise SystemExit(f"{copy} file to pipe mismatch at size {size}")
            dst.unlink()
            if run(copy, "-", "dest", data=raw, cwd=work) or dst.read_bytes() != raw:
                raise SystemExit(f"{copy} pipe to file mismatch at size {size}")
            dst.unlink()
            total += size
        dst.write_bytes(b"keep")
        run(copy, "source", "dest", cwd=work, status=4)
        run(copy, "missing", "-", cwd=work, status=3)
        run(copy, ".", "-", cwd=work, status=1)
        if dst.read_bytes() != b"keep":
            raise SystemExit(f"{copy} overwrote existing output")
        inp = work / "input.qoi"
        out = work / "output.qoi"
        for invalid in (b"", BLACK[:12], BLACK[:21], b"BAD!" + BLACK[4:]):
            inp.write_bytes(invalid)
            if run(qoi, cwd=work, status=2) or out.exists():
                raise SystemExit(f"{qoi} produced output after decode failure")
        encoded_size = 0
        for w, h in ((1, 1), (32, 16), (37, 19), (160, 128)):
            raw = bytes((i * 29 ^ i // 113) & 255 for i in range(w * h * 4))
            encoded = run(encoder, "encode", str(w), str(h), data=raw)
            inp.write_bytes(encoded)
            if run(qoi, cwd=work) != raw or out.read_bytes() != encoded:
                raise SystemExit(f"{qoi} QOI disk mismatch at {w}x{h}")
            out.unlink()
            encoded_size += len(encoded)
        out.symlink_to("/dev/full")
        if run(qoi, cwd=work, status=3):
            raise SystemExit(f"{qoi} missed output failure")
    print(f"{copy.parent} {copy.name} matched {total} copied bytes and {encoded_size} QOI file bytes")
