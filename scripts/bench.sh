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
python3 research/measure.py
python3 research/wide_io.py
python3 research/lua_bench.py
