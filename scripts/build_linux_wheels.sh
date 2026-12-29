#!/usr/bin/env bash
# Builds the sdist and one static Linux wheel per CPU into dist/ (or $1).
# Static musl binaries run on any distro, Alpine included. Needs: pip install build ziglang
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="${1:-dist}"
PY="$(command -v python3)"

"$PY" -m build --sdist --outdir "$OUT"
for arch in x86_64 aarch64; do
  ANARCHY_A_CC="$PY -m ziglang cc -target ${arch}-linux-musl -static -s" \
  ANARCHY_A_PLAT="manylinux_2_17_${arch}.manylinux2014_${arch}.musllinux_1_1_${arch}" \
    "$PY" -m build --wheel --outdir "$OUT"
done
ls -l "$OUT"
