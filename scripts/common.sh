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
# POSIX lets a path keep exactly two leading slashes, and so does normpath.
normalize_prefix() {
    python3 -c 'import os, sys; print("/" + os.path.normpath(sys.argv[1]).lstrip("/"))' "$1"
}
system_directory() {
    case "$1" in
        /|/bin|/sbin|/lib|/lib32|/lib64|/libx32|/usr|/usr/bin|/usr/sbin|/usr/lib|/usr/lib32|/usr/lib64|/usr/include|/usr/local|/etc|/var|/proc|/sys|/dev|/boot|/root|/run)
            return 0 ;;
        *) return 1 ;;
    esac
}
check_safe_prefix() {
    local raw=$1
    [[ -n "$raw" ]] || die "prefix must not be empty"
    [[ "$raw" == /* ]] || die "prefix '$raw' must be an absolute path"
    local norm real
    norm=$(normalize_prefix "$raw")
    real=$(python3 -c 'import os, sys; print(os.path.realpath(sys.argv[1]))' "$norm")
    if system_directory "$norm" || system_directory "$real"; then
        die "refusing unsafe system prefix '$raw' (resolved '$real'); never install over system libraries"
    fi
    printf '%s\n' "$norm"
}
# Files that every installed version writes. The latest installation owns them.
shared_path() {
    case "$1" in
        bin/npk-cc|bin/npk-c++|bin/npk-ld|bin/npk-pkg-config|\
        lib/pkgconfig/npklibc.pc|lib/pkgconfig/npklibc-pie.pc|lib/pkgconfig/npklibc-shared.pc|\
        sysroot/"$NPKLIBC_TARGET"/current)
            return 0
            ;;
        *) return 1 ;;
    esac
}
# The optimization level of the artifacts in directory $1. A level given in $2 must agree.
built_level() {
    local found=""
    [[ ! -f "$1/build-level" ]] || found=$(<"$1/build-level")
    [[ -z "$found" || -z "$2" || "$found" == "$2" ]] || die "'$1' was built at $found, not $2"
    printf '%s\n' "${found:-${2:-unknown}}"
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
