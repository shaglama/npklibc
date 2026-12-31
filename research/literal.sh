#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
scripts/toolchain.sh
mkdir -p build/literal
.tools/npk/npkc research/literal.npk --extra-picky=no-wildx -o build/literal/all.ll
for name in named direct; do
    file=build/literal/$name
    cat >"$file.entry.ll" <<EOF
target triple = "x86_64-unknown-linux-gnu"
declare { i8, i32 } @npk.literal.$name(i64)
define { i8, i32 } @entry(i64 %i) "split-stack" {
    %pair = call { i8, i32 } @npk.literal.$name(i64 %i)
    ret { i8, i32 } %pair
}
EOF
    llvm-link --only-needed --internalize "$file.entry.ll" build/literal/all.ll -o "$file.bc"
    for optlevel in -O0 -O2; do
        opt "$optlevel" -disable-simplify-libcalls "$file.bc" -o "$file.opt.bc"
        llc "$optlevel" -filetype=obj "$file.opt.bc" -o "$file.o"
        echo "$name $optlevel"
        nm -u "$file.o"
    done
done
