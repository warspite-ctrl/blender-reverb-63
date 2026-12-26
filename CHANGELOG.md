# Changes / Änderungen

Notes for versions up to 1.1.0 are on the [Releases](../../releases) page.

## 1.1.1

**Deutsch**
- **Mac, Audio Unit:** In Programmen wie Ardour und Harrison Mixbus konnte das Plugin auf Stereospuren abgeschaltet werden oder in Speicher des Programms schreiben. Behoben.
- **Alle Systeme:** Ein kaputter Wert vom Plugin davor machte den Hall bis zum Neuladen stumm. Jetzt spielt er einfach weiter.
- Der Klang ist unverändert, bestehende Projekte behalten ihre Einstellungen.

**English**
- **Mac, Audio Unit:** in hosts such as Ardour and Harrison Mixbus the plugin could be switched off on stereo tracks, or write into memory of the host. Fixed.
- **All systems:** a broken sample from the plugin in front silenced the reverb until it was reloaded. It now simply plays on.
- The sound is unchanged, existing projects keep their settings.

The Mac version is tested automatically on Intel and Apple Silicon, but not yet by us in a DAW on a Mac. It is not notarized, see `LIESMICH.txt` / `README.txt`.

Download links that always point to the latest version:
- Windows: https://github.com/warspite-ctrl/blender-reverb-63/releases/latest/download/BlenderReverb63-win64.zip
- Mac: https://github.com/warspite-ctrl/blender-reverb-63/releases/latest/download/BlenderReverb63-mac.zip
