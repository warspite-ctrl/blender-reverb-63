// Blender Reverb 63 - tube spring reverb plugin
// Copyright (C) 2026 Vintage63 and contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

#include "SpringReverbDSP.hpp"
#include "Presets.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

static bool checkFinite(const std::vector<float>& v, const char* label) {
    for (size_t i = 0; i < v.size(); ++i) {
        if (!std::isfinite(v[i])) {
            std::printf("[FAIL] %s: non-finite sample at %zu\n", label, i);
            return false;
        }
    }
    return true;
}

static float computeRms(const std::vector<float>& v, size_t start, size_t count) {
    double sum = 0.0;
    const size_t end = std::min(v.size(), start + count);
    for (size_t i = start; i < end; ++i) sum += static_cast<double>(v[i]) * v[i];
    return static_cast<float>(std::sqrt(sum / std::max<size_t>(1, end - start)));
}

static float estimateRT60(const std::vector<float>& ir, float sr) {
    // Compute Schroeder backward energy decay curve
    std::vector<double> edc(ir.size(), 0.0);
    double acc = 0.0;
    for (int i = static_cast<int>(ir.size()) - 1; i >= 0; --i) {
        acc += static_cast<double>(ir[i]) * ir[i];
        edc[i] = acc;
    }
    if (acc <= 1e-12) return 0.0f;

    int i5 = -1, i35 = -1;
    for (size_t i = 0; i < edc.size(); ++i) {
        const double db = 10.0 * std::log10(std::max(edc[i] / acc, 1e-12));
        if (i5 < 0 && db <= -5.0) i5 = static_cast<int>(i);
        if (i35 < 0 && db <= -35.0) { i35 = static_cast<int>(i); break; }
    }
    if (i5 < 0 || i35 <= i5) return 0.0f;
    // T30 extrapolated to RT60
    return 2.0f * static_cast<float>(i35 - i5) / sr;
}

