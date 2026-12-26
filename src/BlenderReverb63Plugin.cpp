// Blender Reverb 63 - tube spring reverb plugin
// Copyright (C) 2026 Vintage63 and contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#include "DistrhoPlugin.hpp"
#include "Presets.hpp"
#include "SpringReverbDSP.hpp"

#include <atomic>
#include <cmath>
#include <cstring>

START_NAMESPACE_DISTRHO

class BlenderReverb63Plugin : public Plugin {
public:
    BlenderReverb63Plugin()
        : Plugin(kParamCount, f6g15::kNumFactoryPresets, 1)
    {
        initDefaultValues();
        fEngine.prepare(getSampleRate());
        syncEngineParams();
    }

protected:
    const char* getLabel() const override { return "BlenderReverb63"; }
    const char* getDescription() const override {
        return "Tube spring reverb modelled on the classic 1963 6G15 outboard unit, with 6K6/6V6 driver modeling, dispersive dual-spring physics, and collapsible mod panel.";
    }
    const char* getMaker() const override { return DISTRHO_PLUGIN_BRAND; }
    const char* getHomePage() const override { return "https://vintage63.audio"; }
    const char* getLicense() const override { return "GPL-3.0-or-later"; }
    uint32_t getVersion() const override { return d_version(1, 1, 1); }

    void initAudioPort(bool input, uint32_t index, AudioPort& port) override {
        port.groupId = kPortGroupStereo;
        Plugin::initAudioPort(input, index, port);
    }

