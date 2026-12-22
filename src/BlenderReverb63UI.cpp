// Blender Reverb 63 - tube spring reverb plugin
// Copyright (C) 2026 Vintage63 and contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

// "Blender Reverb 63" GUI.
// The cabinet, control panel, handle, knobs, jewel lamp and switch are Blender renders
// (design/make_gui_blender.py), packed into UiAssets.hpp by design/gen_assets.py. Geometry comes from
// design/layout.py via UiLayout.hpp. Everything that moves or changes (pointers, meters, buttons,
// springs, readouts) is drawn here with NanoVG on top of the artwork.
#include "DistrhoUI.hpp"
#include "NanoVG.hpp"
#include "Presets.hpp"
#include "HelpTexts.hpp"
#include "SystemLanguage.hpp"
#include "UserPresets.hpp"
#include "UiAssets.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <cstdlib>
#include <vector>

START_NAMESPACE_DISTRHO

using DGL_NAMESPACE::Color;
using DGL_NAMESPACE::NanoImage;

namespace {

static constexpr float kBaseW = static_cast<float>(DISTRHO_UI_DEFAULT_WIDTH);
static constexpr float kCompactH = static_cast<float>(DISTRHO_UI_DEFAULT_HEIGHT);
static constexpr float kExpandedH = static_cast<float>(DISTRHO_UI_EXPANDED_HEIGHT);
static constexpr float kPi = 3.14159265358979323846f;
static constexpr float kTwoPi = 6.28318530717958647692f;
static constexpr float kMenuItemH = 20.0f;

inline float clampf(float x, float lo, float hi) noexcept {
    return x < lo ? lo : (x > hi ? hi : x);
}

struct Rect {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
    bool contains(float px, float py) const noexcept {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }
};

} // namespace

#include "UiLayout.hpp"

namespace {

using namespace v63layout;

enum KnobKind { kKnobHero, kKnobGain, kKnobMod };

struct KnobDef {
    uint32_t paramId;
    const char* label;
    float cx, cy, radius;
    float minVal, maxVal, defVal;
    KnobKind kind;
    bool inDrawer;
};

// Colours for everything NanoVG draws on top of the renders.
struct ThemePalette {
    Color pointer;        // painted line on the knob top
    Color silk;           // white silkscreen on black
    Color silkDim;
    Color btnTop, btnBottom, btnBorder, btnText;
    Color btnActiveTop, btnActiveBottom, btnActiveText;
    Color accent;         // warm amber (selection, readouts)
};

ThemePalette getThemePalette(int themeId) noexcept {
    ThemePalette p {
        Color(238, 232, 216),
        Color(214, 210, 198),
        Color(150, 146, 138),
        Color(44, 40, 37), Color(22, 20, 19), Color(0, 0, 0, 0.784f), Color(214, 208, 194),
        Color(232, 222, 198), Color(196, 184, 158), Color(30, 22, 16),
        Color(236, 170, 72),
    };
    if (themeId != kThemeBrown) {
        // cream knobs on blonde: dark pointer like the black line on ivory skirt knobs
        p.pointer = Color(36, 26, 20);
    }
    return p;
}

} // namespace

// =============================================================================
// BlenderReverb63UI
// =============================================================================
class BlenderReverb63UI : public UI {
public:
    BlenderReverb63UI()
        : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT),
          fUiScale(static_cast<float>(getScaleFactor()))
    {
        if (fUiScale < 0.75f || fUiScale > 3.0f)
            fUiScale = 1.0f;

        loadSharedResources();
        fFontFallback = findFont(NANOVG_DEJAVU_SANS_TTF);
        fFont = createFontFromMemory("oswald", v63assets::font_oswald,
                                     sizeof(v63assets::font_oswald), false);
        if (fFont < 0)
            fFont = fFontFallback;

        auto load = [this](NanoImage& img, const unsigned char* data, size_t size, int flags) {
            img = createImageFromMemory(data, static_cast<uint>(size), flags);
        };
        load(fImgCab[kThemeBrown][1], v63assets::cab_brown_on, sizeof(v63assets::cab_brown_on), 0);
        load(fImgCab[kThemeBrown][0], v63assets::cab_brown_off, sizeof(v63assets::cab_brown_off), 0);
        load(fImgCab[kThemeBlonde][1], v63assets::cab_blonde_on, sizeof(v63assets::cab_blonde_on), 0);
        load(fImgCab[kThemeBlonde][0], v63assets::cab_blonde_off, sizeof(v63assets::cab_blonde_off), 0);
        load(fImgStrip[kThemeBrown], v63assets::knobs_brown, sizeof(v63assets::knobs_brown), 0);
        load(fImgStrip[kThemeBlonde], v63assets::knobs_blonde, sizeof(v63assets::knobs_blonde), 0);
        load(fImgStudio, v63assets::studio, sizeof(v63assets::studio), 0);
        load(fImgKnob[kThemeBlonde], v63assets::knob_cream, sizeof(v63assets::knob_cream), IMAGE_GENERATE_MIPMAPS);
        load(fImgKnob[kThemeBrown], v63assets::knob_brown, sizeof(v63assets::knob_brown), IMAGE_GENERATE_MIPMAPS);

        initDefaultParams();
        fUser = v63presets::loadAll();
        fSettings = v63presets::loadSettings();
        fGerman = fSettings.language.empty() ? v63SystemIsGerman() : fSettings.language == "de";
        if (const char* op = std::getenv("V63_UI_OPEN")) { // development aid for screenshots
            if (std::strcmp(op, "menu") == 0) fPresetMenuOpen = true;
            if (std::strcmp(op, "save") == 0) { fSaveName = "My Preset 1"; fSaveFresh = true; fSaveOpen = true; }
            if (std::strncmp(op, "help", 4) == 0) { fHelpOpen = true; fHelpTab = std::clamp(std::atoi(op + 4), 0, v63help::kTabCount - 1); }
            if (std::strncmp(op, "tip", 3) == 0) { fTipId = std::clamp(std::atoi(op + 3), 0, v63help::kTipCount - 1); fTipVisible = true; }
        }
        if (const char* lg = std::getenv("V63_UI_LANG"))
            fGerman = (std::strcmp(lg, "de") == 0);
        initLayoutDefs();
        if (const char* ex = std::getenv("V63_UI_EXPANDED"))
            fExpanded = (*ex == '1');
        if (const char* th = std::getenv("V63_UI_THEME"))
            fThemeOverride = std::atoi(th);

        const uint w = static_cast<uint>(std::round(kBaseW * fUiScale));
        const uint h = static_cast<uint>(std::round((fExpanded ? kExpandedH : kCompactH) * fUiScale));
        applyConstraints();
        setSize(w, h);
    }

