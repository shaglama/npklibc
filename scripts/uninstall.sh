#!/usr/bin/env bash
# Cleanly uninstall a manifest-tracked npklibc version from an installation prefix.
set -euo pipefail
export LC_ALL=C
cd "$(dirname "$0")/.."
source scripts/common.sh

usage() {
    cat <<'EOF'
usage: scripts/uninstall.sh --prefix=DIR [options]
  --prefix=DIR        Installation prefix (absolute, non-system path; required)
  --destdir=DIR       Optional staging root prepended to prefix
  --version=X.Y.Z     Installed version to remove (default: contents of VERSION)
EOF
}

prefix=""
destdir=""
version="$NPKLIBC_VERSION"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix=*) prefix="${1#--prefix=}"; shift ;;
        --prefix) prefix="${2:-}"; shift 2 ;;
        --destdir=*) destdir="${1#--destdir=}"; shift ;;
        --destdir) destdir="${2:-}"; shift 2 ;;
        --version=*) version="${1#--version=}"; shift ;;
        --version) version="${2:-}"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) die "unknown option '$1'" ;;
    esac
done

[[ -n "$prefix" ]] || { usage >&2; die "--prefix=DIR is required"; }
check_version "$version"

prefix=$(check_safe_prefix "$prefix")
if [[ -n "$destdir" ]]; then
    [[ "$destdir" == /* ]] || die "--destdir '$destdir' must be an absolute path"
    destdir=$(normalize_prefix "$destdir")
    stage=$(check_safe_prefix "${destdir}${prefix}")
else
    stage="$prefix"
fi

target="$NPKLIBC_TARGET"
meta_dir="$stage/share/npklibc/$version"
manifest="$meta_dir/MANIFEST.files"
[[ -f "$manifest" ]] || die "no installed npklibc $version manifest at '$manifest'"

# Check whether any other version remains installed under this prefix.
other_versions=()
if [[ -d "$stage/share/npklibc" ]]; then
    while IFS= read -r v; do
        [[ "$v" == "$version" ]] && continue
        [[ -f "$stage/share/npklibc/$v/MANIFEST.files" ]] && other_versions+=("$v")
    done < <(ls -1 "$stage/share/npklibc" | sort)
fi

shared_path() {
    case "$1" in
        bin/npk-cc|bin/npk-c++|bin/npk-ld|bin/npk-pkg-config|\
        lib/pkgconfig/npklibc.pc|lib/pkgconfig/npklibc-pie.pc|lib/pkgconfig/npklibc-shared.pc|\
        sysroot/"$target"/current)
            return 0
            ;;
        *) return 1 ;;
    esac
}

# Validate every manifest path stays strictly inside $stage before deleting anything.
paths_to_remove=()
while IFS= read -r line; do
    [[ -n "$line" ]] || continue
    kind="${line%% *}"
    rest="${line#* }"
    case "$kind" in
        F) rel="$rest" ;;
        L) rel="${rest%% -> *}" ;;
        *) die "corrupt manifest entry '$line'" ;;
    esac
    [[ "$rel" != /* ]] || die "refusing absolute path in manifest: '$rel'"
    [[ "/$rel/" != *"/../"* && "$rel" != ".." && "$rel" != "." ]] \
        || die "refusing traversal path in manifest: '$rel'"
    if [[ ${#other_versions[@]} -gt 0 ]] && shared_path "$rel"; then
        continue
    fi
    paths_to_remove+=("$rel")
done < "$manifest"

# Remove tracked files and symlinks.
for rel in "${paths_to_remove[@]}"; do
    full="$stage/$rel"
    if [[ -L "$full" || -f "$full" ]]; then
        rm -f "$full"
    fi
done

# Remove manifest files for this version.
rm -f "$meta_dir/MANIFEST.files" "$meta_dir/MANIFEST.sha256"

# If other versions remain and current pointed at the removed version, repoint current
# and update unversioned pkg-config Version fields to match the remaining active version.
if [[ ${#other_versions[@]} -gt 0 ]]; then
    latest="${other_versions[${#other_versions[@]}-1]}"
    cur="$stage/sysroot/$target/current"
    if [[ -L "$cur" && "$(readlink "$cur")" == "$version" ]]; then
        ln -sfn "$latest" "$cur"
        for pc in npklibc.pc npklibc-pie.pc npklibc-shared.pc; do
            if [[ -f "$stage/lib/pkgconfig/$pc" ]]; then
                sed -i "s/^Version: .*/Version: $latest/" "$stage/lib/pkgconfig/$pc"
            fi
        done
    fi
fi

# Prune empty directories strictly inside $stage (never deleting $stage or unrelated files).
for sub in "sysroot/$target/$version" "sysroot/$target" "sysroot" \
           "lib/pkgconfig" "lib" "bin" \
           "share/npklibc/$version" "share/npklibc" "share"; do
    dir="$stage/$sub"
    if [[ -d "$dir" ]]; then
        find "$dir" -depth -type d -empty -delete 2>/dev/null || true
    fi
done

echo "Uninstalled npklibc $version ($target) from $stage"
