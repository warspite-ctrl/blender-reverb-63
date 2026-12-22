// Blender Reverb 63 - tube spring reverb plugin
// Copyright (C) 2026 Vintage63 and contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#ifndef V63_PRESETS_HPP_INCLUDED
#define V63_PRESETS_HPP_INCLUDED

#include "DistrhoPluginInfo.h"

#include <cstdint>

namespace f6g15 {

struct Preset {
    const char* name;
    float inputGainDb;
    float dwell;
    float mixer;
    float tone;
    float outputGainDb;
    float decay;
    float tension;
    int tankLength;
    float spread;
    float bloom;
    float drip;
    int tubeType;
    int voicing;
};

static constexpr Preset kFactoryPresets[] = {
    // Name,                     In,  Dwell, Mix,  Tone, Out,  Dec,  Tens, Tank,       Sprd, Blm,  Drip, Tube,     Voice
    { "Stock '63 6G15",          0.0f, 5.5f, 4.5f, 6.0f, 0.0f, 5.5f, 5.0f, kTank6G15,  0.0f, 1.5f, 6.0f, kTube6K6, kVoicingStock },
    { "Miserlou '63 Drip",       0.0f, 5.6f, 3.0f, 7.0f, 0.0f, 3.0f, 5.4f, kTank6G15,  2.5f, 1.0f, 6.5f, kTube6K6, kVoicingStock },
    { "King of the Surf",        0.0f, 5.4f, 3.2f, 6.8f, 0.0f, 3.0f, 5.2f, kTank6G15,  4.0f, 1.0f, 6.0f, kTube6K6, kVoicingStock },
    { "Studio Stereo Spring",    0.0f, 4.8f, 3.8f, 5.5f, 0.0f, 5.2f, 5.0f, kTank6G15,  7.5f, 3.2f, 4.5f, kTube6V6, kVoicingStock },
    { "6V6 Vintage Cream",       0.5f, 6.2f, 4.8f, 4.6f, 0.0f, 6.0f, 4.4f, kTank6G15,  4.5f, 3.5f, 5.2f, kTube6V6, kVoicingFat   },
    { "Spaghetti Western",       0.0f, 5.8f, 4.0f, 3.8f, 0.0f, 6.6f, 3.8f, kTankLong,  5.0f, 4.0f, 6.0f, kTube6V6, kVoicingFat   },
    { "Tight Combo Slap",        0.0f, 4.5f, 3.6f, 6.8f, 0.0f, 3.4f, 6.6f, kTankShort, 2.0f, 0.8f, 5.5f, kTube6K6, kVoicingThin  },
    { "Kingston Dub Tank",       0.0f, 6.8f, 5.2f, 4.2f, -2.5f, 7.4f, 3.2f, kTankTubby, 6.5f, 2.5f, 7.0f, kTube6V6, kVoicingFat   },
    { "Wide Ambient Bloom",      0.0f, 5.4f, 4.6f, 5.8f, -1.0f, 8.0f, 4.6f, kTankLong,  9.5f, 8.2f, 4.0f, kTube6V6, kVoicingStock },
    { "Garage Trash Splash",     0.5f, 8.2f, 4.2f, 8.0f, -2.0f, 5.0f, 6.2f, kTankShort, 1.5f, 0.5f, 9.0f, kTube6K6, kVoicingThin  },
    { "Dark Noir Shadow",        0.0f, 5.8f, 5.2f, 2.6f, 0.0f, 7.2f, 3.5f, kTankTubby, 5.5f, 4.8f, 4.2f, kTube6V6, kVoicingFat   },
    { "Subtle Vocal Sheen",      0.0f, 3.6f, 2.8f, 6.2f, 0.0f, 4.6f, 5.6f, kTank6G15,  7.0f, 4.5f, 2.5f, kTube6V6, kVoicingThin  },
};

static constexpr uint32_t kNumFactoryPresets = static_cast<uint32_t>(sizeof(kFactoryPresets) / sizeof(kFactoryPresets[0]));

} // namespace f6g15

#endif // V63_PRESETS_HPP_INCLUDED
