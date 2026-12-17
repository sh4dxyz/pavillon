#!/usr/bin/env bash
# Build VST3 Linux (x86_64, glibc >= 2.31). Utilisation : scripts/build-linux.sh
# Variables : PAVILLON_JUCE_DIR (checkout JUCE local, sinon téléchargé), CC/CXX (sinon compilateur système).
set -euo pipefail
cd "$(dirname "$0")/.."
ARGS=(-S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release)
[ -n "${PAVILLON_JUCE_DIR:-}" ] && ARGS+=(-DPAVILLON_JUCE_DIR="$PAVILLON_JUCE_DIR")
cmake "${ARGS[@]}"
cmake --build build --target Pavillon_VST3 PavillonTest -j"$(nproc)"
