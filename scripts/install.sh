#!/usr/bin/env bash
# Install a versioned, relocatable npklibc sysroot, pkg-config files and toolchain wrappers.
# Never installs over system libraries.
set -euo pipefail
umask 022
export LC_ALL=C
cd "$(dirname "$0")/.."
source scripts/common.sh

usage() {
    cat <<'EOF'
usage: scripts/install.sh --prefix=DIR [options]
  --prefix=DIR        Target installation prefix (absolute, non-system path; required)
  --destdir=DIR       Optional staging root prepended to prefix
  --build-dir=DIR     Directory containing built artifacts (default: build/O2 or build/O0)
  --level=-O2|-O0     Build optimization level when building automatically (default: -O2),
                      or the level that existing artifacts must have been built at
  --version=X.Y.Z     Override package version (default: contents of VERSION)
  --no-build          Do not invoke scripts/build.sh; require existing artifacts
  --verify            Verify the new files against MANIFEST.sha256 before installing them

The new files are complete before any of them replaces an installed one. A failed or
interrupted installation leaves the previous one as it was.
EOF
}

prefix=""
destdir=""
build_dir=""
level=""
version="$NPKLIBC_VERSION"
no_build=0
do_verify=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix=*) prefix="${1#--prefix=}"; shift ;;
        --prefix) prefix="${2:-}"; shift 2 ;;
        --destdir=*) destdir="${1#--destdir=}"; shift ;;
        --destdir) destdir="${2:-}"; shift 2 ;;
        --build-dir=*) build_dir="${1#--build-dir=}"; shift ;;
        --build-dir) build_dir="${2:-}"; shift 2 ;;
        --level=*) level="${1#--level=}"; shift ;;
        --level) level="${2:-}"; shift 2 ;;
        --version=*) version="${1#--version=}"; shift ;;
        --version) version="${2:-}"; shift 2 ;;
        --no-build) no_build=1; shift ;;
        --verify) do_verify=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) die "unknown option '$1'" ;;
    esac
done

[[ -n "$prefix" ]] || { usage >&2; die "--prefix=DIR is required"; }
check_version "$version"
case "$level" in ""|-O0|-O2) ;; *) die "unsupported --level '$level' (expected -O0 or -O2)" ;; esac

