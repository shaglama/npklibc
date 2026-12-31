#!/usr/bin/env bash
# Bootstrap following Nitpick INSTALL.md, section 3. Only the outputs are cached.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh

for tool in llc opt ld.lld llvm-link; do
    version=$("$LLVM_BIN/$tool" --version | sed -n 1p)
    [[ " $version " == *" $LLVM_VERSION "* ]] || die "need $tool $LLVM_VERSION, found $version"
done

out="$PWD/.tools/npk"
mkdir -p "$out"
if [[ ! -x "$out/npkc" ]]; then
    work=$(mktemp -d "$PWD/.tools/bootstrap.XXXXXXXX")
    trap 'rm -rf "$work"' EXIT
    echo "Building Nitpick $NITPICK_COMMIT"
    (
        cd "$work"
        git init -q
        git fetch -q --depth 1 "$NITPICK_REPO" "$NITPICK_COMMIT"
        git checkout -q --detach FETCH_HEAD
        [[ $(git rev-parse HEAD) == "$NITPICK_COMMIT" ]] || die "wrong compiler checkout"
        asm=(llc -O0 -filetype=obj -relocation-model=static)
        "${asm[@]}" runtime/npkrt.ll -o npkrt.o
        verify npkrt.o "$NPKRT_O_SHA256"
        "${asm[@]}" bootstrap/seed/stage1.ll -o builder.o
        ld.lld -static -o builder builder.o npkrt.o
        ulimit -Sn 1024
        ./builder src/npkc.npk -o npkc.ll
        verify npkc.ll "$NITPICK_IR_SHA256"
        "${asm[@]}" npkc.ll -o npkc.o
        ld.lld -static -o npkc npkc.o npkrt.o
        verify npkc "$NPKC_SHA256"
        mv npkrt.o npkc.ll npkc "$out/"
    )
fi
verify "$out/npkc.ll" "$NITPICK_IR_SHA256"
verify "$out/npkrt.o" "$NPKRT_O_SHA256"
verify "$out/npkc" "$NPKC_SHA256"
echo "Verified npkc $NITPICK_COMMIT and LLVM $LLVM_VERSION"