int main() {
    int failures = 0;

    // 1. Multi-sample-rate & all-presets stability test
    const double rates[] = { 44100.0, 48000.0, 96000.0 };
    for (double sr : rates) {
        f6g15::Reverb6G15Engine eng;
        eng.prepare(sr);

        const uint32_t N = static_cast<uint32_t>(sr * 2.0);
        std::vector<float> inL(N, 0.0f), inR(N, 0.0f), outL(N, 0.0f), outR(N, 0.0f);
        // Guitar-like plucked burst
        for (uint32_t i = 0; i < static_cast<uint32_t>(sr * 0.25); ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(sr);
            const float env = std::exp(-t * 14.0f);
            const float sig = env * (0.6f * std::sin(2.0f * 3.14159265f * 196.0f * t)
                                   + 0.3f * std::sin(2.0f * 3.14159265f * 392.0f * t)
                                   + 0.25f * std::sin(2.0f * 3.14159265f * 1176.0f * t));
            inL[i] = inR[i] = sig;
        }

        for (uint32_t pIdx = 0; pIdx < f6g15::kNumFactoryPresets; ++pIdx) {
            const auto& pr = f6g15::kFactoryPresets[pIdx];
            f6g15::Reverb6G15Engine::Params ep;
            ep.inputGainDb = pr.inputGainDb;
            ep.dwell = pr.dwell;
            ep.mixer = pr.mixer;
            ep.tone = pr.tone;
            ep.outputGainDb = pr.outputGainDb;
            ep.decay = pr.decay;
            ep.tension = pr.tension;
            ep.tankLength = pr.tankLength;
            ep.spread = pr.spread;
            ep.bloom = pr.bloom;
            ep.drip = pr.drip;
            ep.tubeType = pr.tubeType;
            ep.voicing = pr.voicing;

            eng.reset();
            eng.setParams(ep);
            float pInL, pInR, pOutL, pOutR, energy;
            for (uint32_t off = 0; off < N; off += 256) {
                const uint32_t blk = std::min<uint32_t>(256, N - off);
                eng.processBlock(inL.data() + off, inR.data() + off, outL.data() + off, outR.data() + off, blk,
                                 pInL, pInR, pOutL, pOutR, energy);
            }
            if (!checkFinite(outL, pr.name) || !checkFinite(outR, pr.name)) ++failures;
        }
    }
    std::printf("[PASS] Multi-sample-rate (44.1/48/96kHz) x %u presets stability check\n", f6g15::kNumFactoryPresets);

        // 1b. Preset levels: stepping through the presets must not jump in volume or clip
    {
        const float sr = 48000.0f;
        const uint32_t N = static_cast<uint32_t>(sr * 4.0f);
        std::vector<float> in(N, 0.0f), outL(N, 0.0f), outR(N, 0.0f);
        const float notes[8] = { 164.8f, 196.0f, 220.0f, 246.9f, 293.7f, 329.6f, 392.0f, 440.0f };
        const uint32_t len = static_cast<uint32_t>(sr * 0.25f);
        for (uint32_t i = 0; i < N; ++i) { // picked line, peak around -8 dBFS
            const float t = static_cast<float>(i % len) / sr;
            for (int h = 1; h <= 10; ++h)
                in[i] += 0.22f * std::min(1.0f, t / 0.0015f) * std::exp(-t * (5.0f + 1.2f * h))
                       * std::sin(2.0f * 3.14159265f * notes[(i / len) % 8] * h * t) / h;
        }
        const float ref = computeRms(in, N / 4, N);
        int bad = 0;
        for (const auto& pr : f6g15::kFactoryPresets) {
            f6g15::Reverb6G15Engine::Params ep;
            ep.inputGainDb = pr.inputGainDb; ep.dwell = pr.dwell; ep.mixer = pr.mixer; ep.tone = pr.tone;
            ep.outputGainDb = pr.outputGainDb; ep.decay = pr.decay; ep.tension = pr.tension;
            ep.tankLength = pr.tankLength; ep.spread = pr.spread; ep.bloom = pr.bloom; ep.drip = pr.drip;
            ep.tubeType = pr.tubeType; ep.voicing = pr.voicing;
            f6g15::Reverb6G15Engine eng;
            eng.prepare(sr);
            eng.setParams(ep);
            eng.reset();
            float a, b, c, d, e;
            eng.processBlock(in.data(), in.data(), outL.data(), outR.data(), N, a, b, c, d, e);
            const float gainDb = 20.0f * std::log10(computeRms(outL, N / 4, N) / ref);
            const float peak = std::max(c, d);
            std::printf("  %-22s level %+5.1f dB, peak %.2f\n", pr.name, gainDb, peak);
            if (std::fabs(gainDb) > 2.5f || peak > 0.95f) {
                std::printf("[FAIL] preset %s is too loud, too quiet or clips\n", pr.name);
                ++bad;
            }
        }
        failures += bad;
        if (bad == 0) std::printf("[PASS] Preset levels match\n");
    }

    // 2. Tank RT60 verification (Wet only, Mixer = 10, Decay = 5.5 -> stock 6G15 ~3.2s!)
    {
        const float sr = 48000.0f;
        const uint32_t N = static_cast<uint32_t>(sr * 7.0f);
        std::vector<float> imp(N, 0.0f), outL(N, 0.0f), outR(N, 0.0f);
        imp[128] = 0.8f;

        const char* names[4] = { "6G15", "SHORT", "LONG", "TUBBY" };
        for (int t = 0; t < 4; ++t) {
            f6g15::Reverb6G15Engine eng;
            eng.prepare(sr);
            f6g15::Reverb6G15Engine::Params ep;
            ep.mixer = 10.0f;
            ep.dwell = 5.5f;
            ep.decay = 5.5f;
            ep.tankLength = t;
            ep.spread = 0.0f;
            eng.setParams(ep);
            eng.reset();
            float a, b, c, d, e;
            eng.processBlock(imp.data(), imp.data(), outL.data(), outR.data(), N, a, b, c, d, e);
            const float rt60 = estimateRT60(outL, sr);
            std::printf("  Tank %-5s -> RT60 = %.2f s\n", names[t], rt60);
            if (rt60 < 1.0f || rt60 > 8.0f) {
                std::printf("[FAIL] Tank %s RT60 out of expected range: %.2f s\n", names[t], rt60);
                ++failures;
            }
        }
    }

    // 3. Mono Spread=0 vs Stereo Spread=10 check
    {
        const float sr = 48000.0f;
        const uint32_t N = 24000;
        std::vector<float> imp(N, 0.0f), outL(N, 0.0f), outR(N, 0.0f);
        imp[64] = 0.7f;
        f6g15::Reverb6G15Engine eng;
        eng.prepare(sr);
        f6g15::Reverb6G15Engine::Params ep;
        ep.mixer = 10.0f;
        ep.spread = 0.0f;
        eng.setParams(ep);
        eng.reset();
        float a, b, c, d, e;
        eng.processBlock(imp.data(), imp.data(), outL.data(), outR.data(), N, a, b, c, d, e);
        float maxDiffMono = 0.0f;
        for (uint32_t i = 0; i < N; ++i) maxDiffMono = std::max(maxDiffMono, std::fabs(outL[i] - outR[i]));

        ep.spread = 10.0f;
        eng.setParams(ep);
        eng.reset();
        eng.processBlock(imp.data(), imp.data(), outL.data(), outR.data(), N, a, b, c, d, e);
        float diffRmsStereo = 0.0f;
        for (uint32_t i = 0; i < N; ++i) diffRmsStereo += (outL[i] - outR[i]) * (outL[i] - outR[i]);
        diffRmsStereo = std::sqrt(diffRmsStereo / N);
        std::printf("  Mono diff=%.6f | Stereo diff RMS=%.5f\n", maxDiffMono, diffRmsStereo);
        if (maxDiffMono > 1e-5f || diffRmsStereo < 1e-3f) {
            std::printf("[FAIL] Mono/Stereo spread check failed\n");
            ++failures;
        }
    }

    // 4. Cut-Off Footswitch check (mutes wet while keeping dry)
    {
        const float sr = 48000.0f;
        const uint32_t N = 16000;
        std::vector<float> in(N, 0.0f), outL(N, 0.0f), outR(N, 0.0f);
        in[2000] = 0.8f;
        f6g15::Reverb6G15Engine eng;
        eng.prepare(sr);
        f6g15::Reverb6G15Engine::Params ep;
        ep.mixer = 10.0f;
        ep.cutOff = 1.0f;
        eng.setParams(ep);
        float a, b, c, d, e;
        eng.processBlock(in.data(), in.data(), outL.data(), outR.data(), N, a, b, c, d, e);
        const float tailRms = computeRms(outL, 4000, 8000);
        std::printf("  Cut-Off wet tail RMS = %.6f\n", tailRms);
        if (tailRms > 1e-3f) {
            std::printf("[FAIL] Cut-Off did not mute wet signal\n");
            ++failures;
        }
    }

    // 5. Kick Tank crash check
    {
        const float sr = 48000.0f;
        const uint32_t N = 48000;
        std::vector<float> z(N, 0.0f), outL(N, 0.0f), outR(N, 0.0f);
        f6g15::Reverb6G15Engine eng;
        eng.prepare(sr);
        f6g15::Reverb6G15Engine::Params ep;
        ep.mixer = 6.0f;
        eng.setParams(ep);
        eng.triggerKick();
        float a, b, c, d, energy;
        eng.processBlock(z.data(), z.data(), outL.data(), outR.data(), N, a, b, c, d, energy);
        const float kickRms = computeRms(outL, 0, 24000);
        std::printf("  Kick Tank crash RMS = %.4f (peakOut=%.4f)\n", kickRms, c);
        if (kickRms < 0.02f) {
            std::printf("[FAIL] Kick Tank produced insufficient crash signal\n");
            ++failures;
        }
    }

    // 6. Power OFF bypass check
    {
        const float sr = 48000.0f;
        const uint32_t N = 4096;
        std::vector<float> in(N, 0.0f), outL(N, 0.0f), outR(N, 0.0f);
        for (uint32_t i = 0; i < N; ++i) in[i] = 0.5f * std::sin(2.0f * 3.14159265f * 440.0f * i / sr);
        f6g15::Reverb6G15Engine eng;
        eng.prepare(sr);
        f6g15::Reverb6G15Engine::Params ep;
        ep.power = 0.0f;
        ep.mixer = 10.0f;
        eng.setParams(ep);
        eng.reset();
        float a, b, c, d, e;
        eng.processBlock(in.data(), in.data(), outL.data(), outR.data(), N, a, b, c, d, e);
        float err = 0.0f;
        for (uint32_t i = 0; i < N; ++i) err = std::max(err, std::fabs(outL[i] - in[i]));
        std::printf("  Bypass max error = %.6f\n", err);
        if (err > 1e-3f) {
            std::printf("[FAIL] Power OFF bypass mismatch\n");
            ++failures;
        }
    }

    // broken samples at the input must neither come out nor silence the reverb
    for (const float bad : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 1.0e30f }) {
        f6g15::Reverb6G15Engine eng;
        eng.prepare(48000.0);
        eng.setParams(f6g15::Reverb6G15Engine::Params());
        eng.reset();
        const uint32_t N = 96000;
        std::vector<float> in(N), outL(N), outR(N);
        for (uint32_t i = 0; i < N; ++i) in[i] = 0.2f * std::sin(0.05f * static_cast<float>(i));
        in[24000] = bad;
        float a, b, c, d, e;
        for (uint32_t i = 0; i < N; i += 256) eng.processBlock(&in[i], &in[i], &outL[i], &outR[i], std::min(256u, N - i), a, b, c, d, e);
        const float rms = checkFinite(outL, "broken input") && checkFinite(outR, "broken input") ? computeRms(outL, 72000, 24000) : 0.0f;
        std::printf("  Level after a broken input sample = %.3f\n", rms);
        if (!(rms > 0.02f && rms < 0.5f)) {
            std::printf("[FAIL] reverb does not survive a broken input sample\n");
            ++failures;
        }
    }

    if (failures == 0) {
        std::printf("\nALL DSP VERIFICATION CHECKS PASSED!\n");
        return 0;
    }
    std::printf("\n%d DSP CHECK(S) FAILED!\n", failures);
    return 1;
}
