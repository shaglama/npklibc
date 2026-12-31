# Source from bash at the repository root.
source .github/ci/pins.env
LLVM_BIN=${LLVM_BIN:-/usr/lib/llvm-20/bin}
export PATH="$LLVM_BIN:$PATH"
die() { echo "npklibc: $*" >&2; exit 1; }
verify() {
    echo "$2  $1" | sha256sum --check --status || die "$1 failed SHA-256 verification"
}
fetch() {
    if [[ ! -f "$2" ]]; then
        curl -fsSL --retry 4 --connect-timeout 20 -o "$2.part" "$1"
        verify "$2.part" "$3"
        mv "$2.part" "$2"
    fi
    verify "$2" "$3"
}
