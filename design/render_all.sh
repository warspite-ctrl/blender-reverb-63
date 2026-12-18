#!/bin/sh
# Blender Reverb 63 - SPDX-License-Identifier: GPL-3.0-or-later
# Renders every GUI asset into design/render with Blender (about 20 min on a CPU),
# then packs them into src/UiAssets.hpp and src/UiLayout.hpp.
# Needs Blender 5.x (tested with 5.3) and Python 3 with Pillow.
# Set BLENDER to the blender executable if it is not on PATH.
set -e
cd "$(dirname "$0")"
B="${BLENDER:-blender}"
# Blender needs an absolute output path; pwd -W gives the Windows form under Git Bash
O="$(pwd -W 2>/dev/null || pwd)/render"
mkdir -p render
python make_logo_png.py
"$B" -b --factory-startup -P make_cabinet_blender.py -- "$O" cab_brown 64 > render/log_cab_brown.txt 2>&1 &
"$B" -b --factory-startup -P make_cabinet_blender.py -- "$O" cab_blonde 64 > render/log_cab_blonde.txt 2>&1
wait
"$B" -b --factory-startup -P make_cabinet_blender.py -- "$O" knobs_brown 48 > render/log_k_brown.txt 2>&1 &
"$B" -b --factory-startup -P make_cabinet_blender.py -- "$O" knobs_blonde 48 > render/log_k_blonde.txt 2>&1
wait
"$B" -b --factory-startup -P make_gui_blender.py -- "$O" all 64 > render/log_studio.txt 2>&1
if grep -il "traceback" render/log_*.txt; then echo "Blender reported errors, see the logs above"; exit 1; fi
python gen_assets.py
echo "done: rebuild the plugin to embed the new artwork"