prefix=$(check_safe_prefix "$prefix")
if [[ -n "$destdir" ]]; then
    [[ "$destdir" == /* ]] || die "--destdir '$destdir' must be an absolute path"
    destdir=$(normalize_prefix "$destdir")
    stage=$(check_safe_prefix "${destdir}${prefix}")
else
    stage="$prefix"
fi

if [[ -z "$build_dir" ]]; then
    level="${level:--O2}"
    build_dir="build/${level#-}"
fi

artifacts=(crt1.o libc.a rcrt1.o libc-pie.a dcrt1.o ld-npk.so.1 libnpkc.so.1)
missing=0
for art in "${artifacts[@]}"; do
    [[ -f "$build_dir/$art" ]] || missing=1
done
if [[ $missing == 1 ]]; then
    if [[ $no_build == 1 ]]; then
        die "missing built artifacts in '$build_dir' (--no-build set)"
    fi
    scripts/build.sh "${level:--O2}"
    for art in "${artifacts[@]}"; do
        [[ -f "$build_dir/$art" ]] || die "missing artifact '$build_dir/$art' after build"
    done
fi

level=$(built_level "$build_dir" "$level")

# Stage inside the prefix, so that the last step only renames within one filesystem.
mkdir -p "$stage"
work=$(mktemp -d "$stage/.npklibc-install.XXXXXX")
trap 'rm -rf "${work:?}" || true' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
trap 'exit 129' HUP

target="$NPKLIBC_TARGET"
abi="$NPKLIBC_ABI"
sys_rel="sysroot/$target/$version"
meta_rel="share/npklibc/$version"
new="$work/new"
sys_dir="$new/$sys_rel"
inc_dir="$sys_dir/usr/include"
lib_dir="$sys_dir/usr/lib"
pc_dir="$new/lib/pkgconfig"
bin_dir="$new/bin"
meta_dir="$new/$meta_rel"

mkdir -p "$inc_dir" "$lib_dir" "$pc_dir" "$bin_dir" "$meta_dir"

manifest_files=()
record_file() { manifest_files+=("F $1"); }
record_link() { manifest_files+=("L $1 -> $2"); }

# 1. Install all headers deterministically.
while IFS= read -r rel; do
    dest="$inc_dir/$rel"
    mkdir -p "$(dirname "$dest")"
    install -m 0644 "include/$rel" "$dest"
    record_file "$sys_rel/usr/include/$rel"
done < <(cd include && find . -type f -name '*.h' | sed 's|^\./||' | sort)

# 2. Install startup objects, static/PIE archives, interpreter and shared libc.
for obj in crt1.o libc.a rcrt1.o libc-pie.a dcrt1.o; do
    install -m 0644 "$build_dir/$obj" "$lib_dir/$obj"
    record_file "$sys_rel/usr/lib/$obj"
done
for dso in ld-npk.so.1 libnpkc.so.1; do
    install -m 0755 "$build_dir/$dso" "$lib_dir/$dso"
    record_file "$sys_rel/usr/lib/$dso"
done
ln -sfn "libnpkc.so.$abi" "$lib_dir/libnpkc.so"
record_link "$sys_rel/usr/lib/libnpkc.so" "libnpkc.so.$abi"

# Deterministic empty stub archives for standard POSIX -lm/-lpthread/-ldl/-lrt flags
# (all symbols live in libc.a / libc-pie.a / libnpkc.so.1).
for stub in libm.a libpthread.a libdl.a librt.a; do
    printf '!<arch>\n' > "$lib_dir/$stub"
    chmod 0644 "$lib_dir/$stub"
    record_file "$sys_rel/usr/lib/$stub"
done

# Convenience top-level symlinks inside the versioned sysroot and version selector.
ln -sfn "usr/include" "$sys_dir/include"
record_link "$sys_rel/include" "usr/include"
ln -sfn "usr/lib" "$sys_dir/lib"
record_link "$sys_rel/lib" "usr/lib"
ln -sfn "$version" "$new/sysroot/$target/current"
record_link "sysroot/$target/current" "$version"

# 3. Install relocatable pkg-config files.
write_pc() {
    local name=$1 desc=$2 sys_ver=$3 cflags=$4 libs=$5
    cat > "$pc_dir/$name" <<EOF
prefix=\${pcfiledir}/../..
target=$target
abi=$abi
sysroot=\${prefix}/sysroot/\${target}/$sys_ver
includedir=\${sysroot}/usr/include
libdir=\${sysroot}/usr/lib
interp=\${libdir}/ld-npk.so.$abi
crt_static=\${libdir}/crt1.o
crt_pie=\${libdir}/rcrt1.o
crt_shared=\${libdir}/dcrt1.o
libc_static=\${libdir}/libc.a
libc_pie=\${libdir}/libc-pie.a
libc_shared=\${libdir}/libnpkc.so.$abi

Name: ${name%.pc}
Description: $desc
Version: $version
Cflags: $cflags
Libs: $libs
EOF
    chmod 0644 "$pc_dir/$name"
    record_file "lib/pkgconfig/$name"
}

# No -ffreestanding: Clang would give main no implicit return value and mangle it in C++.
static_cflags="-fno-pie -fno-builtin -fno-stack-protector -nostdinc -isystem \${includedir}"
static_libs="-static -nostdlib -L\${libdir} -Wl,--gc-sections \${crt_static} \${libc_static}"
pie_cflags="-fPIE -fno-builtin -fno-stack-protector -nostdinc -isystem \${includedir}"
pie_libs="-nostdlib -L\${libdir} -Wl,-static,-pie,--no-dynamic-linker,-z,text,-z,now,-z,relro,-z,pack-relative-relocs,--gc-sections \${crt_pie} \${libc_pie}"
shared_cflags="-fPIC -fno-builtin -fno-stack-protector -nostdinc -isystem \${includedir}"
shared_libs="-pie -nostdlib -L\${libdir} -Wl,-z,text,-z,now,-z,relro,--allow-shlib-undefined -Xlinker -dynamic-linker -Xlinker \${interp} -Xlinker -rpath -Xlinker \${libdir} \${crt_shared} \${libc_shared}"

write_pc "npklibc.pc" \
    "npklibc C standard library for $target (fixed static)" \
    "current" "$static_cflags" "$static_libs"
write_pc "npklibc-$version.pc" \
    "npklibc C standard library $version for $target (fixed static)" \
    "$version" "$static_cflags" "$static_libs"
write_pc "npklibc-pie.pc" \
    "npklibc C standard library for $target (static PIE)" \
    "current" "$pie_cflags" "$pie_libs"
# Programs record the interpreter path. Keep it matched to the startup object they contain.
write_pc "npklibc-shared.pc" \
    "npklibc C standard library for $target (shared interpreter + libnpkc.so.$abi)" \
    "$version" "$shared_cflags" "$shared_libs"

# 4. Install relocatable toolchain wrapper scripts.
# The C and C++ drivers differ in their compiler and language options.
write_driver() {
    local name=$1 language=$2 compiler=$3 options=$4
    cat > "$bin_dir/$name" <<EOF
#!/usr/bin/env bash
# Relocatable $language compiler and linker wrapper targeting npklibc ($target).
set -euo pipefail
NAME="$name"
ABI="$abi"
TARGET="$target"
cc="$compiler"
cflags=($options)
EOF
    cat >> "$bin_dir/$name" <<'EOF'
SELF_NAME="$(basename "$0")"
SELF_REAL="$(readlink -f "$0")"
ROOT="$(cd "$(dirname "$SELF_REAL")/.." && pwd -P)"
if [[ "$SELF_NAME" == "$NAME"-* ]]; then
    VERSION="${SELF_NAME#"$NAME"-}"
else
    VERSION="$(readlink "$ROOT/sysroot/$TARGET/current")"
fi
SYSROOT="$ROOT/sysroot/$TARGET/$VERSION"
LIBDIR="$SYSROOT/usr/lib"
cflags+=(-nostdinc -isystem "$SYSROOT/usr/include")

ld="${NPK_LD:-}"
mode="${NPK_MODE:-static}"
cc_includes=0
show_version=0
compile_only=0
build_shared=0
partial=0
inputs=0
with_libc=0
files=0
queries=()
language_reset=()
user_args=()

# Split a response file into the array words with the quoting rules of GCC and Clang.
read_words() {
    local ch word="" quote="" any=""
    words=()
    while IFS= read -r -N1 ch; do
        if [[ "$ch" == \\ ]]; then
            IFS= read -r -N1 ch || ch=""
            word+="$ch"; any=1
        elif [[ -n "$quote" ]]; then
            if [[ "$ch" == "$quote" ]]; then quote=""; else word+="$ch"; fi
        elif [[ "$ch" == [\'\"] ]]; then
            quote="$ch"; any=1
        elif [[ "$ch" == [[:space:]] ]]; then
            [[ -z "$any" ]] || words+=("$word")
            word=""; any=""
        else
            word+="$ch"; any=1
        fi
    done < "$1"
    [[ -z "$any" ]] || words+=("$word")
}

while [[ $# -gt 0 ]]; do
    arg="$1"
    shift
    case "$arg" in
        --version) show_version=1 ;;
        --print-sysroot|-print-sysroot) echo "$SYSROOT"; exit 0 ;;
        --print-target) echo "$TARGET"; exit 0 ;;
        --print-abi) echo "$ABI"; exit 0 ;;
        --mode|--cc|--cxx|--ld)
            set -- "$arg=${1:-}" "${@:2}" ;;
        --mode=*) mode="${arg#*=}" ;;
        --cc=*|--cxx=*) cc="${arg#*=}" ;;
        --ld=*) ld="${arg#*=}" ;;
        --cc-includes) cc_includes=1 ;;
        -static) mode="static" ;;
        -static-pie) mode="pie" ;;
        -pthread) ;;
        -lc) with_libc=1 ;;
        -c|-E|-S|-M|-MM|-fsyntax-only) compile_only=1; user_args+=("$arg") ;;
        -shared) build_shared=1; user_args+=("$arg") ;;
        -r) partial=1; user_args+=("$arg") ;;
        -print-*|--print-*) queries=(-B"$LIBDIR/"); user_args+=("$arg") ;;
        # The next argument is a value, whatever it looks like.
        -x|-o|-D|-U|-I|-L|-l|-T|-u|-z|-e|-A|-B|-MF|-MT|-MQ|-include|-imacros|-isystem|-iquote|-idirafter|\
        -iprefix|-iwithprefix|-iwithprefixbefore|-isysroot|-imultilib|-Xlinker|-Xassembler|-Xpreprocessor|\
        -Xclang|-mllvm|-target|-arch|-aux-info|-dumpbase|-dumpbase-ext|-dumpdir|-wrapper|--param)
            [[ "$arg" != -x ]] || language_reset=(-x none)
            user_args+=("$arg" "${@:1:1}")
            shift $(($# > 0)) ;;
        -x*) language_reset=(-x none); user_args+=("$arg") ;;
        @*)
            if [[ -f "${arg#@}" ]]; then
                ((++files <= 2000)) || { echo "$NAME: too many @-files" >&2; exit 2; }
                read_words "${arg#@}"
                set -- "${words[@]}" "$@"
            else
                inputs=1; user_args+=("$arg")
            fi ;;
        -|[!-]*) inputs=1; user_args+=("$arg") ;;
        *) user_args+=("$arg") ;;
    esac
done

if [[ $show_version == 1 ]]; then
    echo "$NAME (npklibc $VERSION, $TARGET, ABI $ABI)"
    exec "$cc" --version
fi

case "$mode" in
    static|pie|shared) ;;
    *) echo "$NAME: unsupported --mode '$mode' (expected static, pie, or shared)" >&2; exit 2 ;;
esac

npkcee=0
[[ "$(basename "$cc")" != "npkcee" ]] || npkcee=1
if [[ $cc_includes == 1 ]]; then
    if [[ $npkcee == 1 ]]; then
        cc_dir="$(cd "$(dirname "$(command -v "$cc")")/.." && pwd -P)/include/npkcee"
    else
        cc_dir="$("$cc" -print-file-name=include)"
    fi
    [[ ! -d "$cc_dir" ]] || cflags+=(-isystem "$cc_dir")
fi

if [[ $build_shared == 1 ]]; then
    cflags+=(-fPIC)
else
    case "$mode" in
        static) cflags+=(-fno-pie) ;;
        pie) cflags+=(-fPIE) ;;
        shared) cflags+=(-fPIC) ;;
    esac
fi

if [[ $compile_only == 1 ]]; then
    exec "$cc" "${cflags[@]}" "${user_args[@]}"
fi

ld_flags=()
if [[ -n "$ld" ]]; then
    if [[ $npkcee == 1 ]]; then
        ld_flags+=("--ld-path=$ld")
    else
        case "$ld" in
            ld.lld|lld) ld_flags+=("-fuse-ld=lld") ;;
            ld.bfd|bfd) ld_flags+=("-fuse-ld=bfd") ;;
            *) ld_flags+=("-fuse-ld=$ld") ;;
        esac
    fi
elif [[ $npkcee == 1 ]] && command -v npkld >/dev/null 2>&1; then
    ld_flags+=("--ld-path=npkld")
fi

# Without an input file this is a question for the compiler, such as -v or -dumpmachine.
if [[ $inputs == 0 ]]; then
    exec "$cc" "${ld_flags[@]}" "${queries[@]}" "${user_args[@]}"
fi

link=("$cc" "${cflags[@]}" "${ld_flags[@]}" -nostdlib)
if [[ $partial == 1 ]]; then
    exec "${link[@]}" "${user_args[@]}"
fi

# The compiler calls its own support archive, libgcc, for operations such as
# 128-bit division or complex multiplication. It belongs to the compiler and
# needs no system library. The C library comes first and can satisfy it.
support=()
if [[ $npkcee == 0 ]]; then
    libgcc="$("$cc" -print-libgcc-file-name 2>/dev/null)" || libgcc=""
    [[ ! -f "$libgcc" ]] || support=("$libgcc")
fi
with_support() {
    archives=("${language_reset[@]}" "$1")
    [[ ${#support[@]} == 0 ]] || archives+=("${support[@]}" "$1")
}

# A path may contain a comma, which -Wl would split.
link+=(-L"$LIBDIR")
if [[ $build_shared == 1 ]]; then
    archives=("${language_reset[@]}" "${support[@]}")
    [[ $with_libc == 0 ]] || with_support "$LIBDIR/libnpkc.so.$ABI"
    exec "${link[@]}" -Wl,-z,text,-z,now,-z,relro "${user_args[@]}" "${archives[@]}"
fi

case "$mode" in
    static)
        with_support "$LIBDIR/libc.a"
        exec "${link[@]}" -static -Wl,--gc-sections \
            "$LIBDIR/crt1.o" "${user_args[@]}" "${archives[@]}"
        ;;
    pie)
        with_support "$LIBDIR/libc-pie.a"
        exec "${link[@]}" \
            -Wl,-static,-pie,--no-dynamic-linker,-z,text,-z,now,-z,relro,-z,pack-relative-relocs,--gc-sections \
            "$LIBDIR/rcrt1.o" "${user_args[@]}" "${archives[@]}"
        ;;
    shared)
        with_support "$LIBDIR/libnpkc.so.$ABI"
        exec "${link[@]}" -pie -Wl,-z,text,-z,now,-z,relro,--allow-shlib-undefined \
            -Xlinker -dynamic-linker -Xlinker "$LIBDIR/ld-npk.so.$ABI" -Xlinker -rpath -Xlinker "$LIBDIR" \
            "$LIBDIR/dcrt1.o" "${user_args[@]}" "${archives[@]}"
        ;;
esac
EOF
    chmod 0755 "$bin_dir/$name"
    record_file "bin/$name"
}

common="-fno-builtin -fno-stack-protector"
write_driver npk-cc "C" '${NPK_CC:-gcc}' "$common"
write_driver npk-c++ "freestanding C++" '${NPK_CXX:-g++}' "$common -fno-rtti -fno-exceptions -nostdinc++"
ln -sfn "npk-cc" "$bin_dir/npk-cc-$version"
record_link "bin/npk-cc-$version" "npk-cc"

cat > "$bin_dir/npk-ld" <<EOF
#!/usr/bin/env bash
# Relocatable linker wrapper targeting npklibc ($target).
set -euo pipefail
SELF_REAL="\$(readlink -f "\$0")"
ROOT="\$(cd "\$(dirname "\$SELF_REAL")/.." && pwd -P)"
ABI="$abi"
TARGET="$target"
VERSION="\$(readlink "\$ROOT/sysroot/\$TARGET/current")"
SYSROOT="\$ROOT/sysroot/\$TARGET/\$VERSION"
LIBDIR="\$SYSROOT/usr/lib"

ld="\${NPK_LD:-ld.lld}"
mode="\${NPK_MODE:-static}"
partial=0
user_args=()

while [[ \$# -gt 0 ]]; do
    case "\$1" in
        --version)
            echo "npk-ld (npklibc \$VERSION, \$TARGET, ABI \$ABI)"
            exit 0
            ;;
        --print-sysroot)
            echo "\$SYSROOT"
            exit 0
            ;;
        --mode=*) mode="\${1#--mode=}"; shift ;;
        --mode) mode="\${2:-}"; shift 2 ;;
        --ld=*) ld="\${1#--ld=}"; shift ;;
        --ld) ld="\${2:-}"; shift 2 ;;
        -r|--relocatable|-shared|--shared) partial=1; user_args+=("\$1"); shift ;;
        *) user_args+=("\$1"); shift ;;
    esac
done

# An object or a library for a later link needs no startup files.
if [[ \$partial == 1 ]]; then
    exec "\$ld" -L"\$LIBDIR" "\${user_args[@]}"
fi

case "\$mode" in
    static)
        exec "\$ld" -static -L"\$LIBDIR" --gc-sections "\$LIBDIR/crt1.o" "\${user_args[@]}" "\$LIBDIR/libc.a"
        ;;
    pie)
        exec "\$ld" -static -pie -L"\$LIBDIR" --no-dynamic-linker -z text -z now -z relro -z pack-relative-relocs --gc-sections \
            "\$LIBDIR/rcrt1.o" "\${user_args[@]}" "\$LIBDIR/libc-pie.a"
        ;;
    shared)
        exec "\$ld" -pie -L"\$LIBDIR" -z text -z now -z relro --allow-shlib-undefined \
            -dynamic-linker "\$LIBDIR/ld-npk.so.\$ABI" -rpath "\$LIBDIR" \
            "\$LIBDIR/dcrt1.o" "\${user_args[@]}" "\$LIBDIR/libnpkc.so.\$ABI"
        ;;
    *)
        echo "npk-ld: unsupported --mode '\$mode' (expected static, pie, or shared)" >&2
        exit 2
        ;;
esac
EOF
chmod 0755 "$bin_dir/npk-ld"
record_file "bin/npk-ld"

cat > "$bin_dir/npk-pkg-config" <<'EOF'
#!/usr/bin/env bash
# Relocatable pkg-config wrapper scoped exclusively to this npklibc installation.
set -euo pipefail
SELF_REAL="$(readlink -f "$0")"
ROOT="$(cd "$(dirname "$SELF_REAL")/.." && pwd -P)"
export PKG_CONFIG_LIBDIR="$ROOT/lib/pkgconfig"
export PKG_CONFIG_PATH="${NPK_PKG_CONFIG_EXTRA:-}"
exec pkg-config "$@"
EOF
chmod 0755 "$bin_dir/npk-pkg-config"
record_file "bin/npk-pkg-config"

# 5. Install licenses and deterministic build metadata.
install -m 0644 LICENSE "$meta_dir/LICENSE"
record_file "$meta_rel/LICENSE"
install -m 0644 data/UNICODE-LICENSE.txt "$meta_dir/UNICODE-LICENSE.txt"
record_file "$meta_rel/UNICODE-LICENSE.txt"

cat > "$meta_dir/METADATA" <<EOF
version=$version
abi=$abi
target=$target
build_level=$level
nitpick_commit=$NITPICK_COMMIT
npkc_sha256=$NPKC_SHA256
llvm_version=$LLVM_VERSION
EOF
chmod 0644 "$meta_dir/METADATA"
record_file "$meta_rel/METADATA"

# 6. Emit deterministic MANIFEST.files and MANIFEST.sha256.
printf '%s\n' "${manifest_files[@]}" | sort > "$meta_dir/MANIFEST.files"
chmod 0644 "$meta_dir/MANIFEST.files"

# The next version replaces the shared files, so only the others have lasting checksums.
own=()
for entry in "${manifest_files[@]}"; do
    path="${entry#F }"
    [[ "$entry" != "F "* ]] || shared_path "$path" || own+=("$path")
done
(cd "$new" && printf '%s\0' "${own[@]}" | sort -z | xargs -0 sha256sum) > "$meta_dir/MANIFEST.sha256"
chmod 0644 "$meta_dir/MANIFEST.sha256"

if [[ $do_verify == 1 ]]; then
    (cd "$new" && sha256sum --check --status "$meta_rel/MANIFEST.sha256") \
        || die "manifest checksum verification failed for '$stage'"
fi

# 7. Put the finished files in place, this version's directories first and "current" last.
others=()
while IFS= read -r entry; do
    path="${entry#? }"
    path="${path%% -> *}"
    [[ "$path" == "$sys_rel/"* || "$path" == "$meta_rel/"* ]] || others+=("$path")
done < "$meta_dir/MANIFEST.files"
status=0
python3 scripts/swap.py "$new" "$stage" "$sys_rel" "$meta_rel" -- "${others[@]}" || status=$?
if ((status > 1)); then
    trap - EXIT
    die "the previous files that could not be restored are in '$work'"
fi
((status == 0)) || exit 1

echo "Installed npklibc $version ($target) into $stage"
