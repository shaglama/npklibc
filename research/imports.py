#!/usr/bin/env python3
"""Rank imported glibc names in an existing npkcee projects.sh output tree."""
from collections import Counter
from pathlib import Path
import subprocess
import sys

samples = dict(qoi="npkcee", xxhash="test", lz4="frametest", zlib="source/minigzip",
               cjson="parse_number", chibicc="chibicc", lua="lua", sqlite="sqlite")
counts = Counter()
for name, binary in samples.items():
    path = Path(sys.argv[1]) / (name + "-O2") / binary
    symbols = subprocess.check_output(["nm", "-D", "--undefined-only", path], text=True)
    names = {row.split()[-1].split("@")[0] for row in symbols.splitlines() if "@GLIBC_" in row}
    if not names:
        sys.exit(f"{path} has no versioned imports")
    counts.update(names)
    print(f"{name:8} {len(names):3}  {' '.join(sorted(names))}")
print(len(counts), "distinct names")
for n in range(len(samples), 0, -1):
    print(n, " ".join(sorted(k for k, v in counts.items() if v == n)))
