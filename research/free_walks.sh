#!/usr/bin/env bash
# After scripts/test.sh, pass one or more build/O2 directories. Count skipped
# free blocks separately from timing. Leave every input archive unchanged.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
mkdir -p build/bench
tmp=$(mktemp -d build/bench/walks.XXXXXX)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/report.c" <<'EOF'
#include <stdio.h>
extern unsigned long skipped;
extern int __real_main(int, char **);
int __wrap_main(int argc, char **argv) {
    int status = __real_main(argc, argv);
    fprintf(stderr, "%lu skipped spans\n", skipped);
    return status;
}
EOF
gcc -std=c17 -O2 -fno-builtin -ffreestanding -fno-stack-protector -nostdinc -Iinclude \
    -c "$tmp/report.c" -o "$tmp/report.o"
for dir in "${@:-build/O2}"; do
    echo "$dir"
    # take() follows one right link for each span that fails the size test.
    python3 - "$dir" "$tmp" <<'PY'
from pathlib import Path
import sys
src, out = map(Path, sys.argv[1:])
ir = (src / "core.ll").read_text()
start = ir.index('define { i64, i32 } @"npk.heap.take"')
end = ir.index("\n}", start)
take = ir[start:end]
link = 'call { ptr, i32 } @"npk.heap.links"'
if take.count(link) != 1:
    sys.exit("check the free list traversal before instrumenting it")
pos = ir.rindex("\n", start, start + take.index(link)) + 1
probe = """  %old_count = load i64, ptr @skipped
  %new_count = add i64 %old_count, 1
  store i64 %new_count, ptr @skipped
"""
(out / "core.ll").write_text(ir[:pos] + probe + ir[pos:] + "\n@skipped = external global i64\n")
(out / "abi.ll").write_text((src / "core.abi.ll").read_text() + "\n@skipped = global i64 0\n")
PY
    llvm-link --only-needed --internalize "$tmp/abi.ll" "$tmp/core.ll" -o "$tmp/core.bc"
    opt -O2 -disable-simplify-libcalls -verify-each "$tmp/core.bc" -o "$tmp/core.opt.bc"
    llc -O2 -filetype=obj -relocation-model=static -function-sections "$tmp/core.opt.bc" -o "$tmp/core.o"
    cp "$dir/libc.a" "$tmp/libc.a"
    ar rcsD "$tmp/libc.a" "$tmp/core.o"
    ld.lld -static --gc-sections --wrap=main -o "$tmp/lua" "$dir/crt1.o" \
        build/O2/lua-npklibc-gcc.o "$tmp/report.o" "$tmp/libc.a"
    "$tmp/lua" -e 'math.randomseed(4,0); _port=true' build/lua/testes/constructs.lua
done
