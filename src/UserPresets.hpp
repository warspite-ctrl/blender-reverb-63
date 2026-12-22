// Blender Reverb 63 - tube spring reverb plugin
// Copyright (C) 2026 Vintage63 and contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

// User presets for Blender Reverb 63: one small text file per preset in
//   %APPDATA%\Vintage63\Blender Reverb 63\Presets\<name>.preset   (Windows)
//   ~/.config/Vintage63/Blender Reverb 63/Presets/<name>.preset   (Linux)
//   ~/Library/Application Support/Vintage63/Blender Reverb 63/Presets/<name>.preset   (macOS)
// File format: "key=value" lines, keys as in kKeys below. Unknown keys are ignored.
#pragma once

#include "Presets.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace v63presets {

namespace fs = std::filesystem;

struct UserPreset {
    std::string name;     // UTF-8
    f6g15::Preset values; // values.name stays nullptr
};

inline fs::path presetDir() {
#ifdef _WIN32
    const wchar_t* base = _wgetenv(L"APPDATA");
    fs::path p = base ? fs::path(base) : fs::path(L".");
#elif defined(__APPLE__)
    const char* home = std::getenv("HOME");
    fs::path p = (home ? fs::path(home) : fs::path(".")) / "Library" / "Application Support";
#else
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    const char* home = std::getenv("HOME");
    fs::path p = xdg ? fs::path(xdg) : (home ? fs::path(home) / ".config" : fs::path("."));
#endif
    return p / "Vintage63" / "Blender Reverb 63" / "Presets";
}

// Keeps a name usable as a file name: no path separators or reserved characters, trimmed, max 40 bytes.
inline std::string sanitizeName(const std::string& in) {
    std::string out;
    for (char c : in) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 32 || std::string("<>:\"/\\|?*").find(c) != std::string::npos)
            continue;
        out += c;
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.'))
        out.pop_back();
    while (!out.empty() && out.front() == ' ')
        out.erase(out.begin());
    if (out.size() > 40) {
        out.resize(40);
        while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80)
            out.pop_back(); // do not cut a UTF-8 sequence in half
        if (!out.empty() && (static_cast<unsigned char>(out.back()) & 0x80))
            out.pop_back();
    }
    return out;
}

inline fs::path fileFor(const std::string& name) {
    return presetDir() / fs::u8path(name + ".preset");
}

inline std::string toText(const f6g15::Preset& p) {
    std::ostringstream o;
    o.imbue(std::locale::classic()); // always '.' as decimal point, whatever the host's locale is
    o << "format=1\n"
      << "input_db=" << p.inputGainDb << "\n"
      << "dwell=" << p.dwell << "\n"
      << "mixer=" << p.mixer << "\n"
      << "tone=" << p.tone << "\n"
      << "output_db=" << p.outputGainDb << "\n"
      << "decay=" << p.decay << "\n"
      << "tension=" << p.tension << "\n"
      << "tank=" << p.tankLength << "\n"
      << "spread=" << p.spread << "\n"
      << "bloom=" << p.bloom << "\n"
      << "drip=" << p.drip << "\n"
      << "tube=" << p.tubeType << "\n"
      << "voicing=" << p.voicing << "\n";
    return o.str();
}

inline bool fromText(const std::string& text, f6g15::Preset& p) {
    p = f6g15::kFactoryPresets[0];
    p.name = nullptr;
    std::istringstream in(text);
    std::string line;
    int found = 0;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string k = line.substr(0, eq);
        std::istringstream num(line.substr(eq + 1));
        num.imbue(std::locale::classic());
        float v = 0.0f;
        if (!(num >> v))
            continue;
        ++found;
        if (k == "input_db") p.inputGainDb = v;
        else if (k == "dwell") p.dwell = v;
        else if (k == "mixer") p.mixer = v;
        else if (k == "tone") p.tone = v;
        else if (k == "output_db") p.outputGainDb = v;
        else if (k == "decay") p.decay = v;
        else if (k == "tension") p.tension = v;
        else if (k == "tank") p.tankLength = static_cast<int>(v);
        else if (k == "spread") p.spread = v;
        else if (k == "bloom") p.bloom = v;
        else if (k == "drip") p.drip = v;
        else if (k == "tube") p.tubeType = static_cast<int>(v);
        else if (k == "voicing") p.voicing = static_cast<int>(v);
        else --found;
    }
    return found >= 4;
}

// All user presets, sorted case-insensitively by name.
inline std::vector<UserPreset> loadAll() {
    std::vector<UserPreset> list;
    std::error_code ec;
    const fs::path dir = presetDir();
    if (!fs::is_directory(dir, ec))
        return list;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        if (!e.is_regular_file(ec) || e.path().extension() != ".preset")
            continue;
        std::ifstream f(e.path(), std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        UserPreset up;
        if (!fromText(ss.str(), up.values))
            continue;
        up.name = e.path().stem().u8string();
        list.push_back(up);
    }
    std::sort(list.begin(), list.end(), [](const UserPreset& a, const UserPreset& b) {
        std::string x = a.name, y = b.name;
        for (auto& c : x) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (auto& c : y) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return x < y;
    });
    return list;
}

inline bool save(const std::string& name, const f6g15::Preset& p) {
    std::error_code ec;
    fs::create_directories(presetDir(), ec);
    std::ofstream f(fileFor(name), std::ios::binary | std::ios::trunc);
    if (!f)
        return false;
    f << toText(p);
    return static_cast<bool>(f);
}

// Interface settings shared by all instances: help language and mouse-over hints.
struct Settings {
    std::string language; // "de", "en" or empty = follow the system
    bool tips = true;
};

inline fs::path settingsFile() {
    return presetDir().parent_path() / "settings.txt";
}

inline Settings loadSettings() {
    Settings st;
    std::ifstream f(settingsFile(), std::ios::binary);
    std::string line;
    while (std::getline(f, line)) {
        if (line == "language=de") st.language = "de";
        else if (line == "language=en") st.language = "en";
        else if (line == "tips=0") st.tips = false;
    }
    return st;
}

inline void saveSettings(const Settings& st) {
    std::error_code ec;
    fs::create_directories(settingsFile().parent_path(), ec);
    std::ofstream f(settingsFile(), std::ios::binary | std::ios::trunc);
    f << "language=" << st.language << "\n" << "tips=" << (st.tips ? 1 : 0) << "\n";
}

inline bool remove(const std::string& name) {
    std::error_code ec;
    return fs::remove(fileFor(name), ec);
}

} // namespace v63presets
