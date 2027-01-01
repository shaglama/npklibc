"""Build the read-only, two-level wide character index for this target."""
from hashlib import sha256
from pathlib import Path
import struct

from locale_abi import strings

CLASSES = "alnum alpha blank cntrl digit graph lower print punct space upper xdigit".split()
MASKS = {"isw" + name: 1 << i for i, name in enumerate(CLASSES)}
TABLE = "wc_index wc_records"
ACTIVE = "lc_state " + TABLE
OBJECT = "&lc_slots " + TABLE
SIGNATURES = {
    "wctype": "i64 ptr:wc_labels", "wctrans": "addr ptr:wc_labels &wc_maps",
    "iswctype": "i32 i32 i64:" + ACTIVE, "iswctype_l": "i32 i32 i64 addr:" + OBJECT,
    "towlower": "i32 i32:" + ACTIVE, "towlower_l": "i32 i32 addr:" + OBJECT,
    "towupper": "i32 i32:" + ACTIVE, "towupper_l": "i32 i32 addr:" + OBJECT,
    "towctrans": "i32 i32 addr:&wc_maps " + ACTIVE,
    "towctrans_l": "i32 i32 addr addr:&wc_maps " + OBJECT,
    "wcwidth": "i32 i32:" + ACTIVE, "wcswidth": "i32 ptr i64:" + ACTIVE,
    "wcscasecmp": "i32 ptr ptr:" + ACTIVE, "wcscasecmp_l": "i32 ptr ptr addr:" + OBJECT,
    "wcsncasecmp": "i32 ptr ptr i64:" + ACTIVE, "wcsncasecmp_l": "i32 ptr ptr i64 addr:" + OBJECT,
}


def constant(name, data):
    encoded = "".join(f"\\{b:02X}" for b in data)
    print(f'@{name} = internal constant [{len(data)} x i8] c"{encoded}", align 4')


def tables():
    source = Path("data/unicode-17.txt").read_bytes()
    if sha256(source).hexdigest() != "bdbb5c2e5f9dee0131cd76740fda5c13ef69f1e634d95892b01990848e7f3bca":
        raise SystemExit("Unicode 17 table checksum mismatch")
    # Row zero covers unassigned code points, surrogates and WEOF.
    records = {(0, -1, 0, 0): 0}
    ids = [0] * 0x110000
    previous = -1
    for line in source.decode().splitlines():
        if line.startswith("#"):
            continue
        lo, hi, bits, width, lower, upper = line.split()
        start, end = int(lo, 16), int(hi, 16)
        if not previous < start <= end < len(ids):
            raise SystemExit("Invalid Unicode range")
        previous = end
        row = (int(bits, 16), int(width), int(lower), int(upper))
        ids[start:end + 1] = [records.setdefault(row, len(records))] * (end - start + 1)
    # One 16-bit page id for each group of 128 code points, followed
    # by the distinct pages of row ids, then a separate table of rows.
    pages, index = {}, []
    for i in range(0, len(ids), 128):
        page = tuple(ids[i:i + 128])
        index.append(pages.setdefault(page, len(pages)))
    for page in pages:
        index.extend(page)
    constant("wc_index", struct.pack(f"<{len(index)}H", *index))
    constant("wc_records", b"".join(struct.pack("<4i", *row) for row in records))
    strings("wc_labels", CLASSES + ["tolower", "toupper"])
    print("@wc_maps = internal constant [2 x i32] [i32 2, i32 3]")
