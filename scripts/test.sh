#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh
export LC_ALL=C TZ=UTC
ulimit -c 0  # isolated guard-page probes intentionally receive SIGSEGV
python3 scripts/check-plan.py
python3 scripts/inventory.py
scripts/reference.sh
BUILD_VA_PROBE=1 scripts/build.sh -O0
BUILD_VA_PROBE=1 scripts/build.sh -O2
artifacts=(libc.a crt1.o libc-pie.a rcrt1.o dcrt1.o ld-npk.so.1 libnpkc.so.1)
for file in "${artifacts[@]}"; do cp "build/O2/$file" "build/O2/first-$file"; done
scripts/build.sh -O2
for file in "${artifacts[@]}"; do cmp "build/O2/first-$file" "build/O2/$file"; done
# Refuse a stale adapter even when LLVM could silently bitcast the call.
sed 's/c_strlen"(ptr /c_strlen"(i64 /' build/O2/strings.ll >build/O2/drift.ll
if python3 scripts/abi.py strings build/O2/drift.ll >/dev/null 2>build/O2/drift.log; then
    die "signature change was accepted"
fi
grep -q 'Nitpick ABI mismatch.*c_strlen' build/O2/drift.log
python3 tests/run.py
echo "All npklibc checks passed"
