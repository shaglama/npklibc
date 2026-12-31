#!/usr/bin/env bash
# Noble packages and bootstrap pins from the nitgb hosted CI plan.
set -euo pipefail
cd "$(dirname "$0")/../.."
source scripts/common.sh

mkdir -p .tools/debs
debs=()
while IFS=: read -r pkg sha; do
    file="${pkg}_${LLVM_DEB_VER}_amd64.deb"
    fetch "$LLVM_POOL/$file" ".tools/debs/$file" "$sha"
    debs+=("$PWD/.tools/debs/$file")
done <<< "$LLVM_DEBS"

if [[ ${NPKLIBC_CI_SKIP_APT:-0} != 1 ]]; then
    [[ ${RUNNER_ENVIRONMENT:-} == github-hosted ]] || die "local trial requires NPKLIBC_CI_SKIP_APT=1"
    sudo apt-get update -qq
    sudo apt-get install -y -qq --no-install-recommends nasm libmpfr6 libmpc3 "${debs[@]}"
fi
scripts/toolchain.sh
