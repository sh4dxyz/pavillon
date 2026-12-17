#!/usr/bin/env sh
rm -rf "$HOME/.vst3/PAVILLON.vst3"
[ -d /usr/lib/vst3/PAVILLON.vst3 ] && { sudo rm -rf /usr/lib/vst3/PAVILLON.vst3 || true; }
echo "PAVILLON désinstallé."
