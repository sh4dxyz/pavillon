#!/usr/bin/env bash
# Crée dist/PAVILLON-<version>-linux-x86_64.tar.gz (VST3 + install.sh) à partir du build.
set -euo pipefail
cd "$(dirname "$0")/.."
VER=$(sed -n 's/^project(PAVILLON VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
SRC=build/Pavillon_artefacts/Release/VST3/PAVILLON.vst3
[ -d "$SRC" ] || { echo "Build manquant : lancez scripts/build-linux.sh"; exit 1; }
OUT=dist/PAVILLON-$VER-linux-x86_64
rm -rf "$OUT" && mkdir -p "$OUT"
cp -r "$SRC" "$OUT/"
cp installer/install.sh installer/uninstall.sh installer/README.txt "$OUT/"
chmod +x "$OUT"/*.sh
tar -C dist -czf "$OUT.tar.gz" "$(basename "$OUT")"
echo "-> $OUT.tar.gz"
