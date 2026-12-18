#!/bin/sh
# Blender Reverb 63 - SPDX-License-Identifier: GPL-3.0-or-later
# usage: design/snap.sh <name>  -> design/shots/<name>_{0,1}.png (compact/expanded), theme via THEME env
cd "$(dirname "$0")/.."
mkdir -p design/shots
for e in 0 1; do
  V63_UI_SNAPSHOT="design/shots/$1_$e.ppm" V63_UI_EXPANDED=$e V63_UI_THEME=${THEME:-0} timeout 20 ./build/bin/BlenderReverb63.exe
  python -c "from PIL import Image; Image.open('design/shots/$1_$e.ppm').save('design/shots/$1_$e.png')" && rm "design/shots/$1_$e.ppm"
done
