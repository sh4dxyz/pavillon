#!/usr/bin/env bash
# macOS : build universel (arm64 + x86_64) puis dist/PAVILLON-<version>-macOS.pkg (VST3 + AU).
set -euo pipefail
cd "$(dirname "$0")/.."
VER=$(sed -n 's/^project(PAVILLON VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
cmake -S . -B build-mac -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-mac --target Pavillon_VST3 Pavillon_AU -j"$(sysctl -n hw.ncpu)"
A=build-mac/Pavillon_artefacts/Release
ROOT=dist/pkgroot; rm -rf "$ROOT"; mkdir -p "$ROOT/Library/Audio/Plug-Ins/VST3" "$ROOT/Library/Audio/Plug-Ins/Components"
cp -R "$A/VST3/PAVILLON.vst3" "$ROOT/Library/Audio/Plug-Ins/VST3/"
cp -R "$A/AU/PAVILLON.component" "$ROOT/Library/Audio/Plug-Ins/Components/"
# Signature : IDENTITY="Developer ID Application: ..." (sinon signature ad hoc, Gatekeeper avertira)
codesign --force --deep -s "${IDENTITY:--}" "$ROOT"/Library/Audio/Plug-Ins/VST3/PAVILLON.vst3 "$ROOT"/Library/Audio/Plug-Ins/Components/PAVILLON.component
pkgbuild --root "$ROOT" --identifier com.bigmah.pavillon --version "$VER" --install-location / "dist/PAVILLON-$VER-macOS.pkg"
echo "-> dist/PAVILLON-$VER-macOS.pkg"