protected:
    // -------------------------------------------------------------------------
    // DSP Callbacks
    // -------------------------------------------------------------------------
    void parameterChanged(uint32_t index, float value) override {
        if (index >= kParamCount)
            return;

        switch (index) {
        case kParamMeterInL:     fTargetInL = value; return;
        case kParamMeterInR:     fTargetInR = value; return;
        case kParamMeterOutL:    fTargetOutL = value; return;
        case kParamMeterOutR:    fTargetOutR = value; return;
        case kParamSpringEnergy: fSpringEnergy = value; return;
        default: break;
        }

        if (d_isNotEqual(fParams[index], value)) {
            fParams[index] = value;
            repaint();
        }
    }

    void programLoaded(uint32_t index) override {
        if (index < f6g15::kNumFactoryPresets) {
            // Also called whenever the window opens, before the stored name and values arrive. So the name
            // must not be written back here: that would replace the one saved with the project.
            fCurrentPreset = static_cast<int>(index);
            applyPresetValuesLocal(fCurrentPreset);
            fResolvePreset = true;
            repaint();
        }
    }

    // The project remembers the name of the selected preset; the values themselves come back as parameters.
    void stateChanged(const char* key, const char* value) override {
        if (std::strcmp(key, "preset") != 0 || value == nullptr)
            return;
        fStoredName = value;
        fCurrentPreset = findPreset(value);
        fResolvePreset = true;
        repaint();
    }

    void uiIdle() override {
        if (fResolvePreset) {
            fResolvePreset = false;
            resolvePreset();
        }

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - fLastIdleTime).count();
        fLastIdleTime = now;
        const float step = clampf(dt, 0.004f, 0.05f);

        bool needRepaint = false;

        // Smooth meter ballistics
        auto updateMeter = [&](float target, float& cur, float& peak, float& holdTimer) {
            const float prev = cur;
            if (target > cur) {
                cur += (target - cur) * clampf(step * 28.0f, 0.0f, 1.0f);
            } else {
                cur *= std::exp(-step * 7.5f);
                if (cur < 0.001f) cur = 0.0f;
            }
            if (cur >= peak) {
                peak = cur;
                holdTimer = 0.9f;
            } else {
                holdTimer -= step;
                if (holdTimer <= 0.0f) {
                    peak *= std::exp(-step * 3.5f);
                    if (peak < 0.001f) peak = 0.0f;
                }
            }
            if (std::fabs(cur - prev) > 0.002f || peak > 0.002f)
                needRepaint = true;
        };

        updateMeter(fTargetInL,  fMeterInL,  fPeakInL,  fHoldInL);
        updateMeter(fTargetInR,  fMeterInR,  fPeakInR,  fHoldInR);
        updateMeter(fTargetOutL, fMeterOutL, fPeakOutL, fHoldOutL);
        updateMeter(fTargetOutR, fMeterOutR, fPeakOutR, fHoldOutR);

        // Ask DSP to reset peak accumulators for the next visual frame
        setState("reset_meters", "");

        // Spring vibration animation
        if (fKickAnim > 0.002f) {
            fKickAnim *= std::exp(-step * 2.4f);
            if (fKickAnim < 0.002f) fKickAnim = 0.0f;
            needRepaint = true;
        }
        const float activeEnergy = std::max(fSpringEnergy, fKickAnim);
        if (fExpanded && activeEnergy > 0.004f) {
            fAnimPhase += step * (22.0f + 26.0f * activeEnergy);
            if (fAnimPhase > kTwoPi * 100.0f) fAnimPhase -= kTwoPi * 100.0f;
            needRepaint = true;
        }

        // Mouse-over hint: appears after a short rest, disappears on its own in case the mouse left the window
        if (fTipId >= 0 && !fTipDone && !fSnapshotMode) {
            const float rest = std::chrono::duration<float>(now - fTipSince).count();
            if (!fTipVisible && rest > 0.55f) {
                fTipVisible = true;
                needRepaint = true;
            } else if (fTipVisible && rest > 12.0f) {
                hideTip();
            }
        }

        if (needRepaint || !fSnapshotDone)
            repaint();
    }

    // -------------------------------------------------------------------------
    // Drawing (NanoVG)
    // -------------------------------------------------------------------------
    void onNanoDisplay() override {
        maybeWriteSnapshot(); // reads the previous, finished frame from the front buffer

        const float logicalH = fExpanded ? kExpandedH : kCompactH;
        // uniform scale, centred: the artwork is never stretched, even if the host picks an odd size
        const float winW = static_cast<float>(getWidth());
        const float winH = static_cast<float>(getHeight());
        const float sc = std::min(winW / kBaseW, winH / logicalH);
        fDrawScale = sc;
        fDrawOffX = std::round((winW - kBaseW * sc) * 0.5f);
        fDrawOffY = std::round((winH - logicalH * sc) * 0.5f);
        if (fDrawOffX > 0.0f || fDrawOffY > 0.0f) {
            beginPath();
            rect(0.0f, 0.0f, winW, winH);
            fillColor(Color(18, 17, 16));
            fill();
        }

        const int themeId = currentTheme();
        const ThemePalette pal = getThemePalette(themeId);
        const bool powered = (fParams[kParamPower] >= 0.5f);

        save();
        translate(fDrawOffX, fDrawOffY);
        scale(sc, sc);

        // 1. The amp: rendered cabinet (switch and jewel lamp are part of the on/off renders)
        beginPath();
        rect(0.0f, 0.0f, kBaseW, kCabH);
        fillPaint(imagePattern(0.0f, 0.0f, kBaseW, kCabH, 0.0f, fImgCab[themeId][powered ? 1 : 0], 1.0f));
        fill();
        drawJewelGlow(powered);
        for (int i = 0; i < 3; ++i)
            drawHeroKnob(pal, kIdxDwell + i, themeId);

        // studio plate under the amp: bar, drawer, spring pan
        beginPath();
        rect(0.0f, kCabH, kBaseW, logicalH - kCabH);
        fillPaint(imagePattern(0.0f, kCabH, kBaseW, kExpandedH - kCabH, 0.0f, fImgStudio, 1.0f));
        fill();
        // the amp casts a soft shadow onto the top of the plate
        beginPath();
        rect(0.0f, kCabH, kBaseW, 10.0f);
        fillPaint(linearGradient(0.0f, kCabH, 0.0f, kCabH + 10.0f, Color(0, 0, 0, 0.588f), Color(0, 0, 0, 0.000f)));
        fill();
        if (!fExpanded) {
            beginPath();
            rect(0.0f, logicalH - 5.0f, kBaseW, 5.0f);
            fillPaint(linearGradient(0.0f, logicalH - 5.0f, 0.0f, logicalH, Color(0, 0, 0, 0.000f), Color(0, 0, 0, 0.471f)));
            fill();
        }

        // 3. Studio rail: input / output gain with meters, cut-off footswitch
        drawRail(pal, themeId, powered);

        // 4. Top strips: presets, theme, drawer toggle
        drawTopStrips(pal, themeId);

        // 5. Drawer with mod controls and the live spring tank
        if (fExpanded) {
            drawModDrawer(pal, themeId);
            drawSpringTank(pal, powered);
        }

        drawHelpButton(pal);

        // 6. Floating value readout for the knob under the mouse, and the mouse-over hint
        if (fDraggingKnob >= 0 || fHoveredKnob >= 0)
            drawValueReadout(pal, fDraggingKnob >= 0 ? fDraggingKnob : fHoveredKnob);
        if (fTipVisible && fTipId >= 0 && !fPresetMenuOpen && !fSaveOpen && !fHelpOpen)
            drawTip(pal, logicalH);

        // 7. Preset menu and save dialog on top of everything
        if (fPresetMenuOpen)
            drawPresetMenu(pal);
        if (fSaveOpen)
            drawSaveDialog(pal);
        if (fHelpOpen)
            drawHelpPage(pal, logicalH);

        restore();
    }

    // Development aid: V63_UI_SNAPSHOT=<file.ppm> writes the first frames as PPM and quits.
    void maybeWriteSnapshot() {
        if (fSnapshotDone) return;
        const char* path = std::getenv("V63_UI_SNAPSHOT");
        if (path == nullptr || *path == '\0') { fSnapshotDone = true; return; }
        if (++fSnapshotFrames < 3) return;
        fSnapshotDone = true;
        const int w = static_cast<int>(getWidth()), h = static_cast<int>(getHeight());
        std::vector<unsigned char> px(static_cast<size_t>(w) * h * 4);
        glReadBuffer(GL_FRONT);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        if (FILE* f = std::fopen(path, "wb")) {
            std::fprintf(f, "P6\n%d %d\n255\n", w, h);
            for (int y = h - 1; y >= 0; --y)
                for (int x = 0; x < w; ++x)
                    std::fwrite(&px[(static_cast<size_t>(y) * w + x) * 4], 1, 3, f);
            std::fclose(f);
        }
        std::exit(0);
    }

    // -------------------------------------------------------------------------
    // Mouse & Scroll Interaction
    // -------------------------------------------------------------------------
    bool onMouse(const MouseEvent& ev) override {
        const float lx = (static_cast<float>(ev.pos.getX()) - fDrawOffX) / fDrawScale;
        const float ly = (static_cast<float>(ev.pos.getY()) - fDrawOffY) / fDrawScale;

        if (!ev.press) {
            if (fDraggingKnob >= 0) {
                editParameter(fKnobs[fDraggingKnob].paramId, false);
                fDraggingKnob = -1;
                repaint();
                return true;
            }
            return false;
        }

        hideTip();

        if (ev.button != 1)
            return false;

        // Help page is modal
        if (fHelpOpen) {
            clickHelpPage(lx, ly);
            repaint();
            return true;
        }

        // Save dialog is modal
        if (fSaveOpen) {
            const Rect d = saveDialogRect();
            if (saveDialogButton(d, true).contains(lx, ly))
                commitSave();
            else if (saveDialogButton(d, false).contains(lx, ly) || !d.contains(lx, ly))
                fSaveOpen = false;
            else
                getWindow().focus();
            repaint();
            return true;
        }

        // Preset menu first when open
        if (fPresetMenuOpen) {
            int col = -1, row = -1;
            bool onDelete = false;
            if (menuHit(lx, ly, col, row, onDelete)) {
                if (col == 0) {
                    selectPreset(row);
                } else {
                    const int j = row + fUserScroll;
                    if (onDelete) {
                        if (fDeleteArmed == j) {
                            deleteUserPreset(j);
                        } else {
                            fDeleteArmed = j; // first click arms, second click deletes
                        }
                        repaint();
                        return true;
                    }
                    selectPreset(static_cast<int>(f6g15::kNumFactoryPresets) + j);
                }
            } else if (getPresetMenuRect().contains(lx, ly)) {
                return true; // header or padding: keep the menu open
            }
            fPresetMenuOpen = false;
            fDeleteArmed = -1;
            repaint();
            return true;
        }

        if (fRectHelp.contains(lx, ly)) {
            fHelpOpen = true;
            fHoveredKnob = -1;
            repaint();
            return true;
        }

        // 1. Knobs
        for (int i = 0; i < static_cast<int>(fKnobs.size()); ++i) {
            const auto& k = fKnobs[i];
            if (k.inDrawer && !fExpanded)
                continue;
            const float dx = lx - k.cx;
            const float dy = ly - k.cy;
            const float hitR = k.radius + 8.0f;
            if (dx * dx + dy * dy <= hitR * hitR) {
                const auto now = std::chrono::steady_clock::now();
                const float sinceLast = std::chrono::duration<float>(now - fLastClickTime).count();
                if (fLastClickedKnob == i && sinceLast < 0.32f) {
                    // Double-click -> reset to default
                    editParameter(k.paramId, true);
                    setParamAndNotify(k.paramId, k.defVal);
                    editParameter(k.paramId, false);
                    fLastClickedKnob = -1;
                    fDraggingKnob = -1;
                    repaint();
                    return true;
                }
                fLastClickTime = now;
                fLastClickedKnob = i;
                fDraggingKnob = i;
                fDragStartY = ly;
                fDragStartVal = fParams[k.paramId];
                editParameter(k.paramId, true);
                repaint();
                return true;
            }
        }

        // 2. Power switch & jewel lamp
        if (fRectPower.contains(lx, ly) || fRectJewel.contains(lx, ly)) {
            const float nv = (fParams[kParamPower] >= 0.5f) ? 0.0f : 1.0f;
            editParameter(kParamPower, true);
            setParamAndNotify(kParamPower, nv);
            editParameter(kParamPower, false);
            repaint();
            return true;
        }

        // 3. Cut-off footswitch
        if (fRectCutOff.contains(lx, ly)) {
            const float nv = (fParams[kParamCutOff] >= 0.5f) ? 0.0f : 1.0f;
            editParameter(kParamCutOff, true);
            setParamAndNotify(kParamCutOff, nv);
            editParameter(kParamCutOff, false);
            repaint();
            return true;
        }

        // 4. Top strips
        if (fRectPresetPrev.contains(lx, ly)) {
            const int n = numPresets();
            selectPreset(fCurrentPreset < 0 ? n - 1 : (fCurrentPreset + n - 1) % n);
            return true;
        }
        if (fRectPresetNext.contains(lx, ly)) {
            const int n = numPresets();
            selectPreset(fCurrentPreset < 0 ? 0 : (fCurrentPreset + 1) % n);
            return true;
        }
        if (fRectPresetSave.contains(lx, ly)) {
            openSaveDialog();
            return true;
        }
        if (fRectPresetReset.contains(lx, ly)) {
            // back to the stored values of the selected preset (factory or your own)
            if (fCurrentPreset >= 0)
                selectPreset(fCurrentPreset);
            return true;
        }
        if (fRectPresetDrop.contains(lx, ly)) {
            fPresetMenuOpen = !fPresetMenuOpen;
            repaint();
            return true;
        }
        if (fRectThemeBlonde.contains(lx, ly)) {
            fThemeOverride = -1;
            setParamAndNotify(kParamTheme, static_cast<float>(kThemeBlonde));
            repaint();
            return true;
        }
        if (fRectThemeBrown.contains(lx, ly)) {
            fThemeOverride = -1;
            setParamAndNotify(kParamTheme, static_cast<float>(kThemeBrown));
            repaint();
            return true;
        }
        if (fRectDrawerToggle.contains(lx, ly)) {
            toggleDrawer();
            return true;
        }

        // 5. Drawer controls & spring tank
        if (fExpanded) {
            for (int i = 0; i < 4; ++i) {
                if (fRectTankBtns[i].contains(lx, ly)) {
                    editParameter(kParamTankLength, true);
                    setParamAndNotify(kParamTankLength, static_cast<float>(i));
                    editParameter(kParamTankLength, false);
                    repaint();
                    return true;
                }
            }
            for (int i = 0; i < 2; ++i) {
                if (fRectTubeBtns[i].contains(lx, ly)) {
                    editParameter(kParamTubeType, true);
                    setParamAndNotify(kParamTubeType, static_cast<float>(i));
                    editParameter(kParamTubeType, false);
                    repaint();
                    return true;
                }
            }
            for (int i = 0; i < 3; ++i) {
                if (fRectVoiceBtns[i].contains(lx, ly)) {
                    editParameter(kParamVoicing, true);
                    setParamAndNotify(kParamVoicing, static_cast<float>(i));
                    editParameter(kParamVoicing, false);
                    repaint();
                    return true;
                }
            }
            if (fRectKickBtn.contains(lx, ly) || fRectSpringWindow.contains(lx, ly)) {
                triggerTankKick();
                return true;
            }
        }

        return false;
    }

    bool onMotion(const MotionEvent& ev) override {
        const float lx = (static_cast<float>(ev.pos.getX()) - fDrawOffX) / fDrawScale;
        const float ly = (static_cast<float>(ev.pos.getY()) - fDrawOffY) / fDrawScale;
        fMouseX = lx;
        fMouseY = ly;

        if (fDraggingKnob >= 0) {
            const auto& k = fKnobs[fDraggingKnob];
            const bool fine = (ev.mod & DGL_NAMESPACE::kModifierShift) != 0;
            const float sensitivity = fine ? 520.0f : 155.0f;
            const float deltaNorm = (fDragStartY - ly) / sensitivity;
            const float newVal = clampf(fDragStartVal + deltaNorm * (k.maxVal - k.minVal), k.minVal, k.maxVal);
            if (d_isNotEqual(fParams[k.paramId], newVal)) {
                setParamAndNotify(k.paramId, newVal);
                repaint();
            }
            return true;
        }

        if (fHelpOpen) {
            repaint(); // hover effects of the buttons on the page
            return true;
        }
        updateTip(lx, ly);

        int hovered = -1;
        for (int i = 0; i < static_cast<int>(fKnobs.size()); ++i) {
            const auto& k = fKnobs[i];
            if (k.inDrawer && !fExpanded)
                continue;
            const float dx = lx - k.cx;
            const float dy = ly - k.cy;
            if (dx * dx + dy * dy <= (k.radius + 8.0f) * (k.radius + 8.0f)) {
                hovered = i;
                break;
            }
        }

        const bool springHover = fExpanded && fRectSpringWindow.contains(lx, ly);
        if (hovered != fHoveredKnob || springHover != fHoveringSprings || fPresetMenuOpen) {
            fHoveredKnob = hovered;
            fHoveringSprings = springHover;
            repaint();
        }
        return false;
    }

    bool onScroll(const ScrollEvent& ev) override {
        const float lx = (static_cast<float>(ev.pos.getX()) - fDrawOffX) / fDrawScale;
        const float ly = (static_cast<float>(ev.pos.getY()) - fDrawOffY) / fDrawScale;

        hideTip();
        if (fSaveOpen || fHelpOpen)
            return true;
        if (fPresetMenuOpen) {
            const int maxScroll = std::max(0, static_cast<int>(fUser.size()) - kMenuRows);
            fUserScroll = std::clamp(fUserScroll + (ev.delta.getY() > 0.0 ? -1 : 1), 0, maxScroll);
            repaint();
            return true;
        }

        for (int i = 0; i < static_cast<int>(fKnobs.size()); ++i) {
            const auto& k = fKnobs[i];
            if (k.inDrawer && !fExpanded)
                continue;
            const float dx = lx - k.cx;
            const float dy = ly - k.cy;
            if (dx * dx + dy * dy <= (k.radius + 10.0f) * (k.radius + 10.0f)) {
                const bool fine = (ev.mod & DGL_NAMESPACE::kModifierShift) != 0;
                const float step = (k.maxVal - k.minVal) * (fine ? 0.008f : 0.03f);
                const float dir = (ev.delta.getY() > 0.0) ? 1.0f : -1.0f;
                const float nv = clampf(fParams[k.paramId] + dir * step, k.minVal, k.maxVal);
                editParameter(k.paramId, true);
                setParamAndNotify(k.paramId, nv);
                editParameter(k.paramId, false);
                repaint();
                return true;
            }
        }
        return false;
    }

    // Text entry for the save dialog. In REAPER the plugin only gets the keys when the FX window has
    // keyboard focus (or "Send all keyboard input to plug-in" is on); otherwise the suggested name is used.
    bool onKeyboard(const KeyboardEvent& ev) override {
        if (fHelpOpen && ev.press && ev.key == DGL_NAMESPACE::kKeyEscape) {
            fHelpOpen = false;
            repaint();
            return true;
        }
        if (!fSaveOpen || !ev.press)
            return false;
        if (ev.key == DGL_NAMESPACE::kKeyEnter) {
            commitSave();
        } else if (ev.key == DGL_NAMESPACE::kKeyEscape) {
            fSaveOpen = false;
        } else if (ev.key == DGL_NAMESPACE::kKeyBackspace) {
            if (fSaveFresh) {
                fSaveName.clear();
                fSaveFresh = false;
            }
            while (!fSaveName.empty()) {
                const unsigned char c = static_cast<unsigned char>(fSaveName.back());
                fSaveName.pop_back();
                if ((c & 0xC0) != 0x80)
                    break; // removed a whole UTF-8 character
            }
        } else {
            return true; // swallow other keys while typing; characters arrive via onCharacterInput
        }
        repaint();
        return true;
    }

    bool onCharacterInput(const CharacterInputEvent& ev) override {
        if (!fSaveOpen)
            return false;
        if (ev.character < 32 || ev.character == 127)
            return true;
        if (fSaveFresh) {
            // typing replaces the suggested name, like a selected text field
            fSaveName.clear();
            fSaveFresh = false;
        }
        if (fSaveName.size() + std::strlen(ev.string) <= 40)
            fSaveName += ev.string;
        repaint();
        return true;
    }

