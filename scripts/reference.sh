#!/usr/bin/env bash
# Only the tests need a reference archive. Never add its headers to npklibc.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
mkdir -p .tools/debs .tools/qoi build
fetch "$QOI_URL" .tools/qoi/qoi.h "$QOI_SHA256"
fetch "$MUSL_URL" .tools/debs/musl-dev.deb "$MUSL_SHA256"
rm -rf build/musl
dpkg-deb -x .tools/debs/musl-dev.deb build/musl
getconf GNU_LIBC_VERSION
echo "musl $(dpkg-deb -f .tools/debs/musl-dev.deb Version)"
