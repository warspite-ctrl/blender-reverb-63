# Blender Reverb 63 selbst verändern

Der Quellcode steht unter der **GPL-3.0**. Du darfst ihn ändern, weitergeben und deine eigene
Version veröffentlichen. Bedingung: Wer eine veränderte Version weitergibt, muss deren Quellcode
ebenfalls unter der GPL-3.0 offenlegen und den Lizenzhinweis drinlassen.

## 1. Werkzeuge (Windows)

- **Git**: https://git-scm.com (bringt auch die "Git Bash" mit)
- **CMake** und **Ninja**: zum Beispiel `winget install Kitware.CMake Ninja-build.Ninja`
- **Compiler** MinGW-w64 GCC, zum Beispiel `winget install BrechtSanders.WinLibs.POSIX.UCRT`
- Nur für neue Grafiken: **Blender** 5.x (getestet mit 5.3) und **Python 3** mit `pip install pillow`

## 2. Holen und bauen

```sh
git clone --recursive https://github.com/warspite-ctrl/blender-reverb-63.git
cd blender-reverb-63
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build
```

Das Plugin liegt dann in `build/bin/BlenderReverb63.vst3`. Den ganzen Ordner nach
`C:\Program Files\Common Files\VST3\` kopieren, die DAW vorher schließen.

Zum schnellen Ausprobieren ohne DAW gibt es `build/bin/BlenderReverb63.exe`.

## 3. Mit einer KI verändern

Eine KI mit Zugriff auf deine Dateien (zum Beispiel Claude Code, Cursor, Copilot) kann das Projekt
direkt bearbeiten. Gib ihr am Anfang diese Hinweise mit:

> Das ist ein DPF-Audio-Plugin (C++17, NanoVG-Oberfläche). Der Hall-Algorithmus steht in
> `src/SpringReverbDSP.hpp`, die Parameter in `src/BlenderReverb63Plugin.cpp` und
> `src/DistrhoPluginInfo.h`, die Oberfläche in `src/BlenderReverb63UI.cpp`,
> die Hilfetexte (Deutsch und Englisch) in `src/HelpTexts.hpp`.
> `src/UiAssets.hpp` und `src/UiLayout.hpp` sind erzeugt: nicht von Hand ändern, sondern
> `design/layout.py` bzw. die Blender-Skripte in `design/` und dann `design/render_all.sh`.
> Bauen mit `ninja -C build`. Nach Änderungen am Klang `build/dsp_verify.exe` laufen lassen,
> nach Änderungen an der Oberfläche `design/snap.sh test` und die Bilder in `design/shots/` ansehen.

Beispiele für Aufträge:

- "Füge einen Pre-Delay-Regler in die MOD/TANK-Schublade ein."
- "Mach den Hall bei TONE 10 noch etwas heller."
- "Füge ein Preset 'Pipeline' mit langer, nasser Hallfahne hinzu." (`src/Presets.hpp`)
- "Färbe das Gehäuse in Fiesta Red als dritte Variante." (Blender-Skripte + `render_all.sh`)

**Wichtig:** Wenn du Parameter hinzufügst oder entfernst, die Reihenfolge der vorhandenen
nicht ändern, sonst laden alte Projekte falsche Werte. Neue Parameter ans Ende der Liste setzen.

Willst du deine Version als eigenes Plugin verteilen, ändere in `src/DistrhoPluginInfo.h`
den Namen, `DISTRHO_PLUGIN_BRAND_ID` und `DISTRHO_PLUGIN_UNIQUE_ID`. Dann kommt sie dem
Original in der DAW nicht in die Quere.

## 4. Neue Grafiken rendern

```sh
BLENDER="/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" design/render_all.sh
ninja -C build
```

Das dauert auf dem Prozessor etwa 20 Minuten. Alle Positionen (Knöpfe, Buchsen, Leiste,
Schublade) stehen an einer Stelle: `design/layout.py`.
