#!/usr/bin/env bash
# Build an archive and a separate entry object. No system libc is linked.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
level=${1:--O2}
case "$level" in -O0|-O2) ;; *) die "usage: scripts/build.sh [-O0|-O2]" ;; esac
scripts/toolchain.sh
out=build/${level#-}
mkdir -p "$out"
compile_unit() {
    local unit=$1 stem="$out/$1" source_dir=$2
    .tools/npk/npkc "$source_dir/$unit.npk" --extra-picky=no-wildx -o "$stem.ll"
    python3 scripts/abi.py "$unit" "$stem.ll" > "$stem.abi.ll"
    llvm-link --only-needed --internalize "$stem.abi.ll" "$stem.ll" -o "$stem.bc"
    # Keep the freestanding loops from turning into calls back to libc.
    opt "$level" -disable-simplify-libcalls -verify-each "$stem.bc" -o "$stem.opt.bc"
    llc "$level" -filetype=obj -relocation-model=static -function-sections "$stem.opt.bc" -o "$stem.o"
}
objects=()
for unit in bytes strings ctype io net core language numbers util finish pthreads math real_input trans advanced; do
    compile_unit "$unit" src
    objects+=("$out/$unit.o")
done
# The test reader verifies each variadic slot independently of formatting.
if [[ ${BUILD_VA_PROBE:-0} == 1 ]]; then compile_unit va_probe tests; fi
for unit in crt1 floor fenv thread_entry; do
    "${ASM:-nasm}" -f elf64 "src/x86_64/$unit.asm" -o "$out/$unit.o"
done
rm -f "$out/libc.a"
"${AR:-ar}" rcsD "$out/libc.a" "${objects[@]}" "$out/floor.o" "$out/fenv.o" "$out/thread_entry.o"
echo "Built $out/crt1.o and $out/libc.a"
