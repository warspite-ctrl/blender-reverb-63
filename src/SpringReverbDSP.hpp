// Blender Reverb 63 - tube spring reverb plugin
// Copyright (C) 2026 Vintage63 and contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#ifndef SPRING_REVERB_DSP_HPP_INCLUDED
#define SPRING_REVERB_DSP_HPP_INCLUDED

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "DistrhoPluginInfo.h"

namespace f6g15 {

static constexpr float kPi = 3.14159265358979323846f;
static constexpr float kTwoPi = 6.28318530717958647692f;

inline float flushDenormal(float x) noexcept {
    return (std::fabs(x) < 1.0e-20f) ? 0.0f : x;
}

inline float clampf(float x, float lo, float hi) noexcept {
    return x < lo ? lo : (x > hi ? hi : x);
}

// A broken sample from the plugin in front (not a number, or absurdly loud) must never get into the springs:
// they would keep it for ever and the reverb would stay silent until it is loaded again.
inline float safeInput(float x) noexcept {
    return std::isfinite(x) ? clampf(x, -64.0f, 64.0f) : 0.0f;
}

inline float dbToGain(float dB) noexcept {
    return std::pow(10.0f, dB * 0.05f);
}

// Fast smooth tanh approximation with exact asymptotes and smooth derivatives
inline float fastTanh(float x) noexcept {
    x = clampf(x, -6.0f, 6.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// -----------------------------------------------------------------------------
// Parameter Smoother
// -----------------------------------------------------------------------------
struct OnePoleSmooth {
    float current = 0.0f;
    float target = 0.0f;
    float coeff = 0.01f;

    void init(float sampleRate, float timeMs, float initialValue) noexcept {
        current = initialValue;
        target = initialValue;
        setTime(sampleRate, timeMs);
    }

    void setTime(float sampleRate, float timeMs) noexcept {
        const float samples = std::max(1.0f, sampleRate * (timeMs * 0.001f));
        coeff = 1.0f - std::exp(-1.0f / samples);
    }

    void setTarget(float v) noexcept { target = v; }
    void snap(float v) noexcept { current = target = v; }

    float next() noexcept {
        current += coeff * (target - current);
        return current;
    }
};

// -----------------------------------------------------------------------------
// Direct-Form II Transposed Biquad Filter
// -----------------------------------------------------------------------------
struct Biquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void reset() noexcept { z1 = z2 = 0.0f; }

    float process(float x) noexcept {
        const float y = b0 * x + z1;
        z1 = flushDenormal(b1 * x - a1 * y + z2);
        z2 = flushDenormal(b2 * x - a2 * y);
        return y;
    }

    void setLowpass(float sr, float freq, float q = 0.7071f) noexcept {
        freq = clampf(freq, 20.0f, sr * 0.45f);
        const float w0 = kTwoPi * freq / sr;
        const float cs = std::cos(w0);
        const float sn = std::sin(w0);
        const float alpha = sn / (2.0f * std::max(0.1f, q));
        const float invA0 = 1.0f / (1.0f + alpha);
        b0 = ((1.0f - cs) * 0.5f) * invA0;
        b1 = (1.0f - cs) * invA0;
        b2 = b0;
        a1 = (-2.0f * cs) * invA0;
        a2 = (1.0f - alpha) * invA0;
    }

    void setHighpass(float sr, float freq, float q = 0.7071f) noexcept {
        freq = clampf(freq, 15.0f, sr * 0.45f);
        const float w0 = kTwoPi * freq / sr;
        const float cs = std::cos(w0);
        const float sn = std::sin(w0);
        const float alpha = sn / (2.0f * std::max(0.1f, q));
        const float invA0 = 1.0f / (1.0f + alpha);
        b0 = ((1.0f + cs) * 0.5f) * invA0;
        b1 = -(1.0f + cs) * invA0;
        b2 = b0;
        a1 = (-2.0f * cs) * invA0;
        a2 = (1.0f - alpha) * invA0;
    }

    void setPeak(float sr, float freq, float q, float gainDb) noexcept {
        freq = clampf(freq, 20.0f, sr * 0.45f);
        const float A = std::pow(10.0f, gainDb * 0.025f);
        const float w0 = kTwoPi * freq / sr;
        const float cs = std::cos(w0);
        const float sn = std::sin(w0);
        const float alpha = sn / (2.0f * std::max(0.1f, q));
        const float invA0 = 1.0f / (1.0f + alpha / A);
        b0 = (1.0f + alpha * A) * invA0;
        b1 = (-2.0f * cs) * invA0;
        b2 = (1.0f - alpha * A) * invA0;
        a1 = b1;
        a2 = (1.0f - alpha / A) * invA0;
    }

    void setHighShelf(float sr, float freq, float gainDb, float slope = 0.7071f) noexcept {
        freq = clampf(freq, 40.0f, sr * 0.45f);
        const float A = std::pow(10.0f, gainDb * 0.025f);
        const float w0 = kTwoPi * freq / sr;
        const float cs = std::cos(w0);
        const float sn = std::sin(w0);
        const float beta = std::sqrt(A) / std::max(0.1f, slope);
        const float a0 = (A + 1.0f) - (A - 1.0f) * cs + beta * sn;
        const float invA0 = 1.0f / a0;
        b0 = A * ((A + 1.0f) + (A - 1.0f) * cs + beta * sn) * invA0;
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cs) * invA0;
        b2 = A * ((A + 1.0f) + (A - 1.0f) * cs - beta * sn) * invA0;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cs) * invA0;
        a2 = ((A + 1.0f) - (A - 1.0f) * cs - beta * sn) * invA0;
    }

