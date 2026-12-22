Blender Reverb 63  -  Version 1.1.0
Tube spring reverb for Windows (VST3) and macOS (VST3, AU)
==================================================
(Deutsche Anleitung: LIESMICH.txt)

Blender Reverb 63 is modelled on the classic 1963 6G15-style tube reverb units that sat
between guitar and amp: the early-sixties surf sound with its splashy "drip".


INSTALLATION (WINDOWS)
----------------------
1. Copy the whole "BlenderReverb63.vst3" folder to
       C:\Program Files\Common Files\VST3\
   (Windows asks for administrator rights.)
2. Restart your DAW, or let it rescan its plugins.
   REAPER: Options > Preferences > Plug-ins > VST > "Re-scan".
3. Look for "Blender Reverb 63", vendor "Vintage63".

To update, close the DAW first and replace the file.


INSTALLATION (MAC)
------------------
macOS 10.15 or later, Apple Silicon and Intel. Download: BlenderReverb63-mac.zip
1. Unzip, then in Finder choose Go > Go to Folder... and enter  ~/Library/Audio/Plug-Ins/
   Copy "BlenderReverb63.vst3" into VST3 and "BlenderReverb63.component" into Components.
2. The plugin is free and not notarized by Apple, so macOS blocks it at first.
   Run this once in Terminal:
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/BlenderReverb63.vst3 ~/Library/Audio/Plug-Ins/Components/BlenderReverb63.component
3. Restart your DAW.
The Mac build is made and validated automatically (auval, pluginval) but has not been
tried on a real Mac by the developer yet. Feedback is welcome:
https://github.com/warspite-ctrl/blender-reverb-63/issues


HELP INSIDE THE PLUGIN
----------------------
Rest the mouse on a control for half a second to see a short explanation.
The "?" at the top right opens the help page (controls, presets, MOD / TANK, tips). There you
can switch between DEUTSCH and ENGLISH and turn the mouse-over hints off. Close it with x, Esc
or a click beside the page. The language follows your system until you choose one.


CONTROLS
--------
ON / OFF    Power. The red jewel lights while on; off = bypass.
3/4 AMP.    The fuse holder of the original; decoration only, it does nothing.
DWELL       How hard the springs are driven: soft and quiet up to dense, splashy, driven.
MIXER       Amount of reverb. The dry signal stays at full level up to about 7.
TONE        Brightness of the reverb.
INPUT / OUTPUT  Gain in dB (-24..+24) with level meters.
CUT-OFF     The original footswitch: mutes the reverb at once, the dry signal keeps
            playing; the red LED lights while the reverb is cut. Good for hard stops.
            Only the tank output is muted, so the springs keep ringing inside: switch
            back quickly and you hear the rest of the tail. Automatable ("Cut-Off").

Drag up/down to turn a knob, Shift + drag for fine steps, mouse wheel works too.
Double-click resets a knob. Drag the window corner to resize; the aspect ratio is kept.


PRESETS
-------
Click the preset name: factory presets on the left, your own (MY PRESETS) on the right.
< and > step through all presets. A " *" after the name means you changed something.

SAVE    Saves the current settings. Type a name (it replaces the suggestion), Enter or SAVE.
        If one of your own presets is selected, SAVE offers its name and overwrites it.
        REAPER: if typing does not reach the plugin, enable "Send all keyboard input to
        plug-in" in the FX window's "+" menu.
RESET   Returns all controls to the stored values of the selected preset.
Delete  Hover one of your presets in the list, click the x, then click "DELETE?" again.
        Factory presets cannot be deleted or overwritten.

Your presets are small text files and can be backed up or shared:
  Windows: %APPDATA%\Vintage63\Blender Reverb 63\Presets\
  Mac:     ~/Library/Application Support/Vintage63/Blender Reverb 63/Presets/


MOD / TANK
----------
DECAY (tail length, about 3.3 s at 5.5), TENSION (spring chirp and pitch),
TANK LENGTH (6G15 / SHORT / LONG / TUBBY), SPREAD (0 = mono like the original, up = wide stereo),
BLOOM (softer attack, swelling tail), DRIP (amount of surf drip), DRIVER TUBE (6K6 original,
6V6 warmer), VOICING (THIN / STOCK / FAT), KICK TANK (crash the springs; clicking the springs
does the same). BROWN / BLONDE only changes the cabinet colour.

Surf starting point: DWELL 5-6, MIXER around 3, TONE around 7, or the presets
"King of the Surf" and "Miserlou '63 Drip".


REQUIREMENTS
------------
Windows 10/11 64-bit and a VST3 host (REAPER, Cubase, Bitwig, Studio One, Live 11+ ...).


LICENCE AND NOTICES
-------------------
Free to use. Provided as is, without any warranty.
Not affiliated with, endorsed or sponsored by Fender Musical Instruments Corporation or the
Blender Foundation. "6G15" only names the historical circuit this plugin is modelled on.
All trademarks belong to their owners. Third-party licences: THIRD-PARTY-LICENSES.txt.