    void initParameter(uint32_t index, Parameter& parameter) override {
        parameter.hints = kParameterIsAutomatable;

        switch (index) {
        case kParamInputGain:
            parameter.name = "Input Gain";
            parameter.symbol = "input_gain";
            parameter.unit = "dB";
            parameter.ranges.min = -24.0f;
            parameter.ranges.max = 24.0f;
            parameter.ranges.def = 0.0f;
            break;
        case kParamDwell:
            parameter.name = "Dwell";
            parameter.symbol = "dwell";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 10.0f;
            parameter.ranges.def = 5.5f;
            break;
        case kParamMixer:
            parameter.name = "Mixer";
            parameter.symbol = "mixer";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 10.0f;
            parameter.ranges.def = 4.5f;
            break;
        case kParamTone:
            parameter.name = "Tone";
            parameter.symbol = "tone";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 10.0f;
            parameter.ranges.def = 6.0f;
            break;
        case kParamOutputGain:
            parameter.name = "Output Gain";
            parameter.symbol = "output_gain";
            parameter.unit = "dB";
            parameter.ranges.min = -24.0f;
            parameter.ranges.max = 24.0f;
            parameter.ranges.def = 0.0f;
            break;
        case kParamPower:
            parameter.hints = kParameterIsAutomatable | kParameterIsBoolean;
            parameter.name = "Power";
            parameter.symbol = "power";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.0f;
            parameter.ranges.def = 1.0f;
            break;
        case kParamCutOff:
            parameter.hints = kParameterIsAutomatable | kParameterIsBoolean;
            parameter.name = "Cut-Off";
            parameter.symbol = "cut_off";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.0f;
            parameter.ranges.def = 0.0f;
            break;
        case kParamDecay:
            parameter.name = "Decay";
            parameter.symbol = "decay";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 10.0f;
            parameter.ranges.def = 5.5f;
            break;
        case kParamTension:
            parameter.name = "Tension";
            parameter.symbol = "tension";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 10.0f;
            parameter.ranges.def = 5.0f;
            break;
        case kParamTankLength:
            parameter.hints = kParameterIsAutomatable | kParameterIsInteger;
            parameter.name = "Tank Type";
            parameter.symbol = "tank_type";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 3.0f;
            parameter.ranges.def = 0.0f;
            parameter.enumValues.count = 4;
            parameter.enumValues.restrictedMode = true;
            {
                auto* values = new ParameterEnumerationValue[4];
                values[0] = { 0.0f, "6G15" };
                values[1] = { 1.0f, "Short" };
                values[2] = { 2.0f, "Long" };
                values[3] = { 3.0f, "Tubby" };
                parameter.enumValues.values = values;
            }
            break;
        case kParamSpread:
            parameter.name = "Stereo Spread";
            parameter.symbol = "spread";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 10.0f;
            parameter.ranges.def = f6g15::kFactoryPresets[0].spread;
            break;
        case kParamBloom:
            parameter.name = "Bloom";
            parameter.symbol = "bloom";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 10.0f;
            parameter.ranges.def = f6g15::kFactoryPresets[0].bloom;
            break;
        case kParamDrip:
            parameter.name = "Drip";
            parameter.symbol = "drip";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 10.0f;
            parameter.ranges.def = 6.0f;
            break;
        case kParamTubeType:
            parameter.hints = kParameterIsAutomatable | kParameterIsInteger;
            parameter.name = "Driver Tube";
            parameter.symbol = "tube_type";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.0f;
            parameter.ranges.def = 0.0f;
            parameter.enumValues.count = 2;
            parameter.enumValues.restrictedMode = true;
            {
                auto* values = new ParameterEnumerationValue[2];
                values[0] = { 0.0f, "6K6" };
                values[1] = { 1.0f, "6V6" };
                parameter.enumValues.values = values;
            }
            break;
        case kParamVoicing:
            parameter.hints = kParameterIsAutomatable | kParameterIsInteger;
            parameter.name = "Voicing";
            parameter.symbol = "voicing";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 2.0f;
            parameter.ranges.def = 1.0f;
            parameter.enumValues.count = 3;
            parameter.enumValues.restrictedMode = true;
            {
                auto* values = new ParameterEnumerationValue[3];
                values[0] = { 0.0f, "Thin" };
                values[1] = { 1.0f, "Stock" };
                values[2] = { 2.0f, "Fat" };
                parameter.enumValues.values = values;
            }
            break;
        case kParamKick:
            parameter.hints = kParameterIsAutomatable | kParameterIsBoolean | kParameterIsTrigger;
            parameter.name = "Kick Tank";
            parameter.symbol = "kick_tank";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.0f;
            parameter.ranges.def = 0.0f;
            break;
        case kParamTheme:
            parameter.hints = kParameterIsInteger;
            parameter.name = "UI Theme";
            parameter.symbol = "ui_theme";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.0f;
            parameter.ranges.def = 0.0f;
            parameter.enumValues.count = 2;
            parameter.enumValues.restrictedMode = true;
            {
                auto* values = new ParameterEnumerationValue[2];
                values[0] = { 0.0f, "63 Blonde" };
                values[1] = { 1.0f, "63 Brown" };
                parameter.enumValues.values = values;
            }
            break;
        case kParamMeterInL:
            parameter.hints = kParameterIsOutput;
            parameter.name = "Input Meter L";
            parameter.symbol = "meter_in_l";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.5f;
            parameter.ranges.def = 0.0f;
            break;
        case kParamMeterInR:
            parameter.hints = kParameterIsOutput;
            parameter.name = "Input Meter R";
            parameter.symbol = "meter_in_r";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.5f;
            parameter.ranges.def = 0.0f;
            break;
        case kParamMeterOutL:
            parameter.hints = kParameterIsOutput;
            parameter.name = "Output Meter L";
            parameter.symbol = "meter_out_l";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.5f;
            parameter.ranges.def = 0.0f;
            break;
        case kParamMeterOutR:
            parameter.hints = kParameterIsOutput;
            parameter.name = "Output Meter R";
            parameter.symbol = "meter_out_r";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.5f;
            parameter.ranges.def = 0.0f;
            break;
        case kParamSpringEnergy:
            parameter.hints = kParameterIsOutput;
            parameter.name = "Spring Energy";
            parameter.symbol = "spring_energy";
            parameter.ranges.min = 0.0f;
            parameter.ranges.max = 1.0f;
            parameter.ranges.def = 0.0f;
            break;
        }
    }

    void initProgramName(uint32_t index, String& programName) override {
        if (index < f6g15::kNumFactoryPresets) {
            programName = f6g15::kFactoryPresets[index].name;
        }
    }

    void loadProgram(uint32_t index) override {
        if (index >= f6g15::kNumFactoryPresets)
            return;

        const auto& p = f6g15::kFactoryPresets[index];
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
        syncEngineParams();
    }

    // "preset": name of the selected preset, stored with the project so the UI shows it again
    void initState(uint32_t index, State& state) override {
        if (index != 0)
            return;
        state.key = "preset";
        state.label = "Preset";
        state.defaultValue = f6g15::kFactoryPresets[0].name;
    }

    void setState(const char* key, const char*) override {
        if (std::strcmp(key, "kick") == 0) {
            fKickPending.store(true, std::memory_order_release);
        } else if (std::strcmp(key, "reset_meters") == 0) {
            fResetMeters.store(true, std::memory_order_release);
        }
    }

