# Blender Reverb 63 - artwork pipeline
# Copyright (C) 2026 Vintage63 and contributors
# SPDX-License-Identifier: GPL-3.0-or-later

# Single source of truth for the GUI geometry.
#  - The amp ("cabinet") is a tilted 3D scene modelled in inches in make_cabinet_blender.py; its
#    screen positions (knobs, switch, jewel) are exported by that script to render/cabinet_layout.json.
#  - Everything below the amp (studio bar, drawer, spring tank) is a flat top-down render in logical
#    pixels (origin top-left of the window), made by make_gui_blender.py.
# gen_assets.py turns both into src/UiLayout.hpp.

W = 880
CAB_H = 300            # height of the amp scene
H_COMPACT = 396
H_EXPANDED = 700
SCALE = 2              # renders are made at 2x for HiDPI

# --- amp scene (inches) ---------------------------------------------------------------------------
PX_PER_IN = 45.36      # logical px per inch -> 880 px = 19.4 in
CAM_TILT_DEG = 46.0    # 0 = straight down
CAB = dict(w=18.5, d=6.8, h=10.0, edge_r=0.42)
PANEL_IN = dict(x0=-7.7, x1=7.7, y0=0.85, y1=3.35, depth=0.32)
KNOB_IN = dict(r=0.40, h=0.40, y=2.16, num_r=0.90)
SWEEP_START_DEG = -150.0   # "1": clockwise from 12 o'clock
SWEEP_DEG = 300.0
IN_X = dict(switch=-7.1, fuse=-6.3, jewel=-5.45, logo=-4.85,
            DWELL=-0.45, INPUT=1.2, MIXER=2.8, TONE=5.05, OUTPUT=6.6)
KNOB_FRAMES = 64
KNOB_GRID = 8
KNOB_CANVAS = 80       # logical px per filmstrip frame

# --- studio bar (px) ----------------------------------------------------------------------------
BAR = (0, CAB_H, W, H_COMPACT - CAB_H)
PRESET_PREV = (18, 312, 26, 26)
PRESET_DROP = (46, 312, 230, 26)
PRESET_NEXT = (278, 312, 26, 26)
HELP_BTN = (852, 5, 24, 24)   # "?" on the dark background, top right beside the cabinet
PRESET_WELL = (14, 308, 440, 34)
PRESET_SAVE = (312, 312, 66, 26)
PRESET_RESET = (382, 312, 68, 26)
THEME_BROWN = (580, 312, 86, 26)
THEME_BLONDE = (668, 312, 86, 26)
DRAWER_TOGGLE = (756, 312, 106, 26)
RIGHT_WELL = (576, 308, 290, 34)

IO_KNOB_R = 16
IN_KNOB = dict(cx=40, cy=370)
OUT_KNOB = dict(cx=840, cy=370)
IN_LABEL_X = 64
OUT_LABEL_X = 816
IO_LABEL_Y = (362, 380)
IN_METER = (150, 360, 200, 20)
OUT_METER = (530, 360, 200, 20)
CUTOFF = (386, 354, 112, 32)

# --- drawer (expanded, px) ------------------------------------------------------------------------
DY = 78  # shift against the old layout
DRAWER = (20, 328 + DY, 840, 182)
MOD_KNOB_R = 21
MOD_KNOBS = [  # name, cx, cy
    ("DECAY", 78, 378 + DY),
    ("TENSION", 158, 378 + DY),
    ("DRIP", 238, 378 + DY),
    ("SPREAD", 674, 378 + DY),
    ("BLOOM", 788, 378 + DY),
]
TANK_LABEL_Y = 352 + DY
TANK_BTNS = [(302 + i * 70, 366 + DY, 66, 26) for i in range(4)]
# second row: three groups centred under the knobs / TANK LENGTH / SPREAD + BLOOM
TUBE_LABEL = (158, 448 + DY)
TUBE_BTNS = [(88, 460 + DY, 68, 26), (160, 460 + DY, 68, 26)]
VOICE_LABEL = (440, 448 + DY)
VOICE_BTNS = [(338, 460 + DY, 66, 26), (407, 460 + DY, 66, 26), (476, 460 + DY, 66, 26)]
KICK_BTN = (671, 456 + DY, 120, 32)
DIVIDER_Y = 424 + DY

TANK = (20, 522 + DY, 840, 90)
SPRING_Y = (548 + DY, 578 + DY)
SPRING_X = (88, 792)

# flat sprites (studio and drawer knobs)
FLAT_KNOB_R = 29


def knob_angle_deg(frac):
    """flat (top-down) knobs: screen angle, y down, clockwise from +x"""
    return 135.0 + 270.0 * frac
