#!/usr/bin/env python3
"""Regenerate data/unicode-17.txt from the three pinned UCD files in argv[1]."""
from hashlib import sha256
from pathlib import Path
import sys

# https://www.unicode.org/Public/17.0.0/ucd/
PINS = {
    "UnicodeData.txt": "2e1efc1dcb59c575eedf5ccae60f95229f706ee6d031835247d843c11d96470c",
    "DerivedCoreProperties.txt": "24c7fed1195c482faaefd5c1e7eb821c5ee1fb6de07ecdbaa64b56a99da22c08",
    "EastAsianWidth.txt": "ea7ce50f3444a050333448dffef1cadd9325af55cbb764b4a2280faf52170a33",
}


def rows(name):
    data = (Path(sys.argv[1]) / name).read_bytes()
    if sha256(data).hexdigest() != PINS[name]:
        sys.exit(f"Unexpected Unicode 17.0.0 input for {name}")
    for line in data.decode().splitlines():
        line = line.partition("#")[0].strip()
        if line:
            yield [item.strip() for item in line.split(";")]


def properties(name, wanted):
    for code, prop, *_ in rows(name):
        if prop in wanted:
            ends = code.split("..")
            wanted[prop].update(range(int(ends[0], 16), int(ends[-1], 16) + 1))


alpha, lower, upper, wide, ignored = set(), set(), set(), set(), set()
properties("DerivedCoreProperties.txt", {"Alphabetic": alpha, "Lowercase": lower, "Uppercase": upper,
                                         "Default_Ignorable_Code_Point": ignored})
properties("EastAsianWidth.txt", {"W": wide, "F": wide})


def record(c, fields):
    cat = fields[2]
    down = int(fields[13], 16) - c if fields[13] else 0
    up = int(fields[12], 16) - c if fields[12] else 0
    # POSIX digit and xdigit are fixed sets. Other decimal digits are
    # alphabetic. Breakable spaces are blank, non-breaking ones graphical.
    digit = 48 <= c <= 57
    letter = c in alpha or (cat == "Nd" and not digit)
    blank = c == 9 or (cat == "Zs" and c not in (0xa0, 0x2007, 0x202f))
    control = cat in ("Cc", "Zl", "Zp")
    space = blank or 10 <= c <= 13 or cat in ("Zl", "Zp")
    printable = cat != "Cs" and not control
    graph = printable and not space
    flags = (letter or digit, letter, blank, control, digit, graph, c in lower or bool(up),
             printable, graph and not (letter or digit), space, c in upper or bool(down),
             digit or 65 <= c <= 70 or 97 <= c <= 102)
    width = 1
    # Combining marks, Hangul medial/final jamo and ignored formatting
    # have no independent cell. Keep soft hyphen and leading jamo visible.
    jamo = 0x1160 <= c <= 0x11ff or 0xd7b0 <= c <= 0xd7fb
    if c == 0 or cat in ("Mn", "Me") or jamo or (c in ignored and c not in (0xad, 0x115f)):
        width = 0
    elif not printable:
        width = -1
    elif c in wide or 0x3248 <= c <= 0x324f:  # circled numbers in the CJK block
        width = 2
    return sum(1 << i for i, bit in enumerate(flags) if bit), width, down, up


def ranges():
    start = None
    for row in rows("UnicodeData.txt"):
        c = int(row[0], 16)
        if row[1].endswith(", First>"):
            start = c
        else:
            if row[1].endswith(", Last>"):
                assert start is not None
            for value in range(c if start is None else start, c + 1):
                if row[2] != "Cs":
                    yield value, record(value, row)
            start = None
    assert start is None


print("# Derived from Unicode 17.0.0 by scripts/unicode_data.py. See UNICODE-LICENSE.txt")
print("# First Last Flags Width LowerDelta UpperDelta")
first, last, current = 0, -1, None
for cp, row in ranges():
    if row != current or cp != last + 1:
        if current:
            print(f"{first:04X} {last:04X} {current[0]:03X}", *current[1:])
        first, current = cp, row
    last = cp
print(f"{first:04X} {last:04X} {current[0]:03X}", *current[1:])