    void setLowShelf(float sr, float freq, float gainDb, float slope = 0.7071f) noexcept {
        freq = clampf(freq, 20.0f, sr * 0.45f);
        const float A = std::pow(10.0f, gainDb * 0.025f);
        const float w0 = kTwoPi * freq / sr;
        const float cs = std::cos(w0);
        const float sn = std::sin(w0);
        const float beta = std::sqrt(A) / std::max(0.1f, slope);
        const float a0 = (A + 1.0f) + (A - 1.0f) * cs + beta * sn;
        const float invA0 = 1.0f / a0;
        b0 = A * ((A + 1.0f) - (A - 1.0f) * cs + beta * sn) * invA0;
        b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cs) * invA0;
        b2 = A * ((A + 1.0f) - (A - 1.0f) * cs - beta * sn) * invA0;
        a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cs) * invA0;
        a2 = ((A + 1.0f) + (A - 1.0f) * cs - beta * sn) * invA0;
    }

    // 2nd-order unity-gain dispersive allpass filter with pole radius r and angle theta
    void setDispersiveAllpass(float sr, float freq, float radius) noexcept {
        freq = clampf(freq, 80.0f, sr * 0.44f);
        radius = clampf(radius, 0.1f, 0.94f);
        const float theta = kTwoPi * freq / sr;
        const float r2 = radius * radius;
        const float twoRCos = -2.0f * radius * std::cos(theta);
        b0 = r2;
        b1 = twoRCos;
        b2 = 1.0f;
        a1 = twoRCos;
        a2 = r2;
    }
};

// -----------------------------------------------------------------------------
// Stretched First-Order Allpass (Parker 2011 Spring Dispersion Element)
// H(z) = (a + z^-K) / (1 + a * z^-K), with a > 0 peaking group delay at f_s / (2K)
// -----------------------------------------------------------------------------
struct StretchedAllpass {
    static constexpr int kMaxK = 32;
    float buf[kMaxK] = {};
    int idx = 0;
    int K = 6;

    void reset() noexcept {
        std::fill(std::begin(buf), std::end(buf), 0.0f);
        idx = 0;
    }

    void setDelay(int k) noexcept {
        K = std::max(1, std::min(k, kMaxK - 1));
    }

    inline float process(float x, float a) noexcept {
        int readIdx = idx - K;
        if (readIdx < 0) readIdx += kMaxK;
        const float delayed = buf[readIdx];
        const float v = flushDenormal(x - a * delayed);
        buf[idx] = v;
        if (++idx >= kMaxK) idx = 0;
        return delayed + a * v;
    }
};

// -----------------------------------------------------------------------------
// Fractional Linear-Interpolated Delay Line
// -----------------------------------------------------------------------------
struct DelayLine {
    std::vector<float> buf;
    uint32_t mask = 0;
    uint32_t writeIdx = 0;

    void prepare(uint32_t maxSamples) {
        uint32_t size = 64;
        while (size < maxSamples + 8) size <<= 1;
        buf.assign(size, 0.0f);
        mask = size - 1;
        writeIdx = 0;
    }

    void reset() noexcept {
        std::fill(buf.begin(), buf.end(), 0.0f);
        writeIdx = 0;
    }

    inline void push(float x) noexcept {
        buf[writeIdx] = flushDenormal(x);
        writeIdx = (writeIdx + 1) & mask;
    }

    inline float read(float delaySamples) const noexcept {
        delaySamples = clampf(delaySamples, 1.0f, static_cast<float>(mask - 2));
        const uint32_t dInt = static_cast<uint32_t>(delaySamples);
        const float frac = delaySamples - static_cast<float>(dInt);
        const uint32_t i0 = (writeIdx - dInt) & mask;
        const uint32_t i1 = (writeIdx - dInt - 1) & mask;
        return buf[i0] + frac * (buf[i1] - buf[i0]);
    }
};

// -----------------------------------------------------------------------------
// Single Helical Spring Transmission Line (Dispersion + Loop Damping + High Mode)
// -----------------------------------------------------------------------------
struct HelicalSpringLine {
    static constexpr int kNumStretched = 16;
    static constexpr int kNumBiquadAP = 8;

    DelayLine mainDelay;
    DelayLine highModeDelay;
    std::array<StretchedAllpass, kNumStretched> stretchedAP;
    std::array<Biquad, kNumBiquadAP> chirpAP;
    Biquad loopLP;
    Biquad loopHP;
    Biquad highModeHP;
    Biquad highModeLP;

    float lastOutput = 0.0f;
    float lastHighOut = 0.0f;
    float baseDelayMs = 35.0f;
    float sr = 48000.0f;
    float stretchedCoeff = 0.62f;

    void prepare(float sampleRate, float maxDelayMs = 120.0f) {
        sr = sampleRate;
        mainDelay.prepare(static_cast<uint32_t>(sampleRate * (maxDelayMs * 0.001f)) + 64);
        highModeDelay.prepare(static_cast<uint32_t>(sampleRate * 0.055f) + 64);
        reset();
    }

    void reset() noexcept {
        mainDelay.reset();
        highModeDelay.reset();
        for (auto& ap : stretchedAP) ap.reset();
        for (auto& bq : chirpAP) bq.reset();
        loopLP.reset();
        loopHP.reset();
        highModeHP.reset();
        highModeLP.reset();
        lastOutput = 0.0f;
        lastHighOut = 0.0f;
    }

