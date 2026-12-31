#!/usr/bin/env bash
# Use already-built sibling binaries. All outputs, including debug logs, stay here.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
for name in npkmake npkasm npkcee npkar npkld npkdebug; do
    export PATH="$PWD/../$name/build:$PATH"
    command -v "$name" || die "missing $name"
done
scripts/build.sh -O2
for cc in clang npkcee; do
    "$cc" -std=c17 -ffreestanding -nostdinc -Iinclude -c tests/types.c -o "build/$cc-types.o"
done
mkdir -p build/suite
npkmake -B -f tests/suite.mk build/suite/shout
printf 'NITPICK SUITE\n' >build/suite/expected
build/suite/shout Nitpick suite >build/suite/actual
cmp build/suite/expected build/suite/actual
npkcee -std=c17 -O2 -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -Iinclude \
    -c tests/compare.c -o build/suite/compare.o
npkld -static --gc-sections -o build/suite/compare build/suite/crt1.o build/suite/compare.o build/suite/libc.a
build/suite/compare >build/suite/npkcee.trace
gcc -std=c17 -O2 -fno-builtin -U_FORTIFY_SOURCE -static tests/compare.c -o build/suite/host
build/suite/host >build/suite/host.trace
cmp build/suite/host.trace build/suite/npkcee.trace
npkdebug --batch -ex 'break main' -ex run -ex 'info registers rip' -ex continue \
    --args build/suite/shout Nitpick suite | tee build/suite/debug.log
grep -q 'Breakpoint 1, .* in main' build/suite/debug.log
grep -qx 'NITPICK SUITE' build/suite/debug.log
grep -q 'exited normally' build/suite/debug.log
