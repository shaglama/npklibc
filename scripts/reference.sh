#!/usr/bin/env bash
# Only the tests need a reference libc. Never add its headers to npklibc.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
mkdir -p .tools/debs .tools/qoi .tools/programs build
fetch "$QOI_URL" .tools/qoi/qoi.h "$QOI_SHA256"
fetch "$XXHASH_URL" .tools/programs/xxhash.h "$XXHASH_SHA256"
fetch "$ZLIB_URL" .tools/programs/zlib.tar.gz "$ZLIB_SHA256"
fetch "$CHIBICC_URL" .tools/programs/chibicc.tar.gz "$CHIBICC_SHA256"
fetch "$LUA_URL" .tools/programs/lua.tar.gz "$LUA_SHA256"
fetch "$SQLITE_URL" .tools/programs/sqlite.zip "$SQLITE_SHA256"
fetch "$DASH_URL" .tools/programs/dash.tar.gz "$DASH_SHA256"
rm -rf build/sqlite
python3 - <<'PY'
from pathlib import Path
from zipfile import ZipFile

out = Path("build/sqlite")
out.mkdir()
with ZipFile(".tools/programs/sqlite.zip") as archive:
    for name in ("sqlite3.c", "sqlite3.h", "sqlite3ext.h", "shell.c"):
        (out / name).write_bytes(archive.read("sqlite-amalgamation-3500400/" + name))
PY
rm -rf build/lua
mkdir -p build/lua
tar -xzf .tools/programs/lua.tar.gz --strip-components=1 -C build/lua
rm -rf build/chibicc
mkdir -p build/chibicc
tar -xzf .tools/programs/chibicc.tar.gz --strip-components=1 -C build/chibicc
rm -rf build/zlib
mkdir -p build/zlib
tar -xzf .tools/programs/zlib.tar.gz --strip-components=1 -C build/zlib
rm -rf build/dash
mkdir -p build/dash
tar -xzf .tools/programs/dash.tar.gz --strip-components=1 -C build/dash
fetch "$MUSL_URL" .tools/debs/musl-dev.deb "$MUSL_SHA256"
fetch "$MUSL_RUNTIME_URL" .tools/debs/musl.deb "$MUSL_RUNTIME_SHA256"
rm -rf build/musl
dpkg-deb -x .tools/debs/musl-dev.deb build/musl
dpkg-deb -x .tools/debs/musl.deb build/musl
getconf GNU_LIBC_VERSION
echo "musl $(dpkg-deb -f .tools/debs/musl-dev.deb Version)"