    void updateTuning(float delayMs, float fcHz, float dampingHz, float hpHz, float dispAmount) noexcept {
        baseDelayMs = delayMs;
        // Stretched allpass K matches fc = sr / (2 * K)
        const int K = std::max(2, std::min(28, static_cast<int>(std::round(sr / (2.0f * clampf(fcHz, 1200.0f, 6500.0f))))));
        for (int i = 0; i < kNumStretched; ++i) {
            // Slight stagger in K across the chain broadens the dispersion chirp naturally
            const int kShift = (i % 5 == 0 && K > 2) ? (K - 1) : ((i % 7 == 0 && K < 27) ? (K + 1) : K);
            stretchedAP[i].setDelay(kShift);
        }
        stretchedCoeff = clampf(dispAmount, 0.42f, 0.76f);

        // Staggered 2nd-order allpasses sculpt the characteristic curved group-delay chirp near fc
        for (int i = 0; i < kNumBiquadAP; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kNumBiquadAP - 1);
            const float f = fcHz * (0.52f + 0.50f * t);
            const float r = 0.72f + 0.13f * t;
            chirpAP[i].setDispersiveAllpass(sr, f, r);
        }

        loopLP.setLowpass(sr, dampingHz, 0.68f);
        loopHP.setHighpass(sr, hpHz, 0.707f);
        highModeHP.setHighpass(sr, fcHz * 0.92f, 0.8f);
        highModeLP.setLowpass(sr, std::min(sr * 0.42f, fcHz * 2.4f), 0.707f);
    }

    inline float processSample(float input, float crossIn, float feedbackGain, float delayModMs, float highMix) noexcept {
        // Combine external excitation + feedback + mechanical cross-coupling from twin spring
        float loopIn = input + feedbackGain * lastOutput + crossIn;

        // Subtle mechanical coil saturation keeps extreme Dwell / Kick musical and safe
        loopIn = 1.65f * fastTanh(loopIn * 0.606f);

        // Main dispersive spring path
        const float targetDelaySamples = std::max(8.0f, (baseDelayMs + delayModMs) * 0.001f * sr);
        mainDelay.push(loopIn);
        float y = mainDelay.read(targetDelaySamples);

        // Stretched allpass cascade -> primary low-to-fc chirp dispersion
        const float a = stretchedCoeff;
        for (int i = 0; i < kNumStretched; ++i) {
            y = stretchedAP[i].process(y, a);
        }
        // Biquad resonant allpass cascade -> fine tension-tracked transition chirp
        for (int i = 0; i < kNumBiquadAP; ++i) {
            y = chirpAP[i].process(y);
        }

        // Loop frequency damping (magnetic + mechanical energy loss)
        y = loopLP.process(y);
        y = loopHP.process(y);
        lastOutput = flushDenormal(y);

        // Parallel faster high-frequency longitudinal ripple mode (above fc)
        float hiIn = highModeHP.process(input + 0.45f * lastHighOut * feedbackGain);
        highModeDelay.push(hiIn);
        float hiOut = highModeDelay.read(targetDelaySamples * 0.53f);
        hiOut = highModeLP.process(hiOut);
        lastHighOut = flushDenormal(hiOut);

        return lastOutput + highMix * lastHighOut;
    }
};

// -----------------------------------------------------------------------------
// 6K6GT / 6V6GT Single-Ended Tube Driver + Reverb Transformer (2x Oversampled)
// -----------------------------------------------------------------------------
struct TubeDriverStage {
    Biquad aaPreLP;
    Biquad aaPostLP;
    Biquad preHP;
    Biquad brightPeak;
    Biquad transLP;
    Biquad transPresence;

    float sr = 48000.0f;
    float sagEnv = 0.0f;
    float prevIn = 0.0f;
    float dcX = 0.0f, dcY = 0.0f;

    void prepare(float sampleRate) {
        sr = sampleRate;
        const float osSr = sampleRate * 2.0f;
        aaPreLP.setLowpass(osSr, std::min(19500.0f, sampleRate * 0.44f), 0.7071f);
        aaPostLP.setLowpass(osSr, std::min(19000.0f, sampleRate * 0.43f), 0.7071f);
        updateTubeVoicing(kTube6K6, kVoicingStock);
        reset();
    }

    void reset() noexcept {
        aaPreLP.reset();
        aaPostLP.reset();
        preHP.reset();
        brightPeak.reset();
        transLP.reset();
        transPresence.reset();
        sagEnv = 0.0f;
        prevIn = 0.0f;
        dcX = dcY = 0.0f;
    }

    void updateTubeVoicing(int tubeType, int voicing) noexcept {
        float hpFreq = (tubeType == kTube6K6) ? 92.0f : 65.0f;
        float brightGain = (tubeType == kTube6K6) ? 3.2f : 1.8f;
        float transCut = (tubeType == kTube6K6) ? 6800.0f : 5800.0f;
        float presenceFreq = (tubeType == kTube6K6) ? 3100.0f : 2300.0f;
        float presenceGain = (tubeType == kTube6K6) ? 2.4f : 1.5f;

        if (voicing == kVoicingThin) {
            hpFreq *= 1.85f;
            brightGain += 2.0f;
        } else if (voicing == kVoicingFat) {
            hpFreq *= 0.62f;
            brightGain -= 1.0f;
            transCut *= 0.86f;
        }

        preHP.setHighpass(sr, hpFreq, 0.707f);
        brightPeak.setPeak(sr, 2800.0f, 0.9f, brightGain);
        transPresence.setPeak(sr, presenceFreq, 1.1f, presenceGain);
        transLP.setLowpass(sr, transCut, 0.72f);
    }

