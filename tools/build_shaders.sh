#!/bin/sh
# Ricompila gli shader dell'app. Serve solo se si modifica un file in app/shaders:
# i .qsb compilati sono nel repository, quindi per costruire l'app non occorre Qt Shader Tools.
# qsb fa parte di Qt Shader Tools (Linux: pacchetto qt6-shadertools-dev; Windows: Qt Maintenance Tool).
set -e
QSB=${QSB:-$(command -v qsb || echo /usr/lib/qt6/bin/qsb)}
cd "$(dirname "$0")/../app"
for f in shaders/*.frag; do
  "$QSB" --glsl "100 es,120,150" --hlsl 50 --msl 12 -o "resources/shaders/$(basename "$f").qsb" "$f"
done
