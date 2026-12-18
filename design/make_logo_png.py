# Blender Reverb 63 - artwork pipeline
# Copyright (C) 2026 Vintage63 and contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# Rasterises the script logo lines with FreeType (non-zero fill, so overlapping letters never leave holes).
# Blender's curve fill is even-odd and left dark specks where script letters overlap.
# python make_logo_png.py -> render_logo/logo_<n>.png + logo.json (ppi, baseline origin)
import json, os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "render_logo")
os.makedirs(OUT, exist_ok=True)
PPI = 640
LINES = {"logo1": ("Blender", 0.70, 0.010), "logo2": ("Reverb 63", 0.70, 0.010)}
font_path = os.path.join(HERE, "fonts", "Yellowtail-Regular.ttf")
meta = {"ppi": PPI}
for key, (body, size_in, grow_in) in LINES.items():
    f = ImageFont.truetype(font_path, int(round(size_in * PPI)))
    sw = max(1, int(round(grow_in * PPI)))
    l, t, r, b = f.getbbox(body, anchor="ls", stroke_width=sw)
    pad = 8
    w, h = r - l + 2 * pad, b - t + 2 * pad
    ox, oy = pad - l, pad - t          # pixel of the baseline start
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).text((ox, oy), body, font=f, fill=255, anchor="ls", stroke_width=sw, stroke_fill=255)
    rgba = Image.new("RGBA", (w, h), (255, 255, 255, 0))
    rgba.putalpha(im)
    rgba.save(os.path.join(OUT, key + ".png"))
    meta[key] = {"w": w, "h": h, "ox": ox, "oy": oy}
json.dump(meta, open(os.path.join(OUT, "logo.json"), "w"), indent=1)
print("logo ok", meta)
