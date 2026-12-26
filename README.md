# Blender Reverb 63

A free tube spring reverb plugin (VST3 for Windows and macOS, AU for macOS) modelled on the classic 1963 6G15-style outboard reverb
units: the early-sixties surf sound, with a photoreal amp-style interface rendered in Blender.

![Blender Reverb 63, brown cabinet with the MOD / TANK drawer open](docs/screenshot-brown.png)

- DWELL, MIXER, TONE, power switch and the CUT-OFF footswitch of the original
- Physical dual-spring tank model with 6K6 / 6V6 driver tube, four tank types, drip, bloom, stereo spread
- 12 factory presets plus your own presets (SAVE / RESET / delete)
- Brown or blonde cabinet, resizable window
- Built-in help: mouse-over hints and a "?" page, in English and German

![The help page behind the "?" button](docs/screenshot-help.png)

**Download (always the latest version):** [Windows](https://github.com/warspite-ctrl/blender-reverb-63/releases/latest/download/BlenderReverb63-win64.zip) · [Mac](https://github.com/warspite-ctrl/blender-reverb-63/releases/latest/download/BlenderReverb63-mac.zip) (VST3 + AU, Apple Silicon and Intel). All versions are on the [Releases](../../releases) page. The manual is in
[docs/README.txt](docs/README.txt) (English) and [docs/LIESMICH.txt](docs/LIESMICH.txt) (Deutsch).

> **Deutsch:** Kostenloser Röhren-Federhall (VST3) im Stil der 6G15-Hallgeräte von 1963.
> Download unter *Releases*, die Anleitung steht in [docs/LIESMICH.txt](docs/LIESMICH.txt).
> Der Quellcode steht unter der GPL-3.0: Jeder darf ihn ändern und weitergeben, veränderte
> Versionen müssen aber ebenfalls offen bleiben. Wie man ihn baut und mit einer KI verändert,
> steht in [docs/AENDERN.md](docs/AENDERN.md).

## Building

Tested on Windows with MinGW-w64 GCC (WinLibs, UCRT), CMake and Ninja.

```sh
git clone --recursive https://github.com/warspite-ctrl/blender-reverb-63.git
cd blender-reverb-63
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build
```

Results in `build/bin/`:

- `BlenderReverb63.vst3`: the plugin; copy the folder to `C:\Program Files\Common Files\VST3\`
- `BlenderReverb63.exe`: a standalone version, handy for testing the interface
- `build/dsp_verify.exe`: offline checks of the reverb engine (decay times, bypass, cut-off ...)

If you cloned without `--recursive`, run `git submodule update --init --recursive` first.

### macOS

Both versions are built by GitHub Actions, see [.github/workflows/build.yml](.github/workflows/build.yml): it also
runs the DSP checks, `pluginval`, Apple's `auval` and a test that behaves like Ardour and Harrison Mixbus. When the
version number is new and all tests pass, it publishes a release (notes from `CHANGELOG.md`). Locally on a Mac:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build -j
```

## Project layout

| Path | What it is |
| --- | --- |
| `src/SpringReverbDSP.hpp` | the reverb engine: input stage, tube driver, spring tank, recovery, tone, mixer |
| `src/BlenderReverb63Plugin.cpp` | plugin parameters, factory programs, audio callback |
| `src/BlenderReverb63UI.cpp` | the interface (NanoVG drawing, mouse and keyboard, preset menu) |
| `src/Presets.hpp` | the 12 factory presets |
| `src/UserPresets.hpp` | reading and writing user preset files and the help settings |
| `src/HelpTexts.hpp` | mouse-over hints and help page, English and German |
| `cmake/PatchDpfTail.cmake` | small DPF patch at configure time: reports the reverb tail to the host |
| `src/UiAssets.hpp`, `src/UiLayout.hpp` | **generated** artwork and positions; do not edit by hand |
| `design/` | Blender scripts that render the artwork, and `layout.py`, the single source of all positions |
| `dpf/` | [DISTRHO Plugin Framework](https://github.com/DISTRHO/DPF) (git submodule, ISC licence) |

## Changing the artwork

All interface graphics are rendered by Blender from Python scripts; nothing is hand-painted.
Edit `design/layout.py` (positions and sizes) or the scene scripts, then run
`design/render_all.sh` (needs Blender 5.x and Python with Pillow, about 20 minutes on a CPU)
and rebuild. `design/snap.sh <name>` saves screenshots of the standalone build to `design/shots/`.

## Licence

Copyright (C) 2026 Vintage63 and contributors.

This program is free software: you can redistribute it and/or modify it under the terms of the
GNU General Public License as published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version. See [LICENSE](LICENSE).

Third-party parts keep their own licences: DPF and pugl (ISC), NanoVG (zlib), stb_image (public
domain), the Oswald font (SIL OFL 1.1, `design/fonts/OFL.txt`) and the Yellowtail font
(Apache 2.0, `design/fonts/LICENSE-Yellowtail.txt`). Details: [docs/THIRD-PARTY-LICENSES.txt](docs/THIRD-PARTY-LICENSES.txt).

Not affiliated with, endorsed or sponsored by Fender Musical Instruments Corporation or the
Blender Foundation. "6G15" only names the historical circuit this plugin is modelled on.