    inline float shapeTubeSample(float x, float drive, bool is6V6) noexcept {
        // Dynamic cathode-bias sag shifts operating point slightly on loud transients
        const float absX = std::fabs(x * drive);
        const float atk = is6V6 ? 0.008f : 0.012f;
        const float rel = is6V6 ? 0.00035f : 0.00055f;
        sagEnv += (absX > sagEnv ? atk : rel) * (absX - sagEnv);
        sagEnv = clampf(sagEnv, 0.0f, 3.0f);

        const float sagBias = is6V6 ? (0.14f * sagEnv) : (0.19f * sagEnv);
        const float headroom = is6V6 ? 1.28f : 1.0f;
        const float u = (x * drive) / (headroom + 0.22f * sagEnv);

        // Asymmetric pentode transfer: positive peaks hit grid conduction sooner, negative peaks round smoothly
        float y = 0.0f;
        if (u >= 0.0f) {
            y = fastTanh((u + sagBias) * (is6V6 ? 1.05f : 1.22f)) - fastTanh(sagBias * (is6V6 ? 1.05f : 1.22f));
        } else {
            y = 1.12f * fastTanh((u + sagBias * 0.5f) * (is6V6 ? 0.88f : 0.95f)) - 1.12f * fastTanh(sagBias * 0.5f * (is6V6 ? 0.88f : 0.95f));
        }

        // Subtle reverb-transformer core soft saturation
        y = 0.88f * y + 0.12f * fastTanh(y * 1.8f);
        return y;
    }

    inline float processSample(float x, float drive, bool is6V6) noexcept {
        // 12AT7 input coupling + 500pF bright pre-emphasis
        float pre = preHP.process(x);
        pre = brightPeak.process(pre);

        // 2x linear upsample -> anti-alias -> tube shaper -> anti-alias -> downsample
        const float mid = 0.5f * (prevIn + pre);
        prevIn = pre;

        float os0 = aaPreLP.process(mid);
        os0 = shapeTubeSample(os0, drive, is6V6);
        os0 = aaPostLP.process(os0);

        float os1 = aaPreLP.process(pre);
        os1 = shapeTubeSample(os1, drive, is6V6);
        os1 = aaPostLP.process(os1);

        // DC blocker (removes slight asymmetric bias offset)
        const float dc = os1 - dcX + 0.997f * dcY;
        dcX = os1;
        dcY = flushDenormal(dc);

        // Reverb transformer frequency contour
        float out = transPresence.process(dc);
        out = transLP.process(out);
        return out;
    }
};

// -----------------------------------------------------------------------------
// Transient "Drip" Pre-Disperser (models intense magnetic transducer pick-attack chirp)
// -----------------------------------------------------------------------------
struct DripExciter {
    static constexpr int kStages = 14;
    std::array<Biquad, kStages> ap;
    Biquad bpFilter;
    float fastEnv = 0.0f;
    float slowEnv = 0.0f;
    float fastCoeff = 0.05f;
    float slowCoeff = 0.002f;
    float sr = 48000.0f;

    void prepare(float sampleRate) {
        sr = sampleRate;
        fastCoeff = 1.0f - std::exp(-1.0f / (sampleRate * 0.0018f));
        slowCoeff = 1.0f - std::exp(-1.0f / (sampleRate * 0.028f));
        updateTuning(4000.0f);
        reset();
    }

    void reset() noexcept {
        for (auto& b : ap) b.reset();
        bpFilter.reset();
        fastEnv = slowEnv = 0.0f;
    }

    void updateTuning(float fcHz) noexcept {
        for (int i = 0; i < kStages; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kStages - 1);
            const float f = clampf(fcHz * (0.48f + 0.58f * t), 900.0f, sr * 0.42f);
            ap[i].setDispersiveAllpass(sr, f, 0.80f);
        }
        bpFilter.setPeak(sr, clampf(fcHz * 0.72f, 1200.0f, 4500.0f), 1.3f, 6.0f);
    }

    inline float process(float x, float dripNorm, float& outTransient) noexcept {
        const float mag = std::fabs(x);
        fastEnv += fastCoeff * (mag - fastEnv);
        slowEnv += slowCoeff * (mag - slowEnv);

        // Positive transient delta triggers the signature surf "drip"
        const float transient = clampf((fastEnv - slowEnv) * 4.5f, 0.0f, 1.5f);
        outTransient = transient;

        float chirp = bpFilter.process(x * (0.35f + 1.45f * transient));
        for (int i = 0; i < kStages; ++i) {
            chirp = ap[i].process(chirp);
        }
        return x + (dripNorm * 0.92f) * chirp;
    }
};

// -----------------------------------------------------------------------------
// Physical Tank Kick / Crash Generator
// -----------------------------------------------------------------------------
struct TankKickSynth {
    float sr = 48000.0f;
    float phase1 = 0.0f, phase2 = 0.0f, phase3 = 0.0f;
    float thumpEnv = 0.0f;
    float rattleEnv = 0.0f;
    float burstTimer = 0.0f;
    int remainingImpacts = 0;
    uint32_t rngState = 0x19636A15u;
    Biquad metallicRes;

    void prepare(float sampleRate) {
        sr = sampleRate;
        metallicRes.setPeak(sr, 1850.0f, 3.2f, 9.0f);
        reset();
    }

    void reset() noexcept {
        thumpEnv = 0.0f;
        rattleEnv = 0.0f;
        remainingImpacts = 0;
        burstTimer = 0.0f;
        metallicRes.reset();
    }

    void trigger() noexcept {
        thumpEnv = 1.0f;
        rattleEnv = 1.0f;
        remainingImpacts = 6;
        burstTimer = 0.0f;
        phase1 = 0.0f;
        phase2 = 0.0f;
        phase3 = 0.0f;
    }

    inline float nextWhite() noexcept {
        rngState = rngState * 1664525u + 1013904223u;
        return static_cast<float>(static_cast<int32_t>(rngState)) * 4.65661287e-10f;
    }

