// Blender Reverb 63 - tube spring reverb plugin
// Copyright (C) 2026 Vintage63 and contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

// Language of the user's system. Kept in its own file: the system headers clash with names used in the UI.
#include "SystemLanguage.hpp"

#if defined(_WIN32)
# ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
# endif
# include <windows.h>

bool v63SystemIsGerman() {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_GERMAN;
}

#elif defined(__APPLE__)
# include <CoreFoundation/CoreFoundation.h>

bool v63SystemIsGerman() {
    bool german = false;
    if (const CFArrayRef langs = CFLocaleCopyPreferredLanguages()) {
        if (CFArrayGetCount(langs) > 0) {
            const CFStringRef first = static_cast<CFStringRef>(CFArrayGetValueAtIndex(langs, 0));
            german = CFStringHasPrefix(first, CFSTR("de"));
        }
        CFRelease(langs);
    }
    return german;
}

#else
# include <cstdlib>
# include <cstring>

bool v63SystemIsGerman() {
    const char* const lang = std::getenv("LANG");
    return lang != nullptr && std::strncmp(lang, "de", 2) == 0;
}
#endif
