#!/usr/bin/env bash
# Produce a deterministic, reproducible npklibc sysroot + pkg-config + wrapper release tarball.
set -euo pipefail
umask 022
export LC_ALL=C TZ=UTC
cd "$(dirname "$0")/.."
source scripts/common.sh

usage() {
    cat <<'EOF'
usage: scripts/release.sh [options]
  --out=DIR                Output directory for release artifacts (default: build/release)
  --build-dir=DIR          Package the existing artifacts in DIR (implies --no-build)
  --level=-O2|-O0          Build optimization level (default: -O2, or the one DIR was built at)
  --version=X.Y.Z          Override release version (default: contents of VERSION)
  --source-date-epoch=SEC  Deterministic archive timestamp (default: git HEAD commit time)
  --no-build               Package existing artifacts without running scripts/build.sh
  --verify-reproducible    Run two clean builds and require bit-for-bit identical tarballs
EOF
}

out_dir="build/release"
build_dir=""
level=""
version="$NPKLIBC_VERSION"
epoch="${SOURCE_DATE_EPOCH:-}"
no_build=0
verify_repro=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --out=*) out_dir="${1#--out=}"; shift ;;
        --out) out_dir="${2:-}"; shift 2 ;;
        --build-dir=*) build_dir="${1#--build-dir=}"; shift ;;
        --build-dir) build_dir="${2:-}"; shift 2 ;;
        --level=*) level="${1#--level=}"; shift ;;
        --level) level="${2:-}"; shift 2 ;;
        --version=*) version="${1#--version=}"; shift ;;
        --version) version="${2:-}"; shift 2 ;;
        --source-date-epoch=*) epoch="${1#--source-date-epoch=}"; shift ;;
        --source-date-epoch) epoch="${2:-}"; shift 2 ;;
        --no-build) no_build=1; shift ;;
        --verify-reproducible) verify_repro=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) die "unknown option '$1'" ;;
    esac
done

check_version "$version"
case "$level" in ""|-O0|-O2) ;; *) die "unsupported --level '$level' (expected -O0 or -O2)" ;; esac
if [[ -n "$build_dir" ]]; then
    # Building would refresh build/O0 or build/O2 and package these files unchanged.
    [[ $verify_repro == 0 ]] || die "--verify-reproducible cannot be combined with --build-dir"
    no_build=1
else
    level="${level:--O2}"
    build_dir="build/${level#-}"
fi

if [[ -z "$epoch" ]]; then
    if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
        epoch=$(git log -1 --format=%ct)
    else
        epoch=1704067200
    fi
fi
[[ $epoch =~ ^[0-9]+$ ]] || die "invalid SOURCE_DATE_EPOCH '$epoch'"

target="$NPKLIBC_TARGET"
bundle="npklibc-$version-$target"
mkdir -p "$out_dir"

tmp_dirs=()
cleanup() {
    for d in "${tmp_dirs[@]}"; do
        rm -rf "$d"
    done
}
trap cleanup EXIT

pack_bundle() {
    local src_build=$1 dest_tar=$2
    local tmp
    tmp=$(mktemp -d "${TMPDIR:-/tmp}/npklibc-release.XXXXXX")
    tmp_dirs+=("$tmp")
    local stage="$tmp/$bundle"
    scripts/install.sh --prefix="$stage" --build-dir="$src_build" ${level:+--level="$level"} \
        --version="$version" --no-build --verify >/dev/null
    tar --sort=name --mtime="@$epoch" --owner=0 --group=0 --numeric-owner --format=gnu \
        -C "$tmp" -cf - "$bundle" | gzip -n > "$dest_tar"
    rm -rf "$tmp"
}

tarball="$out_dir/$bundle.tar.gz"
if [[ $verify_repro == 1 ]]; then
    [[ $no_build == 0 ]] || die "--verify-reproducible cannot be combined with --no-build"
    scripts/build.sh "$level" >/dev/null
    pack_bundle "$build_dir" "$out_dir/$bundle.first.tar.gz"
    scripts/build.sh "$level" >/dev/null
    pack_bundle "$build_dir" "$tarball"
    cmp "$out_dir/$bundle.first.tar.gz" "$tarball" \
        || die "reproducibility check failed: two clean builds produced different tarballs"
    rm -f "$out_dir/$bundle.first.tar.gz"
else
    if [[ $no_build == 0 ]]; then
        scripts/build.sh "$level" >/dev/null
    fi
    pack_bundle "$build_dir" "$tarball"
fi

level=$(built_level "$build_dir" "$level")
tar_sha=$(sha256sum "$tarball" | awk '{print $1}')
printf '%s  %s\n' "$tar_sha" "$bundle.tar.gz" > "$out_dir/$bundle.sha256"

{
    echo "version=$version"
    echo "abi=$NPKLIBC_ABI"
    echo "target=$target"
    echo "build_level=$level"
    echo "source_date_epoch=$epoch"
    echo "nitpick_commit=$NITPICK_COMMIT"
    echo "npkc_sha256=$NPKC_SHA256"
    echo "llvm_version=$LLVM_VERSION"
    echo "tarball=$bundle.tar.gz"
    echo "tarball_sha256=$tar_sha"
    for art in crt1.o libc.a rcrt1.o libc-pie.a dcrt1.o ld-npk.so.1 libnpkc.so.1; do
        art_sha=$(sha256sum "$build_dir/$art" | awk '{print $1}')
        echo "artifact_${art//./_}_sha256=$art_sha"
    done
} > "$out_dir/$bundle.metadata"

echo "Released $tarball (sha256 $tar_sha)"