    inline float processSample() noexcept {
        if (thumpEnv < 1.0e-5f && rattleEnv < 1.0e-5f && remainingImpacts <= 0)
            return 0.0f;

        // Re-trigger micro spring-chassis collisions over ~170ms
        if (remainingImpacts > 0) {
            burstTimer -= 1.0f / sr;
            if (burstTimer <= 0.0f) {
                rattleEnv = std::max(rattleEnv, 0.35f + 0.55f * (static_cast<float>(remainingImpacts) / 6.0f));
                burstTimer = 0.016f + 0.022f * std::fabs(nextWhite());
                --remainingImpacts;
            }
        }

        // Low cabinet thump
        phase1 += kTwoPi * 78.0f / sr;
        phase2 += kTwoPi * 142.0f / sr;
        phase3 += kTwoPi * (640.0f + 220.0f * thumpEnv) / sr;
        if (phase1 > kTwoPi) phase1 -= kTwoPi;
        if (phase2 > kTwoPi) phase2 -= kTwoPi;
        if (phase3 > kTwoPi) phase3 -= kTwoPi;

        const float thump = (0.65f * std::sin(phase1) + 0.35f * std::sin(phase2)) * thumpEnv;
        const float clang = (0.55f * nextWhite() + 0.45f * std::sin(phase3)) * rattleEnv;
        const float metal = metallicRes.process(clang);

        thumpEnv *= std::exp(-1.0f / (sr * 0.065f));
        rattleEnv *= std::exp(-1.0f / (sr * 0.042f));

        return (0.48f * thump + 0.85f * metal);
    }
};

// -----------------------------------------------------------------------------
// Complete 1963 6G15-style Stereo/Mono Physical Spring Reverb Engine
// -----------------------------------------------------------------------------
class Reverb6G15Engine {
public:
    struct Params {
        float inputGainDb = 0.0f;
        float dwell = 5.5f;
        float mixer = 4.5f;
        float tone = 6.0f;
        float outputGainDb = 0.0f;
        float power = 1.0f;
        float cutOff = 0.0f;

        float decay = 5.5f;
        float tension = 5.0f;
        int tankLength = kTank6G15;
        float spread = 3.5f;
        float bloom = 2.5f;
        float drip = 6.0f;
        int tubeType = kTube6K6;
        int voicing = kVoicingStock;
    };

    void prepare(double sampleRate) {
        sr = static_cast<float>(std::max(22050.0, sampleRate));

        inGainSm.init(sr, 12.0f, 1.0f);
        outGainSm.init(sr, 12.0f, 1.0f);
        dwellSm.init(sr, 18.0f, 0.55f);
        mixerSm.init(sr, 15.0f, 0.45f);
        toneSm.init(sr, 18.0f, 0.60f);
        powerSm.init(sr, 10.0f, 1.0f);
        cutOffSm.init(sr, 8.0f, 1.0f);
        decaySm.init(sr, 25.0f, 0.55f);
        tensionSm.init(sr, 30.0f, 0.50f);
        spreadSm.init(sr, 20.0f, 0.35f);
        bloomSm.init(sr, 25.0f, 0.25f);
        dripSm.init(sr, 20.0f, 0.60f);

        driverL.prepare(sr);
        driverR.prepare(sr);
        dripL.prepare(sr);
        dripR.prepare(sr);

        for (int i = 0; i < 4; ++i) {
            springs[i].prepare(sr, 130.0f);
        }

        bloomDelayL.prepare(static_cast<uint32_t>(sr * 0.060f) + 32);
        bloomDelayR.prepare(static_cast<uint32_t>(sr * 0.060f) + 32);
        bloomDiffAP[0].setDispersiveAllpass(sr, 950.0f, 0.62f);
        bloomDiffAP[1].setDispersiveAllpass(sr, 1850.0f, 0.65f);
        bloomDiffAP[2].setDispersiveAllpass(sr, 980.0f, 0.62f);
        bloomDiffAP[3].setDispersiveAllpass(sr, 1920.0f, 0.65f);

        kickSynth.prepare(sr);

        // Initial filter states
        lastTankLength = -1;
        lastTubeType = -1;
        lastVoicing = -1;
        lastToneVal = -1.0f;
        lastTensionVal = -1.0f;

        reset();
        updateAllFilters(currentParams, true);
    }

    void reset() noexcept {
        driverL.reset();
        driverR.reset();
        dripL.reset();
        dripR.reset();
        for (auto& s : springs) s.reset();
        bloomDelayL.reset();
        bloomDelayR.reset();
        for (auto& b : bloomDiffAP) b.reset();
        wetToneL.reset();
        wetToneR.reset();
        wetPresenceL.reset();
        wetPresenceR.reset();
        dryLoadL.reset();
        dryLoadR.reset();
        voicingFatL.reset();
        voicingFatR.reset();
        kickSynth.reset();
        springEnergy = 0.0f;
        modPhase = 0.0f;

        // Snap smoothers to their current targets on clean transport/activate reset
        inGainSm.snap(inGainSm.target);
        outGainSm.snap(outGainSm.target);
        dwellSm.snap(dwellSm.target);
        mixerSm.snap(mixerSm.target);
        toneSm.snap(toneSm.target);
        powerSm.snap(powerSm.target);
        cutOffSm.snap(cutOffSm.target);
        decaySm.snap(decaySm.target);
        tensionSm.snap(tensionSm.target);
        spreadSm.snap(spreadSm.target);
        bloomSm.snap(bloomSm.target);
        dripSm.snap(dripSm.target);
    }

    void triggerKick() noexcept {
        kickSynth.trigger();
        springEnergy = 1.0f;
    }

