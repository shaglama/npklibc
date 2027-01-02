#!/usr/bin/env bash
# Use already-built sibling binaries. All outputs, including debug logs, stay here.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
for name in npkmake npkasm npkcee npkar npkld npkdebug; do
    export PATH="$PWD/../$name/build:$PATH"
    command -v "$name" || die "missing $name"
done
BUILD_VA_PROBE=1 scripts/build.sh -O2
scripts/reference.sh
ulimit -c 0
for cc in clang npkcee; do
    "$cc" -std=c17 -ffreestanding -nostdinc -Iinclude -c tests/types.c -o "build/$cc-types.o"
done
mkdir -p build/suite
npkmake -B -f tests/suite.mk build/suite/shout build/suite/rcrt1.o build/suite/libc-pie.a \
    build/suite/dcrt1.o build/suite/ld-npk.so.1 build/suite/libnpkc.so.1
printf 'NITPICK SUITE\n' >build/suite/expected
build/suite/shout Nitpick suite >build/suite/actual
cmp build/suite/expected build/suite/actual
for src in tests/{compare,numbers,render,scan,diagnostics,descriptors,streams,memory,text,util,heap,finish,qoi_file}.c examples/{pixels,copy}.c; do
    name=$(basename "$src" .c)
    npkcee -std=c17 -O2 -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -Iinclude \
        -I.tools/qoi -c "$src" -o "build/suite/$name.o"
    npkld -static --gc-sections -o "build/suite/$name" build/suite/crt1.o \
        "build/suite/$name.o" build/suite/libc.a
done
npkcee -std=c23 -O2 -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -Iinclude \
    -DCHECK_NPK -c tests/perf_guards.c -o build/suite/perf_guards.o
npkld -static --gc-sections -o build/suite/perf_guards build/suite/crt1.o \
    build/suite/perf_guards.o build/suite/libc.a
python3 tests/suite.py
npkdebug --batch -ex 'break main' -ex run -ex 'info registers rip' -ex continue \
    --args build/suite/shout Nitpick suite | tee build/suite/debug.log
grep -q 'Breakpoint 1, .* in main' build/suite/debug.log
grep -qx 'NITPICK SUITE' build/suite/debug.log
grep -q 'exited normally' build/suite/debug.log
