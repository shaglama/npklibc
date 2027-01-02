#!/usr/bin/env bash
# Build fixed, static PIE and interpreter-driven startup artifacts. No system libc is linked.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
level=${1:--O2}
case "$level" in -O0|-O2) ;; *) die "usage: scripts/build.sh [-O0|-O2]" ;; esac
out=build/${level#-}
mkdir -p "$out/pic"
# A failed build must not leave the previous artifacts behind as if they were current.
products=(crt1.o libc.a rcrt1.o libc-pie.a dcrt1.o ld-npk.so.1 libnpkc.so.1)
rm -f "${products[@]/#/$out/}" "$out/build-level"
scripts/toolchain.sh
compile_unit() {
    local unit=$1 stem="$out/$1" source_dir=$2
    .tools/npk/npkc "$source_dir/$unit.npk" --extra-picky=no-wildx -o "$stem.ll"
    python3 scripts/abi.py "$unit" "$stem.ll" > "$stem.abi.ll"
    llvm-link --only-needed --internalize "$stem.abi.ll" "$stem.ll" -o "$stem.bc"
    # Keep the freestanding loops from turning into calls back to libc.
    local -a attributes=()
    if [[ $unit == core && $level == -O2 ]]; then
        # N44: inline hot allocator/stream fast paths while outlining cold
        # syscalls, futex waits and fallback slow paths to avoid register spills.
        attributes+=(--force-attribute=npk.heap.c_malloc_tc:alwaysinline
                     --force-attribute=npk.heap.c_free_tc:alwaysinline
                     --force-attribute=npk.heap.allocate_tc:alwaysinline
                     --force-attribute=npk.heap.dispose_tc:alwaysinline
                     --force-attribute=npk.heap.cache_or_release:alwaysinline
                     --force-attribute=npk.heap.bin:alwaysinline
                     --force-attribute=npk.heap.ctz32:alwaysinline
                     --force-attribute=npk.heap.allocate_mmap:noinline
                     --force-attribute=npk.heap.small_block_locked:noinline
                     --force-attribute=npk.heap.release_block_locked:noinline
                     --force-attribute=npk.heap.tcache_alloc:noinline
                     --force-attribute=npk.heap.map_bytes:noinline
                     --force-attribute=npk.heap.unmap_bytes:noinline
                     --force-attribute=npk.heap.expand_in_place:noinline
                     --force-attribute=npk.heap.refill:noinline
                     --force-attribute=npk.heap.flush_half:noinline
                     --force-attribute=npk.heap.trim_block:noinline
                     --force-attribute=npk.heap.resize_mapping:noinline
                     --force-attribute=npk.heap.release_mapping:noinline
                     --force-attribute=npk.heap.aligned_block_locked:noinline
                     --force-attribute=npk.stdio.c_fputc:alwaysinline
                     --force-attribute=npk.stdio.c_fgetc:alwaysinline
                     --force-attribute=npk.stdio.flock_wait:noinline
                     --force-attribute=npk.stream.send:noinline
                     --force-attribute=npk.stream.receive:noinline
                     --force-attribute=npk.stream.refill_input:noinline
                     --force-attribute=npk.bytes.c_memcpy:noinline
                     --force-attribute=npk.bytes.c_memset:noinline)
    fi
    if [[ $unit == pthreads && $level == -O2 ]]; then
        # N36: the pinned Nitpick compiler accepts noinline but omits
        # the attribute. Keep all checks and outline first-use mapping.
        attributes+=(--force-attribute=npk.tls.install:noinline
                     --force-attribute=npk.tls.c_tls_get_addr:alwaysinline
                     --force-attribute=npk.tls.late_address:alwaysinline)
    fi
    opt "$level" "${attributes[@]}" -disable-simplify-libcalls -verify-each "$stem.bc" -o "$stem.opt.bc"
    if [[ $unit != relocate && $unit != loader ]]; then
        llc "$level" -filetype=obj -relocation-model=static -function-sections "$stem.opt.bc" -o "$stem.o"
    fi
    if [[ $source_dir == src ]]; then
        llc "$level" -filetype=obj -relocation-model=pic -function-sections "$stem.opt.bc" -o "$out/pic/$unit.o"
    fi
}
units=(bytes strings ctype io net core language numbers util finish pthreads math real_input trans advanced)
# Units share no outputs, so compile them in parallel. Start the slowest ones first.
# The link and archive steps below use a fixed order, so the artifacts do not depend on timing.
queue=("core src" "pthreads src" "language src" "io src" "advanced src" "trans src" "loader src" "relocate src")
for unit in "${units[@]}"; do
    [[ " ${queue[*]} " == *" $unit src "* ]] || queue+=("$unit src")
done
# The test reader verifies each variadic slot independently of formatting.
if [[ ${BUILD_VA_PROBE:-0} == 1 ]]; then queue+=("va_probe tests"); fi
jobs=${BUILD_JOBS:-$(nproc)}
[[ $jobs =~ ^[1-9][0-9]*$ ]] || die "BUILD_JOBS must be a positive integer"
pids=()
running=0
stop=0
# Units still running would write into the next build, so wait for them before leaving.
# Bash can hang in a plain wait after a signal ends wait -n. Waiting for each PID is safe.
trap 'stop=1' INT TERM
reap() {
    if wait -n && ((stop == 0)); then
        running=$((running - 1))
        return
    fi
    local pid
    for pid in "${pids[@]}"; do wait "$pid" 2>/dev/null || true; done
    ((stop == 0)) || exit 130
    die "a unit failed to compile"
}
for item in "${queue[@]}"; do
    ((running < jobs)) || reap
    # A function called in a || list would ignore set -e, so each job is a plain subshell.
    (compile_unit ${item}) &
    pids+=($!)
    running=$((running + 1))
done
while ((running > 0)); do reap; done
trap - INT TERM
((stop == 0)) || exit 130
pic=("$out/pic/relocate.o")
objects=()
for unit in "${units[@]}"; do
    objects+=("$out/$unit.o")
    pic+=("$out/pic/$unit.o")
done
for unit in floor fenv thread_entry; do
    "${ASM:-nasm}" -f elf64 "src/x86_64/$unit.asm" -o "$out/$unit.o"
done
mkdir -p "$out/startup"
"${ASM:-nasm}" -f elf64 src/x86_64/crt1.asm -o "$out/startup/crt1.o"
"${ASM:-nasm}" -f elf64 -DSTATIC_PIE src/x86_64/crt1.asm -o "$out/startup/rcrt1.o"
"${ASM:-nasm}" -f elf64 -DSHARED src/x86_64/crt1.asm -o "$out/dcrt1.o"
"${ASM:-nasm}" -f elf64 src/x86_64/loader.asm -o "$out/loader_entry.o"
floor=("$out/floor.o" "$out/fenv.o" "$out/thread_entry.o")
# In a static link, names that ISO C leaves to the program must not clash with it.
python3 scripts/archive_names.py "$out" "$out/startup/"{crt1.o,rcrt1.o}
python3 scripts/archive_names.py "$out/static" "${objects[@]}" "${floor[@]}"
python3 scripts/archive_names.py "$out/static/pic" "${pic[@]}" "${floor[@]}"
archived() { local dir=$1; shift; printf '%s\n' "${@/#*\//$dir/}"; }
mapfile -t members < <(archived "$out/static" "${objects[@]}" "${floor[@]}")
"${AR:-ar}" rcsD "$out/libc.a" "${members[@]}"
mapfile -t members < <(archived "$out/static/pic" "${pic[@]}" "${floor[@]}")
"${AR:-ar}" rcsD "$out/libc-pie.a" "${members[@]}"
shared=(-shared -Bsymbolic -z text -z now -z relro)
ld.lld "${shared[@]}" -z defs -e _start -soname ld-npk.so.1 -o "$out/ld-npk.so.1" \
    "$out/loader_entry.o" "$out/pic/loader.o"
ld.lld "${shared[@]}" --hash-style=both -soname libnpkc.so.1 -o "$out/libnpkc.so.1" \
    "${pic[@]:1}" "${floor[@]}"
echo "$level" > "$out/build-level"
echo "Built $out/{crt1.o,libc.a,rcrt1.o,libc-pie.a,dcrt1.o,ld-npk.so.1,libnpkc.so.1}"