    void setParams(const Params& p) noexcept {
        currentParams = p;
        inGainSm.setTarget(dbToGain(clampf(p.inputGainDb, -24.0f, 24.0f)));
        outGainSm.setTarget(dbToGain(clampf(p.outputGainDb, -24.0f, 24.0f)));
        dwellSm.setTarget(clampf(p.dwell * 0.1f, 0.0f, 1.0f));
        mixerSm.setTarget(clampf(p.mixer * 0.1f, 0.0f, 1.0f));
        toneSm.setTarget(clampf(p.tone * 0.1f, 0.0f, 1.0f));
        powerSm.setTarget(p.power >= 0.5f ? 1.0f : 0.0f);
        cutOffSm.setTarget(p.cutOff >= 0.5f ? 0.0f : 1.0f); // 1 = active wet, 0 = cut off!
        decaySm.setTarget(clampf(p.decay * 0.1f, 0.0f, 1.0f));
        tensionSm.setTarget(clampf(p.tension * 0.1f, 0.0f, 1.0f));
        spreadSm.setTarget(clampf(p.spread * 0.1f, 0.0f, 1.0f));
        bloomSm.setTarget(clampf(p.bloom * 0.1f, 0.0f, 1.0f));
        dripSm.setTarget(clampf(p.drip * 0.1f, 0.0f, 1.0f));
    }

