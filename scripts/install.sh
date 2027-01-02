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
  --level=-O2|-O0     Build optimization level when building automatically (default: -O2)
  --version=X.Y.Z     Override package version (default: contents of VERSION)
  --no-build          Do not invoke scripts/build.sh; require existing artifacts
  --verify            Verify installed files against MANIFEST.sha256 after install
EOF
}

prefix=""
destdir=""
build_dir=""
level="-O2"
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
case "$level" in -O0|-O2) ;; *) die "unsupported --level '$level' (expected -O0 or -O2)" ;; esac

prefix=$(check_safe_prefix "$prefix")
if [[ -n "$destdir" ]]; then
    [[ "$destdir" == /* ]] || die "--destdir '$destdir' must be an absolute path"
    destdir=$(normalize_prefix "$destdir")
    stage=$(check_safe_prefix "${destdir}${prefix}")
else
    stage="$prefix"
fi

if [[ -z "$build_dir" ]]; then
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
    scripts/build.sh "$level"
    for art in "${artifacts[@]}"; do
        [[ -f "$build_dir/$art" ]] || die "missing artifact '$build_dir/$art' after build"
    done
fi

target="$NPKLIBC_TARGET"
abi="$NPKLIBC_ABI"
sys_rel="sysroot/$target/$version"
sys_dir="$stage/$sys_rel"
inc_dir="$sys_dir/usr/include"
lib_dir="$sys_dir/usr/lib"
pc_dir="$stage/lib/pkgconfig"
bin_dir="$stage/bin"
meta_dir="$stage/share/npklibc/$version"

# Clean any prior install of the exact same version before installing fresh files.
if [[ -f "$meta_dir/MANIFEST.files" ]]; then
    dest_arg=()
    [[ -n "$destdir" ]] && dest_arg=("--destdir=$destdir")
    scripts/uninstall.sh --prefix="$prefix" "${dest_arg[@]}" --version="$version" >/dev/null
fi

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
ln -sfn "$version" "$stage/sysroot/$target/current"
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

static_cflags="-fno-pie -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -isystem \${includedir}"
static_libs="-static -nostdlib -L\${libdir} -Wl,--gc-sections \${crt_static} \${libc_static}"
pie_cflags="-fPIE -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -isystem \${includedir}"
pie_libs="-nostdlib -L\${libdir} -Wl,-static,-pie,--no-dynamic-linker,-z,text,-z,now,-z,relro,-z,pack-relative-relocs,--gc-sections \${crt_pie} \${libc_pie}"
shared_cflags="-fPIC -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -isystem \${includedir}"
shared_libs="-pie -nostdlib -L\${libdir} -Wl,-z,text,-z,now,-z,relro,--allow-shlib-undefined,-dynamic-linker,\${interp},-rpath,\${libdir} \${crt_shared} \${libc_shared}"

write_pc "npklibc.pc" \
    "npklibc C standard library for $target (fixed static)" \
    "current" "$static_cflags" "$static_libs"
write_pc "npklibc-$version.pc" \
    "npklibc C standard library $version for $target (fixed static)" \
    "$version" "$static_cflags" "$static_libs"
write_pc "npklibc-pie.pc" \
    "npklibc C standard library for $target (static PIE)" \
    "current" "$pie_cflags" "$pie_libs"
write_pc "npklibc-shared.pc" \
    "npklibc C standard library for $target (shared interpreter + libnpkc.so.$abi)" \
    "current" "$shared_cflags" "$shared_libs"

# 4. Install relocatable toolchain wrapper scripts.
cat > "$bin_dir/npk-cc" <<EOF
#!/usr/bin/env bash
# Relocatable C compiler and linker wrapper targeting npklibc ($target).
set -euo pipefail
SELF_NAME="\$(basename "\$0")"
SELF_REAL="\$(readlink -f "\$0")"
ROOT="\$(cd "\$(dirname "\$SELF_REAL")/.." && pwd -P)"
ABI="$abi"
TARGET="$target"
if [[ "\$SELF_NAME" == npk-cc-* ]]; then
    VERSION="\${SELF_NAME#npk-cc-}"
else
    VERSION="\$(readlink "\$ROOT/sysroot/\$TARGET/current")"
fi
SYSROOT="\$ROOT/sysroot/\$TARGET/\$VERSION"
INCDIR="\$SYSROOT/usr/include"
LIBDIR="\$SYSROOT/usr/lib"

cc="\${NPK_CC:-gcc}"
ld="\${NPK_LD:-}"
mode="\${NPK_MODE:-static}"
cc_includes=0
compile_only=0
build_shared=0
user_args=()

while [[ \$# -gt 0 ]]; do
    case "\$1" in
        --version)
            echo "npk-cc (npklibc \$VERSION, \$TARGET, ABI \$ABI)"
            exit 0
            ;;
        --print-sysroot)
            echo "\$SYSROOT"
            exit 0
            ;;
        --print-target)
            echo "\$TARGET"
            exit 0
            ;;
        --print-abi)
            echo "\$ABI"
            exit 0
            ;;
        --mode=*) mode="\${1#--mode=}"; shift ;;
        --mode) mode="\${2:-}"; shift 2 ;;
        --cc=*) cc="\${1#--cc=}"; shift ;;
        --cc) cc="\${2:-}"; shift 2 ;;
        --ld=*) ld="\${1#--ld=}"; shift ;;
        --ld) ld="\${2:-}"; shift 2 ;;
        --cc-includes) cc_includes=1; shift ;;
        -static-pie) mode="pie"; shift ;;
        -c|-E|-S|-M|-MM|-fsyntax-only) compile_only=1; user_args+=("\$1"); shift ;;
        -shared) build_shared=1; user_args+=("\$1"); shift ;;
        -pthread) shift ;;
        *) user_args+=("\$1"); shift ;;
    esac
done

case "\$mode" in
    static|pie|shared) ;;
    *) echo "npk-cc: unsupported --mode '\$mode' (expected static, pie, or shared)" >&2; exit 2 ;;
esac

cflags=(-ffreestanding -fno-builtin -fno-stack-protector -nostdinc -isystem "\$INCDIR")
if [[ \$cc_includes == 1 ]]; then
    if [[ "\$(basename "\$cc")" == "npkcee" ]]; then
        cc_dir="\$(cd "\$(dirname "\$(command -v "\$cc")")/.." && pwd -P)/include/npkcee"
        [[ -d "\$cc_dir" ]] && cflags+=(-isystem "\$cc_dir")
    else
        cc_dir="\$("\$cc" -print-file-name=include)"
        [[ -d "\$cc_dir" ]] && cflags+=(-isystem "\$cc_dir")
    fi
fi

if [[ \$build_shared == 1 ]]; then
    cflags+=(-fPIC)
else
    case "\$mode" in
        static) cflags+=(-fno-pie) ;;
        pie) cflags+=(-fPIE) ;;
        shared) cflags+=(-fPIC) ;;
    esac
fi

if [[ \$compile_only == 1 ]]; then
    exec "\$cc" "\${cflags[@]}" "\${user_args[@]}"
fi

ld_flags=()
if [[ -n "\$ld" ]]; then
    if [[ "\$(basename "\$cc")" == "npkcee" ]]; then
        ld_flags+=("--ld-path=\$ld")
    else
        case "\$ld" in
            ld.lld|lld) ld_flags+=("-fuse-ld=lld") ;;
            ld.bfd|bfd) ld_flags+=("-fuse-ld=bfd") ;;
            *) ld_flags+=("-fuse-ld=\$ld") ;;
        esac
    fi
elif [[ "\$(basename "\$cc")" == "npkcee" ]] && command -v npkld >/dev/null 2>&1; then
    ld_flags+=("--ld-path=npkld")
fi

if [[ \$build_shared == 1 ]]; then
    exec "\$cc" "\${cflags[@]}" "\${ld_flags[@]}" -nostdlib -Wl,-z,text,-z,now,-z,relro "\${user_args[@]}"
fi

case "\$mode" in
    static)
        exec "\$cc" "\${cflags[@]}" "\${ld_flags[@]}" -static -nostdlib -L"\$LIBDIR" -Wl,--gc-sections \
            "\$LIBDIR/crt1.o" "\${user_args[@]}" "\$LIBDIR/libc.a"
        ;;
    pie)
        exec "\$cc" "\${cflags[@]}" "\${ld_flags[@]}" -nostdlib -L"\$LIBDIR" \
            -Wl,-static,-pie,--no-dynamic-linker,-z,text,-z,now,-z,relro,-z,pack-relative-relocs,--gc-sections \
            "\$LIBDIR/rcrt1.o" "\${user_args[@]}" "\$LIBDIR/libc-pie.a"
        ;;
    shared)
        exec "\$cc" "\${cflags[@]}" "\${ld_flags[@]}" -pie -nostdlib -L"\$LIBDIR" \
            -Wl,-z,text,-z,now,-z,relro,--allow-shlib-undefined,-dynamic-linker,"\$LIBDIR/ld-npk.so.\$ABI",-rpath,"\$LIBDIR" \
            "\$LIBDIR/dcrt1.o" "\${user_args[@]}" "\$LIBDIR/libnpkc.so.\$ABI"
        ;;
esac
EOF
chmod 0755 "$bin_dir/npk-cc"
record_file "bin/npk-cc"
ln -sfn "npk-cc" "$bin_dir/npk-cc-$version"
record_link "bin/npk-cc-$version" "npk-cc"

cat > "$bin_dir/npk-c++" <<EOF
#!/usr/bin/env bash
# Relocatable freestanding C++ wrapper targeting npklibc ($target), without libstdc++.
set -euo pipefail
SELF_REAL="\$(readlink -f "\$0")"
ROOT="\$(cd "\$(dirname "\$SELF_REAL")/.." && pwd -P)"
ABI="$abi"
TARGET="$target"
VERSION="\$(readlink "\$ROOT/sysroot/\$TARGET/current")"
SYSROOT="\$ROOT/sysroot/\$TARGET/\$VERSION"
INCDIR="\$SYSROOT/usr/include"
LIBDIR="\$SYSROOT/usr/lib"

cxx="\${NPK_CXX:-g++}"
ld="\${NPK_LD:-}"
mode="\${NPK_MODE:-static}"
compile_only=0
user_args=()

while [[ \$# -gt 0 ]]; do
    case "\$1" in
        --version)
            echo "npk-c++ (npklibc \$VERSION, \$TARGET, ABI \$ABI)"
            exit 0
            ;;
        --print-sysroot)
            echo "\$SYSROOT"
            exit 0
            ;;
        --mode=*) mode="\${1#--mode=}"; shift ;;
        --mode) mode="\${2:-}"; shift 2 ;;
        --cxx=*) cxx="\${1#--cxx=}"; shift ;;
        --cxx) cxx="\${2:-}"; shift 2 ;;
        --ld=*) ld="\${1#--ld=}"; shift ;;
        --ld) ld="\${2:-}"; shift 2 ;;
        -c|-E|-S|-M|-MM|-fsyntax-only) compile_only=1; user_args+=("\$1"); shift ;;
        -pthread) shift ;;
        *) user_args+=("\$1"); shift ;;
    esac
done

case "\$mode" in
    static|pie|shared) ;;
    *) echo "npk-c++: unsupported --mode '\$mode' (expected static, pie, or shared)" >&2; exit 2 ;;
esac

cxxflags=(-ffreestanding -fno-builtin -fno-stack-protector -fno-rtti -fno-exceptions -nostdinc -nostdinc++ -isystem "\$INCDIR")
case "\$mode" in
    static) cxxflags+=(-fno-pie) ;;
    pie) cxxflags+=(-fPIE) ;;
    shared) cxxflags+=(-fPIC) ;;
esac

if [[ \$compile_only == 1 ]]; then
    exec "\$cxx" "\${cxxflags[@]}" "\${user_args[@]}"
fi

ld_flags=()
if [[ -n "\$ld" ]]; then
    case "\$ld" in
        ld.lld|lld) ld_flags+=("-fuse-ld=lld") ;;
        ld.bfd|bfd) ld_flags+=("-fuse-ld=bfd") ;;
        *) ld_flags+=("-fuse-ld=\$ld") ;;
    esac
fi

case "\$mode" in
    static)
        exec "\$cxx" "\${cxxflags[@]}" "\${ld_flags[@]}" -static -nostdlib -Wl,--gc-sections \
            "\$LIBDIR/crt1.o" "\${user_args[@]}" "\$LIBDIR/libc.a"
        ;;
    pie)
        exec "\$cxx" "\${cxxflags[@]}" "\${ld_flags[@]}" -nostdlib \
            -Wl,-static,-pie,--no-dynamic-linker,-z,text,-z,now,-z,relro,-z,pack-relative-relocs,--gc-sections \
            "\$LIBDIR/rcrt1.o" "\${user_args[@]}" "\$LIBDIR/libc-pie.a"
        ;;
    shared)
        exec "\$cxx" "\${cxxflags[@]}" "\${ld_flags[@]}" -pie -nostdlib \
            -Wl,-z,text,-z,now,-z,relro,--allow-shlib-undefined,-dynamic-linker,"\$LIBDIR/ld-npk.so.\$ABI",-rpath,"\$LIBDIR" \
            "\$LIBDIR/dcrt1.o" "\${user_args[@]}" "\$LIBDIR/libnpkc.so.\$ABI"
        ;;
esac
EOF
chmod 0755 "$bin_dir/npk-c++"
record_file "bin/npk-c++"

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
        *) user_args+=("\$1"); shift ;;
    esac
done

case "\$mode" in
    static)
        exec "\$ld" -static --gc-sections "\$LIBDIR/crt1.o" "\${user_args[@]}" "\$LIBDIR/libc.a"
        ;;
    pie)
        exec "\$ld" -static -pie --no-dynamic-linker -z text -z now -z relro -z pack-relative-relocs --gc-sections \
            "\$LIBDIR/rcrt1.o" "\${user_args[@]}" "\$LIBDIR/libc-pie.a"
        ;;
    shared)
        exec "\$ld" -pie -z text -z now -z relro --allow-shlib-undefined \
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
record_file "share/npklibc/$version/LICENSE"
install -m 0644 data/UNICODE-LICENSE.txt "$meta_dir/UNICODE-LICENSE.txt"
record_file "share/npklibc/$version/UNICODE-LICENSE.txt"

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
record_file "share/npklibc/$version/METADATA"

# 6. Emit deterministic MANIFEST.files and MANIFEST.sha256.
printf '%s\n' "${manifest_files[@]}" | sort > "$meta_dir/MANIFEST.files"
chmod 0644 "$meta_dir/MANIFEST.files"

(
    cd "$stage"
    awk '$1 == "F" { print substr($0, 3) }' "share/npklibc/$version/MANIFEST.files" \
        | xargs -r sha256sum > "share/npklibc/$version/MANIFEST.sha256"
)
chmod 0644 "$meta_dir/MANIFEST.sha256"

if [[ $do_verify == 1 ]]; then
    (cd "$stage" && sha256sum --check --status "share/npklibc/$version/MANIFEST.sha256") \
        || die "manifest checksum verification failed in '$stage'"
fi

echo "Installed npklibc $version ($target) into $stage"
