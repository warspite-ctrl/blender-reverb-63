# Blender Reverb 63 - artwork pipeline
# Copyright (C) 2026 Vintage63 and contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# Mock-up of the amp scene: cabinet render + knob filmstrip frames at the exported positions.
# python compose_cabinet.py <render_dir> <cab.png> <knobs.png> <out.png>
import json, os, sys
from PIL import Image
import layout as L

d, cab, strip, out = sys.argv[1:5]
S = L.SCALE
bg = Image.open(os.path.join(d, cab)).convert("RGBA")
st = Image.open(os.path.join(d, strip)).convert("RGBA")
lay = json.load(open(os.path.join(d, "cabinet_layout.json")))
fw = L.KNOB_CANVAS * S
for i, (name, (x, y)) in enumerate(lay["knobs"].items()):
    f = [30, 22, 40][i]
    row, col = divmod(f, L.KNOB_GRID)
    fr = st.crop((col * fw, row * fw, (col + 1) * fw, (row + 1) * fw))
    bg.alpha_composite(fr, (int(x * S - fw / 2), int(y * S - fw / 2)))
bg.save(os.path.join(d, out))
