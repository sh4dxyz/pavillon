#!/usr/bin/env sh
# Installe PAVILLON.vst3. Par défaut : ~/.vst3 (utilisateur). --system : /usr/lib/vst3 (sudo requis).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
DEST="$HOME/.vst3"
SUDO=""
if [ "$1" = "--system" ]; then DEST=/usr/lib/vst3; [ "$(id -u)" -ne 0 ] && SUDO=sudo; fi
$SUDO mkdir -p "$DEST"
$SUDO rm -rf "$DEST/PAVILLON.vst3"
$SUDO cp -r "$HERE/PAVILLON.vst3" "$DEST/"
echo "PAVILLON installé dans $DEST/PAVILLON.vst3 — relancez le scan de plugins de votre DAW."
