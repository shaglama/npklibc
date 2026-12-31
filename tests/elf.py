"""Shared ELF64 program-header reader for static entry tests."""
import struct

PHDR = struct.Struct("<II6Q")


def check(ok, message):
    if not ok:
        raise SystemExit(message)


def headers(path):
    data = path.read_bytes()
    start, = struct.unpack_from("<Q", data, 32)
    size, count = struct.unpack_from("<HH", data, 54)
    check(size == PHDR.size, f"{path} unexpected ELF64 program headers")
    return [(pos, PHDR.unpack_from(data, pos)) for pos in range(start, start+size*count, size)]