private:
    enum KnobIndex { kIdxInput = 0, kIdxDwell, kIdxMixer, kIdxTone, kIdxOutput, kIdxFirstMod };

    // -------------------------------------------------------------------------
    // Helpers
    // -------------------------------------------------------------------------
    int currentTheme() const noexcept {
        const int t = fThemeOverride >= 0 ? fThemeOverride : static_cast<int>(std::round(fParams[kParamTheme]));
        return t == kThemeBrown ? kThemeBrown : kThemeBlonde;
    }

    void initDefaultParams() noexcept {
        for (uint32_t i = 0; i < kParamCount; ++i)
            fParams[i] = 0.0f;
        fParams[kParamInputGain]  = 0.0f;
        fParams[kParamDwell]      = 5.5f;
        fParams[kParamMixer]      = 4.5f;
        fParams[kParamTone]       = 6.0f;
        fParams[kParamOutputGain] = 0.0f;
        fParams[kParamPower]      = 1.0f;
        fParams[kParamCutOff]     = 0.0f;
        fParams[kParamDecay]      = 5.5f;
        fParams[kParamTension]    = 5.0f;
        fParams[kParamTankLength] = static_cast<float>(kTank6G15);
        fParams[kParamSpread]     = f6g15::kFactoryPresets[0].spread;
        fParams[kParamBloom]      = f6g15::kFactoryPresets[0].bloom;
        fParams[kParamDrip]       = 6.0f;
        fParams[kParamTubeType]   = static_cast<float>(kTube6K6);
        fParams[kParamVoicing]    = static_cast<float>(kVoicingStock);
        fParams[kParamTheme]      = static_cast<float>(kThemeBlonde);
    }

    void initLayoutDefs() noexcept {
        fKnobs = {{
            { kParamInputGain,  "INPUT",   kInX,    kInY,  kIoKnobR,  -24.0f, 24.0f, 0.0f, kKnobGain, false },
            { kParamDwell,      "DWELL",   kDwellX, kDwellY, kHeroHitR, 0.0f, 10.0f, 5.5f, kKnobHero, false },
            { kParamMixer,      "MIXER",   kMixerX, kMixerY, kHeroHitR, 0.0f, 10.0f, 4.5f, kKnobHero, false },
            { kParamTone,       "TONE",    kToneX,  kToneY,  kHeroHitR, 0.0f, 10.0f, 6.0f, kKnobHero, false },
            { kParamOutputGain, "OUTPUT",  kOutX,   kOutY, kIoKnobR,  -24.0f, 24.0f, 0.0f, kKnobGain, false },

            { kParamDecay,      "DECAY",   kDecayX,   kDecayY,   kModKnobR, 0.0f, 10.0f, 5.5f, kKnobMod, true },
            { kParamTension,    "TENSION", kTensionX, kTensionY, kModKnobR, 0.0f, 10.0f, 5.0f, kKnobMod, true },
            { kParamSpread,     "SPREAD",  kSpreadX,  kSpreadY,  kModKnobR, 0.0f, 10.0f, f6g15::kFactoryPresets[0].spread, kKnobMod, true },
            { kParamBloom,      "BLOOM",   kBloomX,   kBloomY,   kModKnobR, 0.0f, 10.0f, f6g15::kFactoryPresets[0].bloom, kKnobMod, true },
            { kParamDrip,       "DRIP",    kDripX,    kDripY,    kModKnobR, 0.0f, 10.0f, 6.0f, kKnobMod, true }
        }};

        fRectPower        = { kPowerX - 18.0f, kPowerY - 22.0f, 36.0f, 44.0f };
        fRectJewel        = { kJewelX - 22.0f, kJewelY - 20.0f, 44.0f, 40.0f };
        fRectCutOff       = V63_RECT_CUTOFF;

        fRectPresetPrev   = V63_RECT_PRESET_PREV;
        fRectPresetDrop   = V63_RECT_PRESET_DROP;
        fRectPresetNext   = V63_RECT_PRESET_NEXT;
        fRectPresetSave   = V63_RECT_PRESET_SAVE;
        fRectPresetReset  = V63_RECT_PRESET_RESET;
        fRectThemeBrown   = V63_RECT_THEME_BROWN;
        fRectThemeBlonde  = V63_RECT_THEME_BLONDE;
        fRectDrawerToggle = V63_RECT_DRAWER_TOGGLE;

        fRectInMeter      = V63_RECT_IN_METER;
        fRectOutMeter     = V63_RECT_OUT_METER;

        fRectTankBtns[0]  = V63_RECT_TANK_BTN0;
        fRectTankBtns[1]  = V63_RECT_TANK_BTN1;
        fRectTankBtns[2]  = V63_RECT_TANK_BTN2;
        fRectTankBtns[3]  = V63_RECT_TANK_BTN3;
        fRectTubeBtns[0]  = V63_RECT_TUBE_BTN0;
        fRectTubeBtns[1]  = V63_RECT_TUBE_BTN1;
        fRectVoiceBtns[0] = V63_RECT_VOICE_BTN0;
        fRectVoiceBtns[1] = V63_RECT_VOICE_BTN1;
        fRectVoiceBtns[2] = V63_RECT_VOICE_BTN2;
        fRectKickBtn      = V63_RECT_KICK;
        fRectSpringWindow = V63_RECT_TANK;
        fRectHelp         = V63_RECT_HELP;
        initTips();
    }

    // -------------------------------------------------------------------------
    // Mouse-over hints
    // -------------------------------------------------------------------------
    void initTips() noexcept {
        using namespace v63help;
        auto knob = [this](int tip, uint32_t param) {
            for (const auto& k : fKnobs)
                if (k.paramId == param) {
                    const float r = k.radius + 8.0f;
                    // the printed name under the knob stays visible
                    fTipRect[tip] = { k.cx - r, k.cy - r, 2.0f * r, 2.0f * r + (k.kind == kKnobGain ? 0.0f : 15.0f) };
                }
        };
        knob(kTipInput, kParamInputGain);
        knob(kTipOutput, kParamOutputGain);
        knob(kTipDwell, kParamDwell);
        knob(kTipMixer, kParamMixer);
        knob(kTipTone, kParamTone);
        knob(kTipDecay, kParamDecay);
        knob(kTipTension, kParamTension);
        knob(kTipDrip, kParamDrip);
        knob(kTipSpread, kParamSpread);
        knob(kTipBloom, kParamBloom);
        fTipRect[kTipPower]     = fRectPower;
        fTipRect[kTipFuse]      = { (kPowerX + kJewelX) * 0.5f - 14.0f, kJewelY - 18.0f, 28.0f, 36.0f };
        fTipRect[kTipInMeter]   = fRectInMeter;
        fTipRect[kTipOutMeter]  = fRectOutMeter;
        fTipRect[kTipCutOff]    = fRectCutOff;
        fTipRect[kTipPrev]      = fRectPresetPrev;
        fTipRect[kTipPreset]    = fRectPresetDrop;
        fTipRect[kTipNext]      = fRectPresetNext;
        fTipRect[kTipSave]      = fRectPresetSave;
        fTipRect[kTipReset]     = fRectPresetReset;
        fTipRect[kTipBrown]     = fRectThemeBrown;
        fTipRect[kTipBlonde]    = fRectThemeBlonde;
        fTipRect[kTipDrawer]    = fRectDrawerToggle;
        fTipRect[kTipHelp]      = fRectHelp;
        for (int i = 0; i < 4; ++i) fTipRect[kTipTank6G15 + i] = fRectTankBtns[i];
        for (int i = 0; i < 2; ++i) fTipRect[kTip6K6 + i] = fRectTubeBtns[i];
        for (int i = 0; i < 3; ++i) fTipRect[kTipThin + i] = fRectVoiceBtns[i];
        fTipRect[kTipKick]      = fRectKickBtn;
        fTipRect[kTipSprings]   = fRectSpringWindow;
    }

    int tipAt(float lx, float ly) const noexcept {
        if (fRectJewel.contains(lx, ly))
            return v63help::kTipPower; // the lamp works like the switch
        const int n = fExpanded ? static_cast<int>(v63help::kTipCount) : static_cast<int>(v63help::kTipDecay);
        for (int i = 0; i < n; ++i)
            if (fTipRect[i].contains(lx, ly))
                return i;
        return -1;
    }

    void updateTip(float lx, float ly) {
        const int id = (fSettings.tips && !fPresetMenuOpen && !fSaveOpen) ? tipAt(lx, ly) : -1;
        if (id == fTipId)
            return;
        if (fTipVisible)
            repaint();
        fTipId = id;
        fTipVisible = false;
        fTipDone = false;
        fTipSince = std::chrono::steady_clock::now();
    }

    // gone until the mouse reaches another control
    void hideTip() {
        if (fTipVisible)
            repaint();
        fTipVisible = false;
        fTipDone = true;
    }

    // Two columns: factory presets left, your own presets right (scrolls with the mouse wheel).
    static constexpr int kMenuRows = 12;
    static constexpr float kMenuColW = 232.0f;
    static constexpr float kMenuHeadH = 22.0f;

    Rect getPresetMenuRect() const noexcept {
        const float h = kMenuHeadH + static_cast<float>(kMenuRows) * kMenuItemH + 10.0f;
        // opens upwards over the amp, so it fits the compact window
        return { fRectPresetDrop.x, fRectPresetDrop.y - 4.0f - h, kMenuColW * 2.0f + 12.0f, h };
    }

    Rect menuItemRect(int col, int row) const noexcept {
        const Rect m = getPresetMenuRect();
        return { m.x + 4.0f + static_cast<float>(col) * (kMenuColW + 4.0f), m.y + kMenuHeadH + 4.0f + row * kMenuItemH,
                 kMenuColW, kMenuItemH - 2.0f };
    }

    bool menuHit(float lx, float ly, int& col, int& row, bool& onDelete) const noexcept {
        for (int c = 0; c < 2; ++c) {
            const int rows = (c == 0) ? static_cast<int>(f6g15::kNumFactoryPresets)
                                      : std::min(kMenuRows, static_cast<int>(fUser.size()) - fUserScroll);
            for (int r = 0; r < rows && r < kMenuRows; ++r) {
                const Rect it = menuItemRect(c, r);
                if (it.contains(lx, ly)) {
                    col = c;
                    row = r;
                    onDelete = (c == 1 && lx >= it.x + it.w - 24.0f);
                    return true;
                }
            }
        }
        return false;
    }

    int numPresets() const noexcept {
        return static_cast<int>(f6g15::kNumFactoryPresets + fUser.size());
    }

    const f6g15::Preset* presetAt(int idx) const noexcept {
        if (idx < 0)
            return nullptr;
        if (idx < static_cast<int>(f6g15::kNumFactoryPresets))
            return &f6g15::kFactoryPresets[idx];
        const size_t j = static_cast<size_t>(idx) - f6g15::kNumFactoryPresets;
        return j < fUser.size() ? &fUser[j].values : nullptr;
    }

    std::string presetName(int idx) const {
        if (idx < 0)
            return std::string();
        if (idx < static_cast<int>(f6g15::kNumFactoryPresets))
            return f6g15::kFactoryPresets[idx].name;
        const size_t j = static_cast<size_t>(idx) - f6g15::kNumFactoryPresets;
        return j < fUser.size() ? fUser[j].name : std::string();
    }

    // Own presets win over a factory preset of the same name, as they are what the user saved last.
    int findPreset(const std::string& name) const {
        for (size_t j = 0; j < fUser.size(); ++j)
            if (fUser[j].name == name)
                return static_cast<int>(f6g15::kNumFactoryPresets + j);
        for (uint32_t i = 0; i < f6g15::kNumFactoryPresets; ++i)
            if (name == f6g15::kFactoryPresets[i].name)
                return static_cast<int>(i);
        return -1;
    }

    f6g15::Preset currentValues() const noexcept {
        f6g15::Preset p = f6g15::kFactoryPresets[0];
        p.name = nullptr;
        p.inputGainDb = fParams[kParamInputGain];
        p.dwell = fParams[kParamDwell];
        p.mixer = fParams[kParamMixer];
        p.tone = fParams[kParamTone];
        p.outputGainDb = fParams[kParamOutputGain];
        p.decay = fParams[kParamDecay];
        p.tension = fParams[kParamTension];
        p.tankLength = static_cast<int>(std::lround(fParams[kParamTankLength]));
        p.spread = fParams[kParamSpread];
        p.bloom = fParams[kParamBloom];
        p.drip = fParams[kParamDrip];
        p.tubeType = static_cast<int>(std::lround(fParams[kParamTubeType]));
        p.voicing = static_cast<int>(std::lround(fParams[kParamVoicing]));
        return p;
    }

    // true when a control was moved away from the selected preset (shown as '*' after the name)
    bool presetModified() const noexcept {
        return differsFrom(fCurrentPreset);
    }

    // Host-side changes (project loaded, program picked in the host): show the preset that matches the values.
    void resolvePreset() {
        if (presetModified()) {
            for (int i = 0; i < numPresets(); ++i)
                if (!differsFrom(i)) {
                    fCurrentPreset = i;
                    break;
                }
        }
        if (fCurrentPreset >= 0 && !presetModified() && presetName(fCurrentPreset) != fStoredName)
            storePresetName();
        repaint();
    }

    void storePresetName() {
        fStoredName = presetName(fCurrentPreset);
        setState("preset", fStoredName.c_str());
    }

    bool differsFrom(int idx) const noexcept {
        const f6g15::Preset* p = presetAt(idx);
        if (p == nullptr)
            return false;
        const f6g15::Preset c = currentValues();
        auto ne = [](float a, float b) { return std::fabs(a - b) > 0.02f; };
        return ne(p->inputGainDb, c.inputGainDb) || ne(p->dwell, c.dwell) || ne(p->mixer, c.mixer)
            || ne(p->tone, c.tone) || ne(p->outputGainDb, c.outputGainDb) || ne(p->decay, c.decay)
            || ne(p->tension, c.tension) || p->tankLength != c.tankLength || ne(p->spread, c.spread)
            || ne(p->bloom, c.bloom) || ne(p->drip, c.drip) || p->tubeType != c.tubeType
            || p->voicing != c.voicing;
    }

    void openSaveDialog() {
        fPresetMenuOpen = false;
        const int nf = static_cast<int>(f6g15::kNumFactoryPresets);
        if (fCurrentPreset >= nf) {
            fSaveName = presetName(fCurrentPreset); // saving again overwrites your own preset
        } else {
            for (int n = 1; n < 1000; ++n) {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "My Preset %d", n);
                if (findPreset(buf) < nf) { fSaveName = buf; break; }
            }
        }
        fSaveFresh = true;
        fSaveOpen = true;
        getWindow().focus();
        repaint();
    }

    void commitSave() {
        const std::string name = v63presets::sanitizeName(fSaveName);
        if (name.empty())
            return;
        if (!v63presets::save(name, currentValues())) {
            fSaveError = true;
            repaint();
            return;
        }
        fSaveError = false;
        fSaveOpen = false;
        fUser = v63presets::loadAll();
        fCurrentPreset = findPreset(name);
        storePresetName();
        repaint();
    }

    void deleteUserPreset(int j) {
        if (j < 0 || j >= static_cast<int>(fUser.size()))
            return;
        const std::string current = presetName(fCurrentPreset);
        v63presets::remove(fUser[static_cast<size_t>(j)].name);
        fUser = v63presets::loadAll();
        fDeleteArmed = -1;
        fUserScroll = std::clamp(fUserScroll, 0, std::max(0, static_cast<int>(fUser.size()) - kMenuRows));
        fCurrentPreset = findPreset(current);
    }

    Rect saveDialogRect() const noexcept {
        return { kBaseW * 0.5f - 180.0f, 70.0f, 360.0f, 150.0f };
    }

    Rect saveDialogButton(const Rect& d, bool save) const noexcept {
        return save ? Rect{ d.x + d.w - 104.0f, d.y + d.h - 40.0f, 88.0f, 26.0f }
                    : Rect{ d.x + d.w - 200.0f, d.y + d.h - 40.0f, 88.0f, 26.0f };
    }

    void setParamAndNotify(uint32_t id, float val) {
        fParams[id] = val;
        setParameterValue(id, val);
    }

    void applyPresetValuesLocal(int idx) noexcept {
        const f6g15::Preset* pp = presetAt(idx);
        if (pp == nullptr)
            return;
        const auto& p = *pp;
        fParams[kParamInputGain]  = p.inputGainDb;
        fParams[kParamDwell]      = p.dwell;
        fParams[kParamMixer]      = p.mixer;
        fParams[kParamTone]       = p.tone;
        fParams[kParamOutputGain] = p.outputGainDb;
        fParams[kParamPower]      = 1.0f;
        fParams[kParamCutOff]     = 0.0f;
        fParams[kParamDecay]      = p.decay;
        fParams[kParamTension]    = p.tension;
        fParams[kParamTankLength] = static_cast<float>(p.tankLength);
        fParams[kParamSpread]     = p.spread;
        fParams[kParamBloom]      = p.bloom;
        fParams[kParamDrip]       = p.drip;
        fParams[kParamTubeType]   = static_cast<float>(p.tubeType);
        fParams[kParamVoicing]    = static_cast<float>(p.voicing);
    }

    void selectPreset(int idx) {
        if (presetAt(idx) == nullptr)
            return;
        fCurrentPreset = idx;
        fDeleteArmed = -1;
        storePresetName();
        applyPresetValuesLocal(idx);
        const uint32_t ids[] = {
            kParamInputGain, kParamDwell, kParamMixer, kParamTone, kParamOutputGain,
            kParamPower, kParamCutOff, kParamDecay, kParamTension, kParamTankLength,
            kParamSpread, kParamBloom, kParamDrip, kParamTubeType, kParamVoicing
        };
        for (uint32_t id : ids) {
            editParameter(id, true);
            setParameterValue(id, fParams[id]);
            editParameter(id, false);
        }
        repaint();
    }

    // The window keeps the artwork's aspect ratio when the host resizes it; the ratio changes with the drawer.
    void applyConstraints() {
        const float logicalH = fExpanded ? kExpandedH : kCompactH;
        setGeometryConstraints(static_cast<uint>(kBaseW * 0.6f), static_cast<uint>(logicalH * 0.6f), true);
    }

    void toggleDrawer() {
        fExpanded = !fExpanded;
        fPresetMenuOpen = false;
        const float currentScale = fDrawScale;
        const uint targetW = static_cast<uint>(std::round(kBaseW * currentScale));
        const uint targetH = static_cast<uint>(std::round((fExpanded ? kExpandedH : kCompactH) * currentScale));
        applyConstraints();
        setSize(targetW, targetH);
        repaint();
    }

    void triggerTankKick() {
        fKickAnim = 1.0f;
        setState("kick", "1");
        repaint();
    }

    void label(float x, float y, const char* txt, float size, Color c, int align = ALIGN_CENTER | ALIGN_MIDDLE,
               float spacing = 1.2f) {
        fontFaceId(fFont);
        fontSize(size);
        textAlign(align);
        textLetterSpacing(spacing);
        fillColor(c);
        text(x, y, txt, nullptr);
        textLetterSpacing(0.0f);
    }

    void sprite(const NanoImage& img, float cx, float cy, float sizeLogical, float alpha = 1.0f) {
        const float half = sizeLogical * 0.5f;
        beginPath();
        rect(cx - half, cy - half, sizeLogical, sizeLogical);
        fillPaint(imagePattern(cx - half, cy - half, sizeLogical, sizeLogical, 0.0f, img, alpha));
        fill();
    }

    // -------------------------------------------------------------------------
    // Drawing subroutines
    // -------------------------------------------------------------------------
    void drawJewelGlow(bool powered) {
        if (!powered)
            return;
        // steady glow on top of the lit render (no animation: an idle window then costs no redraws)
        beginPath();
        circle(kJewelX, kJewelY, 22.0f);
        fillPaint(radialGradient(kJewelX, kJewelY, 9.0f, 22.0f,
                                 Color(255, 90, 40, 8.0f / 255.0f),
                                 Color(255, 70, 30, 0.000f)));
        fill();
    }

    float knobNorm(const KnobDef& k) const noexcept {
        return clampf((fParams[k.paramId] - k.minVal) / (k.maxVal - k.minVal), 0.0f, 1.0f);
    }

    void drawHeroKnob(const ThemePalette& pal, int idx, int themeId) {
        const auto& k = fKnobs[idx];
        const int frame = static_cast<int>(std::round(knobNorm(k) * (kKnobFrames - 1)));
        const int row = frame / kKnobGrid, col = frame % kKnobGrid;
        const float x = k.cx - kKnobCanvas * 0.5f;
        const float y = k.cy - kKnobCanvas * 0.5f;
        const float sheet = kKnobCanvas * kKnobGrid;
        beginPath();
        rect(x, y, kKnobCanvas, kKnobCanvas);
        fillPaint(imagePattern(x - col * kKnobCanvas, y - row * kKnobCanvas, sheet, sheet, 0.0f, fImgStrip[themeId], 1.0f));
        fill();
        (void)pal; // no hover ring: the value readout above the knob is the only hover feedback
    }

    void drawKnob(const ThemePalette& pal, int idx, int themeId) {
        const auto& k = fKnobs[idx];
        const float norm = knobNorm(k);
        const float a = (kSweepStartDeg + norm * kSweepDeg) * (kPi / 180.0f);
        sprite(fImgKnob[themeId], k.cx, k.cy, kFlatSpriteLogical * (k.radius / kFlatKnobR));

        // painted pointer line across the knob top (top face is ~0.86 r)
        const float r0 = k.radius * 0.16f;
        const float r1 = k.radius * 0.80f;
        beginPath();
        moveTo(k.cx + std::cos(a) * r0, k.cy + std::sin(a) * r0);
        lineTo(k.cx + std::cos(a) * r1, k.cy + std::sin(a) * r1);
        strokeColor(pal.pointer);
        strokeWidth(k.radius >= 25.0f ? 3.0f : 2.4f);
        lineCap(ROUND);
        stroke();
    }

    void drawValueReadout(const ThemePalette& pal, int idx) {
        const auto& k = fKnobs[idx];
        if (k.kind == kKnobGain)
            return; // the rail shows dB values permanently
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%.1f", fParams[k.paramId]);
        const float pw = 38.0f, ph = 17.0f;
        const float py = k.cy - k.radius - (k.kind == kKnobHero ? 34.0f : 26.0f) - ph;
        const float px = k.cx - pw * 0.5f;
        beginPath();
        roundedRect(px, py, pw, ph, 3.0f);
        fillColor(Color(12, 10, 9, 0.922f));
        fill();
        strokeColor(pal.accent);
        strokeWidth(1.0f);
        stroke();
        label(k.cx, py + ph * 0.5f + 0.5f, buf, 11.5f, Color(250, 240, 222), ALIGN_CENTER | ALIGN_MIDDLE, 0.6f);
    }

    void drawButton(const ThemePalette& pal, const Rect& r, const char* txt, bool active, float fontPx = 12.0f) {
        beginPath();
        roundedRect(r.x, r.y, r.w, r.h, 3.5f);
        if (active)
            fillPaint(linearGradient(r.x, r.y, r.x, r.y + r.h, pal.btnActiveTop, pal.btnActiveBottom));
        else
            fillPaint(linearGradient(r.x, r.y, r.x, r.y + r.h, pal.btnTop, pal.btnBottom));
        fill();
        strokeColor(pal.btnBorder);
        strokeWidth(1.0f);
        stroke();
        // top edge highlight
        beginPath();
        moveTo(r.x + 3.0f, r.y + 1.2f);
        lineTo(r.x + r.w - 3.0f, r.y + 1.2f);
        strokeColor(active ? Color(255, 250, 238, 0.627f) : Color(255, 255, 255, 0.110f));
        strokeWidth(1.0f);
        stroke();
        label(r.x + r.w * 0.5f, r.y + r.h * 0.5f + 0.5f, txt, fontPx,
              active ? pal.btnActiveText : pal.btnText, ALIGN_CENTER | ALIGN_MIDDLE, 1.3f);
    }

    void drawTopStrips(const ThemePalette& pal, int themeId) {
        drawButton(pal, fRectPresetPrev, "<", false, 13.0f);
        drawButton(pal, fRectPresetNext, ">", false, 13.0f);

        const Rect& d = fRectPresetDrop;
        beginPath();
        roundedRect(d.x, d.y, d.w, d.h, 3.5f);
        fillColor(Color(8, 7, 7));
        fill();
        strokeColor(fPresetMenuOpen ? pal.accent : Color(70, 64, 58, 0.784f));
        strokeWidth(1.0f);
        stroke();
        std::string pName = fCurrentPreset >= 0 ? presetName(fCurrentPreset) : std::string("Custom");
        if (presetModified())
            pName += " *";
        label(d.x + 11.0f, d.y + d.h * 0.5f + 0.5f, pName.c_str(), 13.0f, Color(238, 214, 168),
              ALIGN_LEFT | ALIGN_MIDDLE, 0.6f);
        const float cx = d.x + d.w - 13.0f;
        const float cy = d.y + d.h * 0.5f;
        beginPath();
        moveTo(cx - 4.0f, cy - 2.0f);
        lineTo(cx + 4.0f, cy - 2.0f);
        lineTo(cx, cy + 3.0f);
        closePath();
        fillColor(pal.accent);
        fill();

        drawButton(pal, fRectPresetSave, "SAVE", fSaveOpen);
        drawButton(pal, fRectPresetReset, "RESET", false);

        drawButton(pal, fRectThemeBrown, "BROWN", themeId == kThemeBrown);
        drawButton(pal, fRectThemeBlonde, "BLONDE", themeId == kThemeBlonde);
        const Rect& t = fRectDrawerToggle;
        drawButton(pal, Rect{ t.x, t.y, t.w, t.h }, "MOD / TANK    ", fExpanded);
        const float tx = t.x + t.w - 17.0f, ty = t.y + t.h * 0.5f;
        beginPath();
        if (fExpanded) { moveTo(tx - 4.0f, ty + 2.0f); lineTo(tx + 4.0f, ty + 2.0f); lineTo(tx, ty - 3.0f); }
        else           { moveTo(tx - 4.0f, ty - 2.0f); lineTo(tx + 4.0f, ty - 2.0f); lineTo(tx, ty + 3.0f); }
        closePath();
        fillColor(fExpanded ? pal.btnActiveText : pal.accent);
        fill();
    }

    void drawRail(const ThemePalette& pal, int themeId, bool powered) {
        // gain knobs
        drawKnob(pal, kIdxInput, themeId);
        drawKnob(pal, kIdxOutput, themeId);

        const float inDb = fParams[kParamInputGain];
        const float outDb = fParams[kParamOutputGain];
        char buf[24];

        label(kInLabelX, kIoLabelY0, "INPUT", 12.0f, pal.silk, ALIGN_LEFT | ALIGN_MIDDLE, 1.6f);
        std::snprintf(buf, sizeof(buf), "%+.1f dB", inDb);
        label(kInLabelX, kIoLabelY1, buf, 12.5f, std::fabs(inDb) > 0.05f ? pal.accent : pal.silkDim,
              ALIGN_LEFT | ALIGN_MIDDLE, 0.4f);

        label(kOutLabelX, kIoLabelY0, "OUTPUT", 12.0f, pal.silk, ALIGN_RIGHT | ALIGN_MIDDLE, 1.6f);
        std::snprintf(buf, sizeof(buf), "%+.1f dB", outDb);
        label(kOutLabelX, kIoLabelY1, buf, 12.5f, std::fabs(outDb) > 0.05f ? pal.accent : pal.silkDim,
              ALIGN_RIGHT | ALIGN_MIDDLE, 0.4f);

        drawLedMeter(fRectInMeter, fMeterInL, fMeterInR, fPeakInL, fPeakInR, powered);
        drawLedMeter(fRectOutMeter, fMeterOutL, fMeterOutR, fPeakOutL, fPeakOutR, powered);

        drawCutOff(pal);
    }

    void drawLedMeter(const Rect& r, float lvlL, float lvlR, float pkL, float pkR, bool powered) {
        auto toNorm = [](float lin) -> float {
            if (lin <= 0.0015f) return 0.0f;
            const float db = 20.0f * std::log10(lin);
            return clampf((db + 54.0f) / 57.0f, 0.0f, 1.0f);
        };
        constexpr int kSegs = 28;
        const float gap = 1.6f;
        const float segW = (r.w - (kSegs - 1) * gap) / static_cast<float>(kSegs);
        const float barH = (r.h - 2.0f) * 0.5f;

        auto bar = [&](float by, float lvl, float pk) {
            const float n = powered ? toNorm(lvl) : 0.0f;
            const float p = powered ? toNorm(pk) : 0.0f;
            const int lit = static_cast<int>(std::round(n * kSegs));
            const int peakSeg = static_cast<int>(std::round(p * kSegs)) - 1;
            for (int s = 0; s < kSegs; ++s) {
                const float frac = static_cast<float>(s) / static_cast<float>(kSegs - 1);
                const bool on = (s < lit) || (s == peakSeg && p > 0.02f);
                Color c;
                if (frac >= 0.9f)       c = on ? Color(255, 64, 40) : Color(70, 18, 14);
                else if (frac >= 0.7f)  c = on ? Color(255, 176, 52) : Color(62, 42, 14);
                else                    c = on ? Color(150, 222, 110) : Color(26, 40, 22);
                const float sx = r.x + s * (segW + gap);
                beginPath();
                rect(sx, by, segW, barH);
                fillColor(c);
                fill();
            }
        };
        bar(r.y, lvlL, pkL);
        bar(r.y + barH + 2.0f, lvlR, pkR);

        // glass reflection over the window
        beginPath();
        rect(r.x, r.y, r.w, r.h * 0.45f);
        fillPaint(linearGradient(r.x, r.y, r.x, r.y + r.h * 0.45f, Color(255, 255, 255, 0.102f), Color(255, 255, 255, 0.000f)));
        fill();
    }

    void drawCutOff(const ThemePalette& pal) {
        const bool active = (fParams[kParamCutOff] >= 0.5f);
        const Rect& r = fRectCutOff;
        // chrome footswitch cap
        const float cx = r.x + 18.0f;
        const float cy = r.y + r.h * 0.5f;
        beginPath();
        circle(cx + 1.0f, cy + 2.0f, 12.0f);
        fillColor(Color(0, 0, 0, 0.471f));
        fill();
        beginPath();
        circle(cx, cy, 12.0f);
        fillPaint(linearGradient(cx - 10.0f, cy - 10.0f, cx + 10.0f, cy + 10.0f, Color(240, 240, 242), Color(70, 72, 76)));
        fill();
        beginPath();
        circle(cx, cy, active ? 7.0f : 8.0f);
        fillPaint(radialGradient(cx - 2.0f, cy - 3.0f, 1.0f, 9.0f,
                                 active ? Color(170, 170, 174) : Color(250, 250, 252),
                                 active ? Color(60, 60, 64) : Color(130, 132, 138)));
        fill();
        // red LED
        const float lx = r.x + 40.0f;
        if (active) {
            beginPath();
            circle(lx, cy, 9.0f);
            fillPaint(radialGradient(lx, cy, 1.5f, 9.0f, Color(255, 50, 30, 0.588f), Color(255, 30, 10, 0.000f)));
            fill();
        }
        beginPath();
        circle(lx, cy, 3.6f);
        fillColor(active ? Color(255, 90, 60) : Color(80, 20, 16));
        fill();
        label(r.x + 52.0f, cy + 0.5f, "CUT-OFF", 12.5f, active ? Color(255, 210, 190) : pal.silk,
              ALIGN_LEFT | ALIGN_MIDDLE, 1.5f);
    }

    void drawSegButton(const ThemePalette& pal, const Rect& r, const char* txt, bool active) {
        drawButton(pal, r, txt, active, 11.5f);
    }

    void drawModDrawer(const ThemePalette& pal, int themeId) {
        for (int i = kIdxFirstMod; i < static_cast<int>(fKnobs.size()); ++i)
            drawKnob(pal, i, themeId);

        // spring icon under TANK LENGTH
        beginPath();
        const float iy = kTankLabelY;
        moveTo(440.0f - 98.0f, iy);
        lineTo(440.0f - 56.0f, iy);
        moveTo(440.0f + 56.0f, iy);
        for (int z = 0; z <= 12; ++z)
            lineTo(440.0f + 56.0f + z * 3.5f, iy + ((z % 2 == 0) ? -2.5f : 2.5f));
        strokeColor(pal.silkDim);
        strokeWidth(1.0f);
        stroke();

        const char* tank[4] = { "6G15", "SHORT", "LONG", "TUBBY" };
        const int curTank = static_cast<int>(std::round(fParams[kParamTankLength]));
        for (int i = 0; i < 4; ++i)
            drawSegButton(pal, fRectTankBtns[i], tank[i], curTank == i);

        const char* tubes[2] = { "6K6", "6V6" };
        const int curTube = static_cast<int>(std::round(fParams[kParamTubeType]));
        for (int i = 0; i < 2; ++i)
            drawSegButton(pal, fRectTubeBtns[i], tubes[i], curTube == i);

        const char* voices[3] = { "THIN", "STOCK", "FAT" };
        const int curVoice = static_cast<int>(std::round(fParams[kParamVoicing]));
        for (int i = 0; i < 3; ++i)
            drawSegButton(pal, fRectVoiceBtns[i], voices[i], curVoice == i);

        // KICK TANK: chrome-rimmed red push button
        const Rect& r = fRectKickBtn;
        const bool flashing = fKickAnim > 0.35f;
        beginPath();
        roundedRect(r.x, r.y, r.w, r.h, 4.0f);
        fillPaint(linearGradient(r.x, r.y, r.x, r.y + r.h, Color(232, 232, 236), Color(92, 94, 100)));
        fill();
        beginPath();
        roundedRect(r.x + 2.5f, r.y + 2.5f, r.w - 5.0f, r.h - 5.0f, 3.0f);
        fillPaint(linearGradient(r.x, r.y, r.x, r.y + r.h,
                                 flashing ? Color(255, 120, 80) : Color(170, 34, 24),
                                 flashing ? Color(220, 50, 30) : Color(96, 16, 12)));
        fill();
        label(r.x + r.w * 0.5f, r.y + r.h * 0.5f + 0.5f, "KICK TANK", 12.5f, Color(255, 240, 228),
              ALIGN_CENTER | ALIGN_MIDDLE, 1.6f);
    }

    void drawSpringTank(const ThemePalette& pal, bool powered) {
        const Rect& r = fRectSpringWindow;
        const float energy = powered ? clampf(std::max(fSpringEnergy, fKickAnim), 0.0f, 1.0f) : 0.0f;
        const float sx0 = kSpringX0;
        const float sx1 = kSpringX1;

        auto springPath = [&](float baseY, float phaseOffset, int coils, float amp, float yOff, float vibScale) {
            const float span = sx1 - sx0;
            const int steps = coils * 6;
            beginPath();
            for (int i = 0; i <= steps; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(steps);
                const float env = std::sin(u * kPi);
                const float vib = env * energy * vibScale * (6.0f * std::sin(fAnimPhase + u * 11.0f + phaseOffset)
                                                           + 3.2f * std::sin(fAnimPhase * 1.7f - u * 19.0f));
                const float coilY = std::sin(u * static_cast<float>(coils) * kTwoPi) * amp;
                const float px = sx0 + u * span;
                const float py = baseY + yOff + coilY + vib;
                if (i == 0) moveTo(px, py);
                else        lineTo(px, py);
            }
        };

        auto drawSpring = [&](float baseY, float phaseOffset, int coils) {
            // hooks into the transducers
            for (float hx : { sx0 - 10.0f, sx1 + 10.0f }) {
                beginPath();
                moveTo(hx, baseY);
                lineTo(hx < 440.0f ? sx0 : sx1, baseY);
                strokeColor(Color(40, 42, 46));
                strokeWidth(1.6f);
                stroke();
            }
            springPath(baseY, phaseOffset, coils, 3.2f, 4.5f, 0.7f);   // shadow on the pan
            strokeColor(Color(10, 12, 14, 0.275f));
            strokeWidth(3.0f);
            stroke();
            springPath(baseY, phaseOffset, coils, 4.4f, 0.0f, 1.0f);   // wire
            strokeColor(Color(52, 55, 60));
            strokeWidth(2.4f);
            stroke();
            springPath(baseY, phaseOffset, coils, 4.4f, -0.8f, 1.0f);  // highlight
            strokeColor(Color(236, 240, 246, 0.784f));
            strokeWidth(0.9f);
            stroke();
        };

        drawSpring(kSpringY0, 0.0f, 58);
        drawSpring(kSpringY1, 2.1f, 68);

        // printed on the clear steel between the two springs
        label(r.x + r.w * 0.5f, (kSpringY0 + kSpringY1) * 0.5f + 0.5f,
              "CLICK THE SPRINGS TO KICK THE TANK", 11.0f,
              fHoveringSprings ? Color(20, 12, 8) : Color(26, 28, 32, 0.9f), ALIGN_CENTER | ALIGN_MIDDLE, 1.8f);
        if (fHoveringSprings) {
            beginPath();
            roundedRect(r.x + 1.0f, r.y + 1.0f, r.w - 2.0f, r.h - 2.0f, 7.0f);
            strokeColor(Color(pal.accent.red, pal.accent.green, pal.accent.blue, 0.7f));
            strokeWidth(1.5f);
            stroke();
        }
    }

    // -------------------------------------------------------------------------
    // Help
    // -------------------------------------------------------------------------

    // Wrapped text; returns its height. With draw = false it only measures.
    float paragraph(float x, float y, float w, const char* txt, float size, Color c, bool draw = true) {
        fontFaceId(fFont);
        fontSize(size);
        textAlign(ALIGN_LEFT | ALIGN_TOP);
        textLetterSpacing(0.25f);
        textLineHeight(1.0f);
        float b[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        textBoxBounds(x, y, w, txt, nullptr, b);
        if (draw) {
            fillColor(c);
            textBox(x, y, w, txt, nullptr);
        }
        textLetterSpacing(0.0f);
        return b[3] - b[1];
    }

    void drawHelpButton(const ThemePalette& pal) {
        const Rect& r = fRectHelp;
        const bool hot = r.contains(fMouseX, fMouseY) || fHelpOpen;
        const float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.5f;
        beginPath();
        circle(cx, cy, r.w * 0.5f - 1.0f);
        fillColor(hot ? pal.accent : Color(18, 16, 15));
        fill();
        strokeColor(pal.accent);
        strokeWidth(1.2f);
        stroke();
        label(cx, cy + 0.5f, "?", 15.0f, hot ? Color(24, 16, 12) : pal.accent, ALIGN_CENTER | ALIGN_MIDDLE, 0.0f);
    }

    void drawTip(const ThemePalette& pal, float logicalH) {
        const Rect& t = fTipRect[fTipId];
        const v63help::Tip& tip = v63help::kTips[fTipId];
        const char* const txt = tip.text.get(fGerman);
        const float w = 262.0f, pad = 11.0f, kTipFont = 16.0f;
        const float textH = paragraph(0.0f, 0.0f, w - 2.0f * pad, txt, kTipFont, pal.silk, false);
        const float h = pad + 20.0f + textH + pad - 1.0f;
        const float x = clampf(t.x + t.w * 0.5f - w * 0.5f, 6.0f, kBaseW - w - 6.0f);
        float y = t.y + t.h + 6.0f;
        if (y + h > logicalH - 4.0f)
            y = t.y - 6.0f - h;

        beginPath();
        roundedRect(x + 2.0f, y + 3.0f, w, h, 5.0f);
        fillColor(Color(0, 0, 0, 0.45f));
        fill();
        beginPath();
        roundedRect(x, y, w, h, 5.0f);
        fillColor(Color(20, 18, 16, 0.97f));
        fill();
        strokeColor(pal.accent);
        strokeWidth(1.0f);
        stroke();
        label(x + pad, y + pad + 5.0f, tip.title, 14.5f, pal.accent, ALIGN_LEFT | ALIGN_MIDDLE, 1.3f);
        paragraph(x + pad, y + pad + 19.0f, w - 2.0f * pad, txt, kTipFont, Color(240, 232, 216));
    }

    Rect helpRect() const noexcept {
        const float h = 376.0f;
        return { 30.0f, ((fExpanded ? kExpandedH : kCompactH) - h) * 0.5f, kBaseW - 60.0f, h };
    }
    Rect helpTab(int i) const noexcept {
        const Rect p = helpRect();
        return { p.x + 16.0f + static_cast<float>(i) * 134.0f, p.y + 12.0f, 128.0f, 26.0f };
    }
    Rect helpClose() const noexcept {
        const Rect p = helpRect();
        return { p.x + p.w - 42.0f, p.y + 12.0f, 26.0f, 26.0f };
    }
    Rect helpFooter(int i) const noexcept { // 0 = Deutsch, 1 = English, 2 = hints on/off
        const Rect p = helpRect();
        const float x[3] = { 16.0f, 104.0f, 206.0f };
        const float w[3] = { 84.0f, 84.0f, 196.0f };
        return { p.x + x[i], p.y + p.h - 38.0f, w[i], 26.0f };
    }

    void clickHelpPage(float lx, float ly) {
        if (helpClose().contains(lx, ly) || !helpRect().contains(lx, ly)) {
            fHelpOpen = false;
            return;
        }
        for (int i = 0; i < v63help::kTabCount; ++i)
            if (helpTab(i).contains(lx, ly))
                fHelpTab = i;
        for (int i = 0; i < 2; ++i)
            if (helpFooter(i).contains(lx, ly)) {
                fGerman = (i == 0);
                fSettings.language = fGerman ? "de" : "en";
                v63presets::saveSettings(fSettings);
            }
        if (helpFooter(2).contains(lx, ly)) {
            fSettings.tips = !fSettings.tips;
            v63presets::saveSettings(fSettings);
        }
    }

    void drawHelpPage(const ThemePalette& pal, float logicalH) {
        beginPath();
        rect(0.0f, 0.0f, kBaseW, logicalH);
        fillColor(Color(0, 0, 0, 0.55f));
        fill();

        const Rect p = helpRect();
        beginPath();
        roundedRect(p.x, p.y, p.w, p.h, 7.0f);
        fillColor(Color(20, 18, 16, 0.985f));
        fill();
        strokeColor(pal.accent);
        strokeWidth(1.2f);
        stroke();

        for (int i = 0; i < v63help::kTabCount; ++i)
            drawButton(pal, helpTab(i), v63help::kTabs[i].get(fGerman), i == fHelpTab, 13.0f);

        const Rect x = helpClose();
        drawButton(pal, x, "", false);
        const float cx = x.x + x.w * 0.5f, cy = x.y + x.h * 0.5f;
        beginPath();
        moveTo(cx - 5.0f, cy - 5.0f); lineTo(cx + 5.0f, cy + 5.0f);
        moveTo(cx + 5.0f, cy - 5.0f); lineTo(cx - 5.0f, cy + 5.0f);
        strokeColor(x.contains(fMouseX, fMouseY) ? pal.accent : pal.silk);
        strokeWidth(1.8f);
        stroke();

        const float colW = (p.w - 32.0f - 32.0f) * 0.5f;
        float y[2] = { p.y + 52.0f, p.y + 52.0f };
        for (const auto& e : v63help::kEntries) {
            if (e.tab != fHelpTab)
                continue;
            const float ex = p.x + 18.0f + static_cast<float>(e.column) * (colW + 32.0f);
            float& ey = y[e.column];
            label(ex, ey + 8.0f, e.title.get(fGerman), 15.0f, pal.accent, ALIGN_LEFT | ALIGN_MIDDLE, 1.3f);
            ey += 19.0f + paragraph(ex, ey + 19.0f, colW, e.text.get(fGerman), 16.5f, Color(236, 229, 214)) + 10.0f;
        }
        if (fSnapshotMode && std::max(y[0], y[1]) - 10.0f > p.y + p.h - 46.0f)
            d_stderr("help tab %d (%s) is too long: %.0f px over", fHelpTab, fGerman ? "de" : "en",
                     std::max(y[0], y[1]) - 10.0f - (p.y + p.h - 46.0f));

        drawButton(pal, helpFooter(0), "DEUTSCH", fGerman);
        drawButton(pal, helpFooter(1), "ENGLISH", !fGerman);
        drawButton(pal, helpFooter(2),
                   fSettings.tips ? (fGerman ? "MOUSEOVER-HILFE: AN" : "MOUSE-OVER HINTS: ON")
                                  : (fGerman ? "MOUSEOVER-HILFE: AUS" : "MOUSE-OVER HINTS: OFF"), fSettings.tips);
        label(p.x + p.w - 18.0f, p.y + p.h - 25.0f, "BLENDER REVERB 63   " V63_VERSION_STRING, 11.5f, pal.silkDim,
              ALIGN_RIGHT | ALIGN_MIDDLE, 1.0f);
    }

    void drawPresetMenu(const ThemePalette& pal) {
        const Rect m = getPresetMenuRect();

        beginPath();
        roundedRect(m.x + 2.0f, m.y + 4.0f, m.w, m.h, 5.0f);
        fillColor(Color(0, 0, 0, 0.588f));
        fill();

        beginPath();
        roundedRect(m.x, m.y, m.w, m.h, 5.0f);
        fillColor(Color(14, 12, 11, 0.973f));
        fill();
        strokeColor(pal.accent);
        strokeWidth(1.0f);
        stroke();

        // headers and the line between the columns
        const float hx1 = m.x + 4.0f + kMenuColW + 4.0f;
        label(m.x + 13.0f, m.y + kMenuHeadH * 0.5f + 2.0f, "FACTORY", 11.0f, pal.silkDim, ALIGN_LEFT | ALIGN_MIDDLE, 1.6f);
        label(hx1 + 9.0f, m.y + kMenuHeadH * 0.5f + 2.0f, "MY PRESETS", 11.0f, pal.silkDim, ALIGN_LEFT | ALIGN_MIDDLE, 1.6f);
        beginPath();
        moveTo(hx1 - 2.0f, m.y + 6.0f);
        lineTo(hx1 - 2.0f, m.y + m.h - 6.0f);
        strokeColor(Color(255, 255, 255, 0.118f));
        strokeWidth(1.0f);
        stroke();

        auto item = [&](int col, int row, const char* name, bool selected, int userIdx) {
            const Rect it = menuItemRect(col, row);
            const bool hovered = it.contains(fMouseX, fMouseY);
            if (hovered || selected) {
                beginPath();
                roundedRect(it.x, it.y, it.w, it.h, 3.0f);
                fillColor(hovered ? pal.accent : Color(255, 255, 255, 0.086f));
                fill();
            }
            const Color tc = hovered ? Color(24, 16, 12) : (selected ? pal.accent : Color(236, 228, 212));
            label(it.x + 9.0f, it.y + kMenuItemH * 0.5f - 0.5f, name, 12.5f, tc, ALIGN_LEFT | ALIGN_MIDDLE, 0.5f);
            if (userIdx >= 0 && (hovered || fDeleteArmed == userIdx)) {
                if (fDeleteArmed == userIdx) {
                    beginPath();
                    roundedRect(it.x + it.w - 78.0f, it.y + 1.0f, 76.0f, it.h - 2.0f, 3.0f);
                    fillColor(Color(150, 28, 22));
                    fill();
                    label(it.x + it.w - 40.0f, it.y + it.h * 0.5f, "DELETE? x", 11.0f, Color(255, 236, 228),
                          ALIGN_CENTER | ALIGN_MIDDLE, 1.0f);
                } else {
                    // little cross: delete
                    const float cx = it.x + it.w - 12.0f, cy = it.y + it.h * 0.5f;
                    beginPath();
                    moveTo(cx - 3.5f, cy - 3.5f); lineTo(cx + 3.5f, cy + 3.5f);
                    moveTo(cx + 3.5f, cy - 3.5f); lineTo(cx - 3.5f, cy + 3.5f);
                    strokeColor(fMouseX >= it.x + it.w - 24.0f ? Color(170, 30, 24) : tc);
                    strokeWidth(1.6f);
                    stroke();
                }
            }
        };

        for (uint32_t i = 0; i < f6g15::kNumFactoryPresets && static_cast<int>(i) < kMenuRows; ++i)
            item(0, static_cast<int>(i), f6g15::kFactoryPresets[i].name, static_cast<int>(i) == fCurrentPreset, -1);

        if (fUser.empty()) {
            const Rect it = menuItemRect(1, 0);
            label(it.x + 9.0f, it.y + kMenuItemH * 0.5f, "none yet - press SAVE", 12.0f, pal.silkDim,
                  ALIGN_LEFT | ALIGN_MIDDLE, 0.5f);
        }
        const int nf = static_cast<int>(f6g15::kNumFactoryPresets);
        for (int r = 0; r < kMenuRows; ++r) {
            const int j = r + fUserScroll;
            if (j >= static_cast<int>(fUser.size()))
                break;
            item(1, r, fUser[static_cast<size_t>(j)].name.c_str(), nf + j == fCurrentPreset, j);
        }
        // scroll hints
        if (fUserScroll > 0)
            label(m.x + m.w - 14.0f, m.y + kMenuHeadH * 0.5f + 2.0f, "^", 12.0f, pal.accent);
        if (fUserScroll + kMenuRows < static_cast<int>(fUser.size()))
            label(m.x + m.w - 14.0f, m.y + m.h - 6.0f, "v", 12.0f, pal.accent);
    }

    void drawSaveDialog(const ThemePalette& pal) {
        // dim everything behind the dialog
        beginPath();
        rect(0.0f, 0.0f, kBaseW, fExpanded ? kExpandedH : kCompactH);
        fillColor(Color(0, 0, 0, 0.471f));
        fill();

        const Rect d = saveDialogRect();
        beginPath();
        roundedRect(d.x + 3.0f, d.y + 6.0f, d.w, d.h, 7.0f);
        fillColor(Color(0, 0, 0, 0.627f));
        fill();
        beginPath();
        roundedRect(d.x, d.y, d.w, d.h, 7.0f);
        fillColor(Color(22, 20, 18, 0.988f));
        fill();
        strokeColor(pal.accent);
        strokeWidth(1.2f);
        stroke();

        label(d.x + 18.0f, d.y + 22.0f, "SAVE PRESET", 13.0f, pal.accent, ALIGN_LEFT | ALIGN_MIDDLE, 1.8f);

        const Rect f { d.x + 16.0f, d.y + 40.0f, d.w - 32.0f, 30.0f };
        beginPath();
        roundedRect(f.x, f.y, f.w, f.h, 4.0f);
        fillColor(Color(6, 6, 6));
        fill();
        strokeColor(Color(pal.accent.red, pal.accent.green, pal.accent.blue, 0.8f));
        strokeWidth(1.0f);
        stroke();
        if (fSaveFresh && !fSaveName.empty()) {
            // suggested name shows as selected text: typing replaces it
            fontSize(15.0f);
            fontFaceId(fFont);
            DGL_NAMESPACE::Rectangle<float> b;
            textBounds(0.0f, 0.0f, fSaveName.c_str(), nullptr, b);
            beginPath();
            rect(f.x + 9.0f, f.y + 6.0f, b.getWidth() + 2.0f, f.h - 12.0f);
            fillColor(Color(pal.accent.red, pal.accent.green, pal.accent.blue, 0.35f));
            fill();
        }
        label(f.x + 10.0f, f.y + f.h * 0.5f + 0.5f, fSaveName.c_str(), 15.0f, Color(244, 230, 200),
              ALIGN_LEFT | ALIGN_MIDDLE, 0.4f);
        if (!fSaveFresh) {
            fontSize(15.0f);
            fontFaceId(fFont);
            textLetterSpacing(0.4f);
            DGL_NAMESPACE::Rectangle<float> b;
            const float adv = fSaveName.empty() ? 0.0f
                                                : textBounds(0.0f, 0.0f, fSaveName.c_str(), nullptr, b);
            beginPath();
            rect(f.x + 11.0f + adv, f.y + 7.0f, 1.5f, f.h - 14.0f);
            fillColor(pal.accent);
            fill();
        }

        const std::string clean = v63presets::sanitizeName(fSaveName);
        const char* hint = fSaveError ? "Could not write the preset file."
                         : clean.empty() ? "Type a name."
                         : (findPreset(clean) >= static_cast<int>(f6g15::kNumFactoryPresets)
                                ? "A preset with this name exists: SAVE replaces it."
                                : "Enter = save, Esc = cancel");
        label(d.x + 18.0f, d.y + 86.0f, hint, 11.5f, fSaveError ? Color(230, 90, 70) : pal.silkDim,
              ALIGN_LEFT | ALIGN_MIDDLE, 0.4f);

        drawButton(pal, saveDialogButton(d, false), "CANCEL", false);
        drawButton(pal, saveDialogButton(d, true), "SAVE", true);
    }

    // -------------------------------------------------------------------------
    // State
    // -------------------------------------------------------------------------
    float fParams[kParamCount];
    std::array<KnobDef, 10> fKnobs;

    NanoImage fImgCab[kThemeCount][2];
    NanoImage fImgStrip[kThemeCount];
    NanoImage fImgStudio;
    NanoImage fImgKnob[kThemeCount];

    Rect fRectCutOff, fRectPower, fRectJewel;
    Rect fRectPresetPrev, fRectPresetDrop, fRectPresetNext, fRectPresetSave, fRectPresetReset;
    Rect fRectThemeBlonde, fRectThemeBrown, fRectDrawerToggle;
    Rect fRectInMeter, fRectOutMeter;
    Rect fRectTankBtns[4];
    Rect fRectTubeBtns[2];
    Rect fRectVoiceBtns[3];
    Rect fRectKickBtn, fRectSpringWindow;
    Rect fRectHelp;
    Rect fTipRect[v63help::kTipCount];

    int fFont = -1;
    int fFontFallback = -1;
    int fThemeOverride = -1;

    float fUiScale = 1.0f;
    float fDrawScale = 1.0f;
    float fDrawOffX = 0.0f;
    float fDrawOffY = 0.0f;

    bool fExpanded = false;
    bool fPresetMenuOpen = false;
    int fCurrentPreset = 0;
    std::vector<v63presets::UserPreset> fUser;
    int fUserScroll = 0;
    int fDeleteArmed = -1;
    bool fSaveOpen = false;
    std::string fStoredName = f6g15::kFactoryPresets[0].name; // as saved with the project
    bool fResolvePreset = false;

    // help
    v63presets::Settings fSettings;
    bool fGerman = false;
    bool fHelpOpen = false;
    int fHelpTab = 0;
    int fTipId = -1;
    bool fTipVisible = false;
    bool fTipDone = false;
    std::chrono::steady_clock::time_point fTipSince = std::chrono::steady_clock::now();
    bool fSaveFresh = false;
    bool fSaveError = false;
    std::string fSaveName;

    int fDraggingKnob = -1;
    int fHoveredKnob = -1;
    int fLastClickedKnob = -1;
    bool fHoveringSprings = false;
    float fDragStartY = 0.0f;
    float fDragStartVal = 0.0f;
    float fMouseX = 0.0f, fMouseY = 0.0f;

    // Live meters & physics animation
    float fTargetInL = 0.0f, fTargetInR = 0.0f, fTargetOutL = 0.0f, fTargetOutR = 0.0f;
    float fMeterInL = 0.0f, fMeterInR = 0.0f, fMeterOutL = 0.0f, fMeterOutR = 0.0f;
    float fPeakInL = 0.0f, fPeakInR = 0.0f, fPeakOutL = 0.0f, fPeakOutR = 0.0f;
    float fHoldInL = 0.0f, fHoldInR = 0.0f, fHoldOutL = 0.0f, fHoldOutR = 0.0f;
    float fSpringEnergy = 0.0f;
    float fKickAnim = 0.0f;
    float fAnimPhase = 0.0f;

    const bool fSnapshotMode = std::getenv("V63_UI_SNAPSHOT") != nullptr;
    bool fSnapshotDone = false;
    int fSnapshotFrames = 0;

    std::chrono::steady_clock::time_point fLastIdleTime = std::chrono::steady_clock::now();
    std::chrono::steady_clock::time_point fLastClickTime = std::chrono::steady_clock::now();

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlenderReverb63UI)
};

UI* createUI() {
    return new BlenderReverb63UI();
}

END_NAMESPACE_DISTRHO
