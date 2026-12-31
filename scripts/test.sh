#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
export LC_ALL=C TZ=UTC
ulimit -c 0  # isolated guard-page probes intentionally receive SIGSEGV
python3 scripts/check-plan.py
scripts/reference.sh
BUILD_VA_PROBE=1 scripts/build.sh -O0
BUILD_VA_PROBE=1 scripts/build.sh -O2
cp build/O2/libc.a build/O2/first.a
cp build/O2/crt1.o build/O2/first.o
scripts/build.sh -O2
cmp build/O2/first.a build/O2/libc.a
cmp build/O2/first.o build/O2/crt1.o
# Refuse a stale adapter even when LLVM could silently bitcast the call.
sed 's/c_strlen"(ptr /c_strlen"(i64 /' build/O2/strings.ll >build/O2/drift.ll
if python3 scripts/abi.py strings build/O2/drift.ll >/dev/null 2>build/O2/drift.log; then
    die "signature change was accepted"
fi
grep -q 'Nitpick ABI mismatch.*c_strlen' build/O2/drift.log
python3 tests/run.py
echo "All npklibc checks passed"