    float getParameterValue(uint32_t index) const override {
        if (index >= kParamCount)
            return 0.0f;
        return fParams[index];
    }

    void setParameterValue(uint32_t index, float value) override {
        if (index >= kParamMeterInL || !std::isfinite(value))
            return;

        if (index == kParamKick) {
            if (value >= 0.5f && fParams[kParamKick] < 0.5f) {
                fKickPending.store(true, std::memory_order_release);
            }
            fParams[kParamKick] = value;
            return;
        }

        fParams[index] = value;
        syncEngineParams();
    }

    void activate() override {
        fEngine.reset();
    }

    void sampleRateChanged(double newSampleRate) override {
        fEngine.prepare(newSampleRate);
        syncEngineParams();
    }

    void run(const float** inputs, float** outputs, uint32_t frames) override {
        if (fKickPending.exchange(false, std::memory_order_acq_rel)) {
            fEngine.triggerKick();
        }

        float pInL = 0.0f, pInR = 0.0f, pOutL = 0.0f, pOutR = 0.0f, energy = 0.0f;
        fEngine.processBlock(inputs[0], inputs[1], outputs[0], outputs[1], frames,
                             pInL, pInR, pOutL, pOutR, energy);

        pInL = f6g15::clampf(pInL, 0.0f, 1.5f);
        pInR = f6g15::clampf(pInR, 0.0f, 1.5f);
        pOutL = f6g15::clampf(pOutL, 0.0f, 1.5f);
        pOutR = f6g15::clampf(pOutR, 0.0f, 1.5f);

        if (fResetMeters.exchange(false, std::memory_order_acq_rel)) {
            fParams[kParamMeterInL]  = pInL;
            fParams[kParamMeterInR]  = pInR;
            fParams[kParamMeterOutL] = pOutL;
            fParams[kParamMeterOutR] = pOutR;
        } else {
            fParams[kParamMeterInL]  = std::max(fParams[kParamMeterInL], pInL);
            fParams[kParamMeterInR]  = std::max(fParams[kParamMeterInR], pInR);
            fParams[kParamMeterOutL] = std::max(fParams[kParamMeterOutL], pOutL);
            fParams[kParamMeterOutR] = std::max(fParams[kParamMeterOutR], pOutR);
        }
        fParams[kParamSpringEnergy] = energy;
    }

private:
    void initDefaultValues() noexcept {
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
        fParams[kParamSpread]     = f6g15::kFactoryPresets[0].spread; // same as the preset shown first
        fParams[kParamBloom]      = f6g15::kFactoryPresets[0].bloom;
        fParams[kParamDrip]       = 6.0f;
        fParams[kParamTubeType]   = static_cast<float>(kTube6K6);
        fParams[kParamVoicing]    = static_cast<float>(kVoicingStock);
        fParams[kParamKick]       = 0.0f;
        fParams[kParamTheme]      = static_cast<float>(kThemeBlonde);
    }

    void syncEngineParams() noexcept {
        f6g15::Reverb6G15Engine::Params ep;
        ep.inputGainDb  = fParams[kParamInputGain];
        ep.dwell        = fParams[kParamDwell];
        ep.mixer        = fParams[kParamMixer];
        ep.tone         = fParams[kParamTone];
        ep.outputGainDb = fParams[kParamOutputGain];
        ep.power        = fParams[kParamPower];
        ep.cutOff       = fParams[kParamCutOff];

        ep.decay        = fParams[kParamDecay];
        ep.tension      = fParams[kParamTension];
        ep.tankLength   = static_cast<int>(std::round(fParams[kParamTankLength]));
        ep.spread       = fParams[kParamSpread];
        ep.bloom        = fParams[kParamBloom];
        ep.drip         = fParams[kParamDrip];
        ep.tubeType     = static_cast<int>(std::round(fParams[kParamTubeType]));
        ep.voicing      = static_cast<int>(std::round(fParams[kParamVoicing]));
        fEngine.setParams(ep);
    }

    f6g15::Reverb6G15Engine fEngine;
    float fParams[kParamCount];
    std::atomic<bool> fKickPending { false };
    std::atomic<bool> fResetMeters { true };

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BlenderReverb63Plugin)
};

Plugin* createPlugin() {
    return new BlenderReverb63Plugin();
}

END_NAMESPACE_DISTRHO
