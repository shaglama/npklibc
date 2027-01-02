# Source from bash at the repository root.
source .github/ci/pins.env
LLVM_BIN=${LLVM_BIN:-/usr/lib/llvm-20/bin}
export PATH="$LLVM_BIN:$PATH"
NPKLIBC_ABI=1
NPKLIBC_TARGET=x86_64-linux-npk
if [[ -f VERSION ]]; then
    NPKLIBC_VERSION=$(tr -d ' \t\r\n' < VERSION)
else
    NPKLIBC_VERSION=0.0.0
fi
die() { echo "npklibc: $*" >&2; exit 1; }
check_version() {
    [[ $1 =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "invalid version '$1' (expected MAJOR.MINOR.PATCH)"
}
normalize_prefix() {
    python3 -c 'import os, sys; print(os.path.normpath(sys.argv[1]))' "$1"
}
check_safe_prefix() {
    local raw=$1
    [[ -n "$raw" ]] || die "prefix must not be empty"
    [[ "$raw" == /* ]] || die "prefix '$raw' must be an absolute path"
    local norm
    norm=$(normalize_prefix "$raw")
    case "$norm" in
        /|/bin|/sbin|/lib|/lib32|/lib64|/libx32|/usr|/usr/bin|/usr/sbin|/usr/lib|/usr/lib32|/usr/lib64|/usr/include|/usr/local|/etc|/var|/proc|/sys|/dev|/boot|/root|/run)
            die "refusing unsafe system prefix '$raw' (resolved '$norm'); never install over system libraries"
            ;;
    esac
    printf '%s\n' "$norm"
}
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