    void processBlock(const float* inL, const float* inR, float* outL, float* outR, uint32_t frames,
                      float& peakInL, float& peakInR, float& peakOutL, float& peakOutR, float& outSpringEnergy) noexcept {
        updateAllFilters(currentParams, false);

        const bool is6V6 = (currentParams.tubeType == kTube6V6);
        const bool isFat = (currentParams.voicing == kVoicingFat);
        const float energyDecay = std::exp(-1.0f / (sr * 0.14f));
        const float lfoInc = kTwoPi * 0.65f / sr;

        // Tank-specific nominal RT60 (at Decay = 5.5, matching Accutronics 4AB3C1B ~3.2s!)
        float tankRt60Scale = 1.0f;
        float highModeMix = 0.22f;
        switch (currentParams.tankLength) {
            case kTankShort: tankRt60Scale = 0.56f; highModeMix = 0.25f; break;
            case kTankLong:  tankRt60Scale = 1.42f; highModeMix = 0.19f; break;
            case kTankTubby: tankRt60Scale = 1.12f; highModeMix = 0.13f; break;
            case kTank6G15:
            default:         tankRt60Scale = 1.00f; highModeMix = 0.22f; break;
        }

        const float springDelaySec[4] = {
            springs[0].baseDelayMs * 0.001f + 0.006f,
            springs[1].baseDelayMs * 0.001f + 0.006f,
            springs[2].baseDelayMs * 0.001f + 0.006f,
            springs[3].baseDelayMs * 0.001f + 0.006f
        };

        float pInL = 0.0f, pInR = 0.0f;
        float pOutL = 0.0f, pOutR = 0.0f;
        bool broken = false;

        for (uint32_t i = 0; i < frames; ++i) {
            const float rawL = safeInput(inL[i]);
            const float rawR = inR ? safeInput(inR[i]) : rawL;

            const float inGain = inGainSm.next();
            const float outGain = outGainSm.next();
            const float dwell = dwellSm.next();
            const float mixer = mixerSm.next();
            const float power = powerSm.next();
            const float wetGate = cutOffSm.next();
            const float decay = decaySm.next();
            const float spread = spreadSm.next();
            const float bloom = bloomSm.next();
            const float drip = dripSm.next();

            // 1. Input Gain Stage
            const float xL = rawL * inGain;
            const float xR = rawR * inGain;

            pInL = std::max(pInL, std::fabs(xL));
            pInR = std::max(pInR, std::fabs(xR));

            // 2. Dry Path — 7025 Cathode Follower (warm subtle triode linearity + gentle 6G15 mixer loading)
            float dryL = xL + 0.018f * (xL * xL) - 0.008f * (xL * xL * xL);
            float dryR = xR + 0.018f * (xR * xR) - 0.008f * (xR * xR * xR);
            dryL = 1.45f * fastTanh(dryL * 0.69f);
            dryR = 1.45f * fastTanh(dryR * 0.69f);
            const float dryLoadedL = dryLoadL.process(dryL);
            const float dryLoadedR = dryLoadR.process(dryR);
            // Authentic 6G15 subtle dry rounding scales gently with Mixer position
            const float loadAmt = 0.35f * mixer;
            dryL = dryL + loadAmt * (dryLoadedL - dryL);
            dryR = dryR + loadAmt * (dryLoadedR - dryR);

            // 3. Wet Send -> Dwell -> 6K6GT / 6V6GT Tube Driver + Transformer
            // Authentic mono feed at spread=0, stereo feed as spread increases
            const float monoIn = 0.5f * (xL + xR);
            const float sendL = monoIn + spread * (xL - monoIn);
            const float sendR = monoIn + spread * (xR - monoIn);

            // Dwell drives the power tube from clean (-18 dB) to screaming surf overdrive (+15 dB)
            const float tubeDrive = 0.14f + 5.8f * (dwell * dwell);
            const float sendLevel = 0.16f + 0.92f * std::pow(dwell, 0.72f);

            float drvL = driverL.processSample(sendL, tubeDrive, is6V6) * sendLevel;
            float drvR = driverR.processSample(sendR, tubeDrive, is6V6) * sendLevel;

            if (isFat) {
                drvL = voicingFatL.process(drvL);
                drvR = voicingFatR.process(drvR);
            }

            // 4. Drip Transient Exciter
            float transL = 0.0f, transR = 0.0f;
            float tankInL = dripL.process(drvL, drip, transL);
            float tankInR = dripR.process(drvR, drip, transR);

            // 5. Optional Bloom Pre-Diffusion (smooths pick transient into lush ambient swell)
            if (bloom > 0.002f) {
                bloomDelayL.push(tankInL);
                bloomDelayR.push(tankInR);
                const float bTapL = bloomDiffAP[1].process(bloomDiffAP[0].process(
                    0.5f * bloomDelayL.read(sr * (0.011f + 0.022f * bloom)) +
                    0.5f * bloomDelayL.read(sr * (0.021f + 0.028f * bloom))));
                const float bTapR = bloomDiffAP[3].process(bloomDiffAP[2].process(
                    0.5f * bloomDelayR.read(sr * (0.013f + 0.023f * bloom)) +
                    0.5f * bloomDelayR.read(sr * (0.024f + 0.027f * bloom))));
                const float bAmt = bloom * 0.78f;
                tankInL = (1.0f - 0.55f * bAmt) * tankInL + bAmt * bTapL;
                tankInR = (1.0f - 0.55f * bAmt) * tankInR + bAmt * bTapR;
            }

            // 6. Tank Kick Mechanical Crash Injection
            const float kick = kickSynth.processSample();
            tankInL += kick * 1.15f;
            tankInR += kick * 0.95f;

            // 7. Physical Dual-Spring Tank Processing (2 coupled springs L, 2 coupled springs R)
            // Exact physical RT60 calibration: g_i = 10^(-3 * T_i / targetRT60)
            // At Decay=5.5 on 6G15 tank -> targetRT60 ≈ 3.3s (Accutronics 4AB3C1B: 2.75-4.0s!)
            const float targetRt60 = clampf((0.85f + 5.95f * std::pow(decay, 1.35f)) * tankRt60Scale
                                            + 0.35f * dwell, 0.45f, 9.5f);
            const float invRt60 = -3.0f / targetRt60;

            // Energy-preserving orthogonal cross-coupling between twin springs (cos/sin rotation)
            const float theta = 0.16f + 0.08f * bloom;
            const float cosT = std::cos(theta);
            const float sinT = std::sin(theta);

            const float fb0 = clampf(std::pow(10.0f, invRt60 * springDelaySec[0]), 0.30f, 0.982f);
            const float fb1 = clampf(std::pow(10.0f, invRt60 * springDelaySec[1]), 0.30f, 0.982f);
            const float fb2 = clampf(std::pow(10.0f, invRt60 * springDelaySec[2]), 0.30f, 0.982f);
            const float fb3 = clampf(std::pow(10.0f, invRt60 * springDelaySec[3]), 0.30f, 0.982f);

            // Subtle organic pitch/tension shimmer + nonlinear pick-attack tension dip (Drip!)
            modPhase += lfoInc;
            if (modPhase > kTwoPi) modPhase -= kTwoPi;
            const float lfo = std::sin(modPhase);
            const float dripModL = -0.22f * drip * transL + 0.055f * lfo;
            const float dripModR = -0.22f * drip * transR - 0.055f * lfo;

            const float cL0 = springs[1].lastOutput * (fb1 * sinT);
            const float cL1 = -springs[0].lastOutput * (fb0 * sinT);
            const float cR0 = springs[3].lastOutput * (fb3 * sinT);
            const float cR1 = -springs[2].lastOutput * (fb2 * sinT);

            const float sL0 = springs[0].processSample(tankInL * 0.52f, cL0, fb0 * cosT, dripModL, highModeMix);
            const float sL1 = springs[1].processSample(tankInL * 0.52f, cL1, fb1 * cosT, -dripModL * 0.65f, highModeMix);

            const float sR0 = springs[2].processSample(tankInR * 0.52f, cR0, fb2 * cosT, dripModR, highModeMix);
            const float sR1 = springs[3].processSample(tankInR * 0.52f, cR1, fb3 * cosT, -dripModR * 0.65f, highModeMix);

            float tankOutL = (sL0 + sL1) * 0.78f;
            float tankOutR = (sR0 + sR1) * 0.78f;

            // Stereo Spread: 0 = pure vintage Mono 6G15, 1 = wide dual-tank stereo
            const float tankMono = 0.5f * (tankOutL + tankOutR);
            float wetL = tankMono + spread * (tankOutL - tankMono);
            float wetR = tankMono + spread * (tankOutR - tankMono);

            // Track live physical spring energy for UI coil animation
            const float instEnergy = clampf((std::fabs(tankOutL) + std::fabs(tankOutR)) * 1.35f + std::fabs(kick) * 2.2f, 0.0f, 1.0f);
            if (instEnergy > springEnergy) {
                springEnergy += 0.18f * (instEnergy - springEnergy);
            } else {
                springEnergy *= energyDecay;
            }

            // 8. 6G15 Cut-Off Footswitch (mutes wet recovery path only)
            wetL *= wetGate;
            wetR *= wetGate;

            // 9. 7025 Recovery Tube Stage (warm soft saturation on hot wet peaks / tank kick)
            wetL = 1.35f * fastTanh(wetL * 0.85f);
            wetR = 1.35f * fastTanh(wetR * 0.85f);

            // 10. 6G15 Passive Wet Tone Filter (50k + 250pF treble bleed)
            wetL = wetPresenceL.process(wetToneL.process(wetL));
            wetR = wetPresenceR.process(wetToneR.process(wetR));

            // 11. 6G15 Mixer Blend (250k blend curve: dry stays punchy across 0..7, full wet at 10)
            const float wetMix = std::pow(mixer, 0.82f) * 1.25f;
            const float dryMix = std::cos(mixer * (kPi * 0.5f));
            const float mixedL = dryL * dryMix + wetL * wetMix;
            const float mixedR = dryR * dryMix + wetR * wetMix;

            // 12. Power Bypass Crossfade + Output Gain + Soft Safety Limiter
            float finalL = rawL + power * (mixedL * outGain - rawL);
            float finalR = rawR + power * (mixedR * outGain - rawR);

            // Gentle safety ceiling above +6 dBFS (2.0 linear) so extreme kicks never produce NaN/harsh clipping
            if (std::fabs(finalL) > 1.5f) finalL = 2.0f * fastTanh(finalL * 0.5f);
            if (std::fabs(finalR) > 1.5f) finalR = 2.0f * fastTanh(finalR * 0.5f);

            // last line of defence: never pass a broken value on, and start afresh below
            if (!std::isfinite(finalL) || !std::isfinite(finalR)) {
                finalL = finalR = 0.0f;
                broken = true;
            }

            outL[i] = finalL;
            outR[i] = finalR;

            pOutL = std::max(pOutL, std::fabs(finalL));
            pOutR = std::max(pOutR, std::fabs(finalR));
        }

        if (broken)
            reset();

        peakInL = pInL;
        peakInR = pInR;
        peakOutL = pOutL;
        peakOutR = pOutR;
        outSpringEnergy = clampf(springEnergy, 0.0f, 1.0f);
    }

private:
    void updateAllFilters(const Params& p, bool force) noexcept {
        if (force || p.tubeType != lastTubeType || p.voicing != lastVoicing) {
            driverL.updateTubeVoicing(p.tubeType, p.voicing);
            driverR.updateTubeVoicing(p.tubeType, p.voicing);
            voicingFatL.setLowShelf(sr, 240.0f, 3.2f, 0.7f);
            voicingFatR.setLowShelf(sr, 240.0f, 3.2f, 0.7f);
            dryLoadL.setHighShelf(sr, 6500.0f, -2.6f, 0.65f);
            dryLoadR.setHighShelf(sr, 6500.0f, -2.6f, 0.65f);
            lastTubeType = p.tubeType;
            lastVoicing = p.voicing;
        }

        if (force || p.tankLength != lastTankLength || std::fabs(p.tension - lastTensionVal) > 0.03f) {
            const float tenNorm = clampf(p.tension * 0.1f, 0.0f, 1.0f);
            // Tension scales dispersion cutoff frequency and slightly tightens/loosens spring delay
            const float tenFcScale = 0.68f + 0.68f * tenNorm;
            const float tenDelayScale = 1.16f - 0.30f * tenNorm;

            float dA = 33.4f, dB = 41.7f, fc = 4050.0f, damp = 4800.0f, hp = 95.0f, disp = 0.63f;
            switch (p.tankLength) {
                case kTankShort:
                    dA = 21.3f; dB = 27.9f; fc = 4550.0f; damp = 5400.0f; hp = 120.0f; disp = 0.58f;
                    break;
                case kTankLong:
                    dA = 42.1f; dB = 53.6f; fc = 3650.0f; damp = 4500.0f; hp = 82.0f; disp = 0.67f;
                    break;
                case kTankTubby:
                    dA = 37.8f; dB = 47.2f; fc = 2850.0f; damp = 3300.0f; hp = 68.0f; disp = 0.71f;
                    break;
                case kTank6G15:
                default:
                    dA = 33.4f; dB = 41.7f; fc = 4050.0f; damp = 4900.0f; hp = 95.0f; disp = 0.64f;
                    break;
            }

            const float tunedFc = clampf(fc * tenFcScale, 1500.0f, 6400.0f);
            // Slightly detune Left and Right spring banks for rich stereo decorrelation
            springs[0].updateTuning(dA * tenDelayScale, tunedFc, damp, hp, disp);
            springs[1].updateTuning(dB * tenDelayScale, tunedFc * 0.94f, damp * 0.93f, hp * 1.05f, disp + 0.03f);
            springs[2].updateTuning(dA * 1.043f * tenDelayScale, tunedFc * 1.03f, damp * 1.02f, hp * 0.96f, disp + 0.01f);
            springs[3].updateTuning(dB * 0.958f * tenDelayScale, tunedFc * 0.91f, damp * 0.95f, hp * 1.08f, disp + 0.04f);

            dripL.updateTuning(tunedFc);
            dripR.updateTuning(tunedFc * 1.03f);

            lastTankLength = p.tankLength;
            lastTensionVal = p.tension;
        }

        if (force || std::fabs(p.tone - lastToneVal) > 0.03f) {
            const float toneNorm = clampf(p.tone * 0.1f, 0.0f, 1.0f);
            // Authentic 6G15 passive wet treble bleed: 650 Hz (dark) -> 9800 Hz (bright surf splash)
            const float toneFreq = 650.0f * std::pow(15.0f, toneNorm);
            wetToneL.setLowpass(sr, toneFreq, 0.72f);
            wetToneR.setLowpass(sr, toneFreq, 0.72f);

            // Subtle upper-mid surf glassiness sheen as Tone passes 6..10
            const float sheenDb = (toneNorm > 0.5f) ? (toneNorm - 0.5f) * 5.2f : (toneNorm - 0.5f) * 3.0f;
            wetPresenceL.setHighShelf(sr, 2900.0f, sheenDb, 0.707f);
            wetPresenceR.setHighShelf(sr, 2900.0f, sheenDb, 0.707f);

            lastToneVal = p.tone;
        }
    }

    float sr = 48000.0f;
    Params currentParams;

    OnePoleSmooth inGainSm, outGainSm, dwellSm, mixerSm, toneSm;
    OnePoleSmooth powerSm, cutOffSm, decaySm, tensionSm, spreadSm, bloomSm, dripSm;

    TubeDriverStage driverL, driverR;
    DripExciter dripL, dripR;
    std::array<HelicalSpringLine, 4> springs;

    DelayLine bloomDelayL, bloomDelayR;
    std::array<Biquad, 4> bloomDiffAP;

    Biquad wetToneL, wetToneR;
    Biquad wetPresenceL, wetPresenceR;
    Biquad dryLoadL, dryLoadR;
    Biquad voicingFatL, voicingFatR;

    TankKickSynth kickSynth;

    float springEnergy = 0.0f;
    float modPhase = 0.0f;

    int lastTankLength = -1;
    int lastTubeType = -1;
    int lastVoicing = -1;
    float lastToneVal = -1.0f;
    float lastTensionVal = -1.0f;
};

} // namespace f6g15

#endif // SPRING_REVERB_DSP_HPP_INCLUDED
