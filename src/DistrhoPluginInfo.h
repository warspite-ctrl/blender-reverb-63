// Blender Reverb 63 - tube spring reverb plugin
// Copyright (C) 2026 Vintage63 and contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

#define DISTRHO_PLUGIN_BRAND   "Vintage63"
#define DISTRHO_PLUGIN_NAME    "Blender Reverb 63"
#define DISTRHO_PLUGIN_URI     "https://vintage63.audio/plugins/6g15-reverb"
#define DISTRHO_PLUGIN_CLAP_ID "audio.vintage63.6g15reverb"

#define DISTRHO_PLUGIN_BRAND_ID  Vt63
#define DISTRHO_PLUGIN_UNIQUE_ID F615

#define DISTRHO_PLUGIN_HAS_UI          1
#define DISTRHO_PLUGIN_IS_RT_SAFE      1
#define DISTRHO_PLUGIN_NUM_INPUTS      2
#define DISTRHO_PLUGIN_NUM_OUTPUTS     2
#define DISTRHO_PLUGIN_WANT_PROGRAMS   1
#define DISTRHO_PLUGIN_WANT_STATE      1
#define DISTRHO_PLUGIN_WANT_FULL_STATE 0

#define DISTRHO_UI_DEFAULT_WIDTH       880
#define DISTRHO_UI_DEFAULT_HEIGHT      396
#define DISTRHO_UI_EXPANDED_HEIGHT     700
#define DISTRHO_UI_FILE_BROWSER        0
#define DISTRHO_UI_USER_RESIZABLE      1
#define DISTRHO_UI_USE_NANOVG          1

#define DISTRHO_PLUGIN_VST3_CATEGORIES "Fx|Reverb"

// longest reverb tail reported to the host (see cmake/PatchDpfTail.cmake); the engine tops out at 9.5 s RT60
#define V63_TAIL_SECONDS 10

#define V63_VERSION_STRING "1.1.0" // keep in step with getVersion() and CMakeLists.txt

enum Parameters {
    // Core 6G15 & Studio I/O
    kParamInputGain = 0,
    kParamDwell,
    kParamMixer,
    kParamTone,
    kParamOutputGain,
    kParamPower,
    kParamCutOff,

    // Collapsible Mod / Tank Controls
    kParamDecay,
    kParamTension,
    kParamTankLength,
    kParamSpread,
    kParamBloom,
    kParamDrip,
    kParamTubeType,
    kParamVoicing,
    kParamKick,

    // UI Preference
    kParamTheme,

    // Output Parameters (Meters & Spring Physics Animation)
    kParamMeterInL,
    kParamMeterInR,
    kParamMeterOutL,
    kParamMeterOutR,
    kParamSpringEnergy,

    kParamCount
};

enum TankLengthType {
    kTank6G15 = 0,
    kTankShort,
    kTankLong,
    kTankTubby,
    kTankCount
};

enum TubeDriverType {
    kTube6K6 = 0,
    kTube6V6,
    kTubeCount
};

enum VoicingType {
    kVoicingThin = 0,
    kVoicingStock,
    kVoicingFat,
    kVoicingCount
};

enum UIThemeType {
    kThemeBlonde = 0,
    kThemeBrown,
    kThemeCount
};

#endif // DISTRHO_PLUGIN_INFO_H_INCLUDED
