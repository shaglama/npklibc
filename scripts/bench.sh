#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
scripts/build.sh -O2
scripts/reference.sh
mkdir -p build/bench
# Measure Nitpick string construction in a separate executable with its own runtime.
.tools/npk/npkc research/concat.npk --extra-picky=no-wildx -o build/bench/concat.ll
opt -O2 build/bench/concat.ll -o build/bench/concat.bc
llc -O2 -filetype=obj -relocation-model=static build/bench/concat.bc -o build/bench/concat.o
ld.lld -static -o build/bench/concat build/bench/concat.o .tools/npk/npkrt.o
# Check equivalent heap size calculations, retaining the objects for inspection.
.tools/npk/npkc research/span.npk --extra-picky=no-wildx -o build/bench/span.ll
for level in O0 O2; do
    stem="build/bench/span-$level"
    opt "-$level" -disable-simplify-libcalls build/bench/span.ll -o "$stem.bc"
    llc "-$level" -filetype=obj -relocation-model=static "$stem.bc" -o "$stem.o"
    ld.lld -static -o "$stem" "$stem.o" .tools/npk/npkrt.o
    "$stem"
done
python3 research/measure.py
python3 research/wide_io.py
python3 research/lua_bench.py
python3 research/tls.py
python3 research/pthreads.py
python3 research/pthreads.py --sync
python3 research/pthreads.py --primitives
# Keep the environment length and key position fixed for the getenv loop.
env -i PATH="$PATH" LC_ALL=C TZ=UTC NPK_MEASURE=K python3 research/pthreads.py --shared
python3 research/pthreads.py --network
python3 research/pthreads.py --vectors
python3 research/pthreads.py --vector-sizes
python3 research/pthreads.py --resolver
python3 research/sqlite_bench.py
python3 research/sqlite_bench.py --bytes
python3 research/pie.py
python3 research/loader.py
.tools/npk/npkc research/field.npk --extra-picky=no-wildx -o build/bench/field.ll
for level in O0 O2; do
    opt "-$level" build/bench/field.ll -o "build/bench/field-$level.bc"
    llc "-$level" -filetype=obj -relocation-model=pic "build/bench/field-$level.bc" -o "build/bench/field-$level.o"
    nm -S "build/bench/field-$level.o" | grep 'npk.field.'
done
python3 research/binding.py
python3 research/modules.py
python3 research/unix.py
python3 research/ipc.py
python3 research/shell.py
python3 research/perf805.py
.tools/npk/npkc research/boundary.npk --extra-picky=no-wildx -o build/bench/boundary.ll
for variant in regular forced; do
    flags=()
    if [[ $variant == forced ]]; then flags+=(--force-attribute=npk.boundary.slow:noinline); fi
    opt -O2 "${flags[@]}" -S build/bench/boundary.ll -o "build/bench/boundary-$variant.ll"
    calls=$(awk '/call.*npk.boundary.slow/ { n++ } END { print n+0 }' "build/bench/boundary-$variant.ll")
    echo "Nitpick noinline probe ($variant): $calls calls to slow at O2"
done
