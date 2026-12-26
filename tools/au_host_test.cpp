// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Vintage63 and contributors
// Loads the installed Audio Unit and runs it the way Ardour and Harrison Mixbus do: output buffers without an address
// (in-place rendering), an input callback that hands over its own memory, several sets of buffers that take turns, and
// many "the plugin was moved in the channel" cycles. auval and pluginval do not cover these cases.
// clang++ -std=c++17 tools/au_host_test.cpp -framework AudioToolbox -framework CoreFoundation -o au_host_test
// ./au_host_test aufx F615 Vt63
#include <AudioToolbox/AudioToolbox.h>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>
static int failed = 0;
static void expect(bool ok, const char* what, double v) { std::printf("%s  %s (%.2f)\n", ok ? "ok  " : "FAIL", what, v); if (!ok) ++failed; }
static OSType code(const char* s) { return (OSType(s[0]) << 24) | (OSType(s[1]) << 16) | (OSType(s[2]) << 8) | OSType(s[3]); }
static constexpr UInt32 N = 256, Max = 512, Sets = 4;
static float pool[Sets][2][Max]; static int turn = 0; static long phase = 0;
static OSStatus input(void*, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 n, AudioBufferList* io) {
    for (UInt32 i = 0; i < io->mNumberBuffers && i < 2; ++i) { io->mBuffers[i].mNumberChannels = 1; io->mBuffers[i].mDataByteSize = n * 4; io->mBuffers[i].mData = pool[turn][i]; }
    return noErr;
}
static bool setup(AudioUnit u, bool effect) {
    AudioStreamBasicDescription f; std::memset(&f, 0, sizeof f); f.mSampleRate = 48000; f.mFormatID = kAudioFormatLinearPCM; f.mBitsPerChannel = 32; f.mFramesPerPacket = 1; f.mBytesPerPacket = f.mBytesPerFrame = 4; f.mChannelsPerFrame = 2;
    f.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | kAudioFormatFlagIsNonInterleaved;
    bool ok = true; const UInt32 max = Max;
    ok &= AudioUnitSetProperty(u, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &max, sizeof max) == noErr;
    if (effect) { ok &= AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f) == noErr;
        AURenderCallbackStruct cb = { input, nullptr }; ok &= AudioUnitSetProperty(u, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb) == noErr; }
    ok &= AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &f, sizeof f) == noErr;
    return ok && AudioUnitInitialize(u) == noErr;
}
struct Result { int refused = 0, stray = 0; bool finite = true; double rms = -200, peak = 0; };
enum Buffers { Given, EmptyNoSize, EmptyWithSize };
static Result play(AudioUnit u, bool effect, Buffers kind, int cycles, int nanAt = -1) {
    Result r; double sum = 0; long cnt = 0; static double when = 0; static float given[2][Max];
    std::vector<char> mem(offsetof(AudioBufferList, mBuffers) + 2 * sizeof(AudioBuffer)); AudioBufferList* l = reinterpret_cast<AudioBufferList*>(mem.data());
    for (int c = 0; c < cycles; ++c) {
        turn = c % Sets; for (auto& s : pool) for (auto& b : s) for (float& x : b) x = 7;
        if (effect) for (UInt32 i = 0; i < N; ++i, ++phase) pool[turn][0][i] = pool[turn][1][i] = c == nanAt && i == 9 ? std::numeric_limits<float>::quiet_NaN() : 0.2f * std::sin(phase * 0.05f);
        l->mNumberBuffers = 2; for (int i = 0; i < 2; ++i) { l->mBuffers[i].mNumberChannels = 1; l->mBuffers[i].mDataByteSize = kind == EmptyNoSize ? 0 : N * 4; l->mBuffers[i].mData = kind == Given ? given[i] : nullptr; }
        AudioTimeStamp ts; std::memset(&ts, 0, sizeof ts); ts.mFlags = kAudioTimeStampSampleTimeValid; ts.mSampleTime = when; when += N; AudioUnitRenderActionFlags flags = 0;
        if (AudioUnitRender(u, &flags, &ts, 0, N, l) != noErr || !l->mBuffers[0].mData) { ++r.refused; continue; }
        for (int ch = 0; ch < 2; ++ch) { const float* o = static_cast<const float*>(l->mBuffers[ch].mData); for (UInt32 i = 0; i < N; ++i) { if (!std::isfinite(o[i])) { r.finite = false; continue; } r.peak = std::fmax(r.peak, std::fabs(o[i])); if (c >= cycles / 2) { sum += o[i] * o[i]; ++cnt; } } }
        for (int k = 0; k < int(Sets); ++k) if (k != turn) for (auto& b : pool[k]) for (float x : b) if (x != 7) { ++r.stray; break; }
    }
    if (cnt) r.rms = 10 * std::log10(sum / cnt + 1e-20); return r;
}
static void judge(const Result& r, const char* what) { std::printf("-- %s\n", what); expect(r.refused == 0, "blocks refused by the plugin", r.refused); expect(r.stray == 0, "writes into memory of the host", r.stray); expect(r.finite, "only valid samples", r.finite); expect(r.rms > -45, "sound comes out, dBFS", r.rms); expect(r.peak <= 1.5, "highest peak", r.peak); }
int main(int argc, char** argv) {
    if (argc < 4) return 2;
    const bool effect = !std::strcmp(argv[1], "aufx"); AudioComponentDescription d; std::memset(&d, 0, sizeof d); d.componentType = code(argv[1]); d.componentSubType = code(argv[2]); d.componentManufacturer = code(argv[3]);
    AudioComponent comp = AudioComponentFindNext(nullptr, &d); if (!comp) { std::puts("Audio Unit not found"); return 2; }
    AudioUnit u; if (AudioComponentInstanceNew(comp, &u) != noErr) { std::puts("cannot open the Audio Unit"); return 2; }
    expect(setup(u, effect), "starts", 1);
    auto note = [&](bool on) { if (!effect) MusicDeviceMIDIEvent(u, on ? 0x90 : 0x80, 69, on ? 100 : 0, 0); };
    note(true); judge(play(u, effect, Given, 600), "buffers given by the host");
    judge(play(u, effect, EmptyNoSize, 600), "in place, empty buffers of size 0 (Ardour, Mixbus)");
    judge(play(u, effect, EmptyWithSize, 600), "in place, empty buffers with a size");
    if (effect) { play(u, true, Given, 20, 10); judge(play(u, true, Given, 400), "after a broken sample at the input"); }
    note(false); Result worst; double quiet = 0; int silent = 0;
    for (int k = 0; k < 80; ++k) { // moved in the channel: stop, reset, configure, start
        AudioUnitUninitialize(u); AudioUnitReset(u, kAudioUnitScope_Global, 0); if (!setup(u, effect)) ++worst.refused;
        note(true); const Result r = play(u, effect, k % 3 == 0 ? Given : k % 3 == 1 ? EmptyNoSize : EmptyWithSize, 120); note(false);
        worst.refused += r.refused; worst.stray += r.stray; worst.finite &= r.finite; worst.peak = std::fmax(worst.peak, r.peak); if (r.rms < -45) ++silent; quiet = std::fmin(quiet, r.rms); }
    worst.rms = quiet; judge(worst, "moved 80 times"); expect(silent == 0, "times it stayed silent", silent);
    AudioUnitUninitialize(u); AudioComponentInstanceDispose(u);
    std::printf(failed ? "%d checks failed\n" : "all checks passed\n", failed); return failed ? 1 : 0;
}
