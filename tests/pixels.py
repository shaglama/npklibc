"""Independent QOI witnesses and streaming round trips, shared by both toolchains."""
from struct import pack


BLACK = b"qoif" + pack(">II", 1, 1) + bytes([4, 0, 0xc0]) + bytes(7) + b"\x01"


def exercise(run, path):
    # A single opaque black pixel equals QOI's initial previous pixel.
    known = BLACK
    black = bytes([0, 0, 0, 255])
    if run(path, "encode", "1", "1", data=black) != known or run(path, "decode", data=known) != black:
        raise SystemExit(f"{path} QOI known pixel mismatch")
    corpus = []
    for w, h in ((3, 2), (32, 16), (37, 19), (160, 128)):
        raw = bytes((i * 29 ^ i // 113) & 255 for i in range(4 * w * h))
        encoded = run(path, "encode", str(w), str(h), data=raw)
        if not encoded.startswith(b"qoif" + pack(">II", w, h) + bytes([4, 0])):
            raise SystemExit(f"{path} wrong QOI dimensions")
        if run(path, "decode", data=encoded) != raw:
            raise SystemExit(f"{path} pixel mismatch for {w}x{h}")
        corpus.append(encoded)
    for args, data, rc in ((("encode", "1", "2"), black, 3),
                           (("encode", "-1", "2"), black, 2),
                           (("encode", "3x", "1"), black, 2),
                           (("decode",), known[:12], 3),
                           (("decode",), b"BAD!" + known[4:], 3)):
        if run(path, *args, data=data, status=rc):
            raise SystemExit(f"{path} emitted bytes after a failed operation")
    return b"".join(corpus)
