// Blender Reverb 63 - tube spring reverb plugin
// Copyright (C) 2026 Vintage63 and contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// This program is free software: you can redistribute it and/or modify it under the terms of the
// GNU General Public License as published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version. See the LICENSE file for details.

// All help texts of the interface, German and English: the short mouse-over hints and the "?" page.
// UTF-8. The page has two columns per tab and must fit without scrolling, so keep the entries short.
#pragma once

namespace v63help {

struct Text {
    const char* de;
    const char* en;
    const char* get(bool german) const noexcept { return german ? de : en; }
};

// ---- mouse-over hints ---------------------------------------------------------------------------

enum TipId {
    kTipPower, kTipFuse, kTipDwell, kTipMixer, kTipTone,
    kTipInput, kTipOutput, kTipInMeter, kTipOutMeter, kTipCutOff,
    kTipPrev, kTipPreset, kTipNext, kTipSave, kTipReset,
    kTipBrown, kTipBlonde, kTipDrawer, kTipHelp,
    kTipDecay, kTipTension, kTipDrip, kTipSpread, kTipBloom,
    kTipTank6G15, kTipTankShort, kTipTankLong, kTipTankTubby,
    kTip6K6, kTip6V6, kTipThin, kTipStock, kTipFat, kTipKick, kTipSprings,
    kTipCount
};

struct Tip {
    const char* title;
    Text text;
};

static constexpr Tip kTips[kTipCount] = {
    { "ON / OFF",    { "Schaltet das Gerät ein oder aus. Aus = das Signal läuft unverändert durch.",
                       "Switches the unit on or off. Off = the signal passes through unchanged." } },
    { "3/4 AMP.",    { "Der Sicherungshalter des Originals. Nur Dekoration.",
                       "The fuse holder of the original. Decoration only." } },
    { "DWELL",       { "Wie stark die Federn angetrieben werden. Niedrig = zart, hoch = dicht und spritzig.",
                       "How hard the springs are driven. Low = gentle, high = dense and splashy." } },
    { "MIXER",       { "Wie viel Hall zur Gitarre dazukommt. Bei 10 hörst du nur noch Hall.",
                       "How much reverb is added to the guitar. At 10 you hear reverb only." } },
    { "TONE",        { "Klangfarbe des Halls. Niedrig = dunkel und weich, hoch = hell und glasig.",
                       "Colour of the reverb. Low = dark and soft, high = bright and glassy." } },
    { "INPUT",       { "Eingangspegel. Mehr Pegel treibt die Röhren stärker an.",
                       "Input level. More level drives the tubes harder." } },
    { "OUTPUT",      { "Lautstärke am Ausgang, für Gitarre und Hall zusammen.",
                       "Output volume, for guitar and reverb together." } },
    { "INPUT",       { "Pegelanzeige am Eingang, oben links, unten rechts.",
                       "Input level meter, top row left, bottom row right." } },
    { "OUTPUT",      { "Pegelanzeige am Ausgang. Leuchtet Rot, OUTPUT etwas zurückdrehen.",
                       "Output level meter. If red lights up, turn OUTPUT down a little." } },
    { "CUT-OFF",     { "Der Fußschalter: schaltet nur den Hall stumm, die Gitarre läuft weiter.",
                       "The footswitch: mutes only the reverb, the guitar keeps playing." } },
    { "PRESETS",     { "Vorheriges Preset.", "Previous preset." } },
    { "PRESETS",     { "Klicken öffnet die Liste. Ein * bedeutet: seit dem Laden verändert.",
                       "Click to open the list. A * means: changed since it was loaded." } },
    { "PRESETS",     { "Nächstes Preset.", "Next preset." } },
    { "SAVE",        { "Speichert die jetzigen Einstellungen als eigenes Preset.",
                       "Stores the current settings as your own preset." } },
    { "RESET",       { "Setzt alle Regler auf die Werte des gewählten Presets zurück.",
                       "Returns all controls to the values of the selected preset." } },
    { "BROWN",       { "Braunes Gehäuse. Ändert nichts am Klang.", "Brown cabinet. Does not change the sound." } },
    { "BLONDE",      { "Helles Gehäuse. Ändert nichts am Klang.", "Blonde cabinet. Does not change the sound." } },
    { "MOD / TANK",  { "Klappt weitere Einstellungen auf: Hallfahne, Federtank, Röhre und Klangcharakter.",
                       "Opens more controls: decay, spring tank, tube and voicing." } },
    { "?",           { "Öffnet die Hilfe. Dort lassen sich auch diese Hinweise abschalten.",
                       "Opens the help page. These hints can be switched off there too." } },
    { "DECAY",       { "Länge der Hallfahne. Niedrig = kurz und trocken, hoch = lang.",
                       "Length of the reverb tail. Low = short and dry, high = long." } },
    { "TENSION",     { "Spannung der Federn. Verändert das typische Zwitschern und die Tonhöhe.",
                       "Tension of the springs. Changes the typical chirp and its pitch." } },
    { "DRIP",        { "Stärke des typischen Surf-Tropfens beim Anschlag.",
                       "Amount of the typical surf drip on the pick attack." } },
    { "SPREAD",      { "0 = Mono wie das Original, höher = breiteres Stereobild.",
                       "0 = mono like the original, higher = wider stereo." } },
    { "BLOOM",       { "Macht den Anschlag weicher, der Hall schwillt sanfter an.",
                       "Softens the attack, the reverb swells in more gently." } },
    { "6G15",        { "Der Federtank des Originals.", "The spring tank of the original." } },
    { "SHORT",       { "Kurzer Tank: eng und schnell vorbei.", "Short tank: tight and over quickly." } },
    { "LONG",        { "Langer Tank: weit, mit langer Hallfahne.", "Long tank: wide, with a long tail." } },
    { "TUBBY",       { "Dunkler Tank: rund und dumpf.", "Dark tank: round and mellow." } },
    { "6K6",         { "Treiberröhre des Originals: knackig.", "Driver tube of the original: snappy." } },
    { "6V6",         { "Andere Treiberröhre: wärmer und runder.", "Alternative driver tube: warmer and rounder." } },
    { "THIN",        { "Schlanker Klang mit wenig Bass.", "Lean sound with little bass." } },
    { "STOCK",       { "Klang wie das Original.", "Voiced like the original." } },
    { "FAT",         { "Voller Klang mit mehr Bass.", "Full sound with more bass." } },
    { "KICK TANK",   { "Ein Stoß gegen das Gerät: die Federn krachen.",
                       "A kick against the unit: the springs crash." } },
    { "KICK TANK",   { "Klick auf die Federn: sie krachen wie bei einem Stoß.",
                       "Click the springs: they crash as if the unit was kicked." } },
};

// ---- "?" page -----------------------------------------------------------------------------------

static constexpr int kTabCount = 4;
static constexpr Text kTabs[kTabCount] = {
    { "BEDIENUNG", "CONTROLS" }, { "PRESETS", "PRESETS" }, { "MOD / TANK", "MOD / TANK" }, { "TIPPS", "TIPS" },
};

#if defined(_WIN32)
# define V63_PRESET_PATH "%APPDATA%\\Vintage63\\Blender Reverb 63\\Presets"
#elif defined(__APPLE__)
# define V63_PRESET_PATH "~/Library/Application Support/Vintage63/Blender Reverb 63/Presets"
#else
# define V63_PRESET_PATH "~/.config/Vintage63/Blender Reverb 63/Presets"
#endif

struct Entry {
    int tab, column;
    Text title;
    Text text;
};

static constexpr Entry kEntries[] = {
    { 0, 0, { "DWELL", "DWELL" },
      { "Wie stark die Federn angetrieben werden. Niedrig: zarter, leiser Hall. Hoch: dicht und spritzig, "
        "die Treiberröhre beginnt zu zerren.",
        "How hard the springs are driven. Low: gentle, quiet reverb. High: dense and splashy, the driver tube "
        "starts to distort." } },
    { 0, 0, { "MIXER", "MIXER" },
      { "Wie viel Hall zur Gitarre dazukommt. Je höher, desto weiter tritt die Gitarre zurück. Bei 10 nur noch Hall.",
        "How much reverb is added to the guitar. The higher, the further the guitar steps back. At 10 reverb only." } },
    { 0, 0, { "TONE", "TONE" },
      { "Klangfarbe des Halls, von dunkel und weich bis hell und glasig.",
        "Colour of the reverb, from dark and soft to bright and glassy." } },
    { 0, 0, { "INPUT / OUTPUT", "INPUT / OUTPUT" },
      { "Pegel am Eingang und Ausgang. Mehr Eingang treibt die Röhren stärker an.",
        "Level at the input and output. More input drives the tubes harder." } },
    { 0, 1, { "ON / OFF", "ON / OFF" },
      { "Schaltet das ganze Gerät ab. Die Gitarre läuft dann unverändert durch.",
        "Switches the whole unit off. The guitar then passes through unchanged." } },
    { 0, 1, { "CUT-OFF", "CUT-OFF" },
      { "Der Fußschalter des Originals: schaltet nur den Hall stumm, für abgehackte Stopps und trockene Stellen. "
        "Die Federn schwingen innen weiter. Lässt sich in der DAW automatisieren.",
        "The footswitch of the original: mutes only the reverb, for hard stops and dry passages. The springs keep "
        "ringing inside. Can be automated in the DAW." } },
    { 0, 1, { "MAUS", "MOUSE" },
      { "Regler: nach oben oder unten ziehen, oder Mausrad. Mit Shift geht es feiner. Doppelklick = Grundwert. "
        "Das Fenster lässt sich an der Ecke größer ziehen.",
        "Knobs: drag up or down, or use the wheel. Hold Shift for fine steps. Double-click = default value. "
        "Drag the corner to resize the window." } },

    { 1, 0, { "PRESET WÄHLEN", "CHOOSING A PRESET" },
      { "Auf den Namen klicken oder mit < und > weiterschalten. Links stehen die mitgelieferten Presets, "
        "rechts deine eigenen.",
        "Click the name, or step with < and >. The factory presets are on the left, your own on the right." } },
    { 1, 0, { "STERNCHEN *", "ASTERISK *" },
      { "Du hast seit dem Laden etwas verstellt. Das gespeicherte Preset bleibt unverändert.",
        "You changed something since loading. The stored preset itself is unchanged." } },
    { 1, 0, { "RESET", "RESET" },
      { "Zurück zu den gespeicherten Werten des gewählten Presets.",
        "Back to the stored values of the selected preset." } },
    { 1, 0, { "LÖSCHEN", "DELETING" },
      { "In der Liste neben deinem Preset auf x klicken, dann auf DELETE?. Mitgelieferte Presets bleiben immer erhalten.",
        "In the list, click the x next to your preset, then DELETE?. Factory presets always stay." } },
    { 1, 1, { "SAVE", "SAVE" },
      { "Speichert deine Einstellungen. Namen eintippen, dann Enter. Ist ein eigenes Preset gewählt, wird es überschrieben, "
        "wenn du den Namen stehen lässt.",
        "Stores your settings. Type a name, then press Enter. If one of your own presets is selected, keeping its name "
        "overwrites it." } },
    { 1, 1, { "REAPER: TIPPEN GEHT NICHT?", "REAPER: TYPING DOES NOT WORK?" },
      { "Im FX-Fenster oben rechts unter + die Option \"Send all keyboard input to plug-in\" einschalten.",
        "In the FX window, open the + menu at the top right and enable \"Send all keyboard input to plug-in\"." } },
    { 1, 1, { "SPEICHERORT", "LOCATION" },
      { "Deine Presets sind kleine Textdateien. Du kannst sie sichern und weitergeben:\n" V63_PRESET_PATH,
        "Your presets are small text files. You can back them up and share them:\n" V63_PRESET_PATH } },

    { 2, 0, { "DECAY", "DECAY" },
      { "Länge der Hallfahne.", "Length of the reverb tail." } },
    { 2, 0, { "TENSION", "TENSION" },
      { "Spannung der Federn: verändert das Zwitschern und die Tonhöhe.",
        "Tension of the springs: changes the chirp and its pitch." } },
    { 2, 0, { "DRIP", "DRIP" },
      { "Stärke des Surf-Tropfens beim Anschlag.", "Amount of surf drip on the pick attack." } },
    { 2, 0, { "SPREAD", "SPREAD" },
      { "0 = Mono wie das Original, höher = breites Stereo.", "0 = mono like the original, higher = wide stereo." } },
    { 2, 0, { "BLOOM", "BLOOM" },
      { "Weicherer Anschlag, der Hall schwillt sanfter an.", "Softer attack, the reverb swells in more gently." } },
    { 2, 1, { "TANK LENGTH", "TANK LENGTH" },
      { "6G15 = Original, SHORT = kurz und eng, LONG = lang und weit, TUBBY = dunkel und rund.",
        "6G15 = original, SHORT = short and tight, LONG = long and wide, TUBBY = dark and round." } },
    { 2, 1, { "DRIVER TUBE", "DRIVER TUBE" },
      { "Treiberröhre: 6K6 = Original, knackig. 6V6 = wärmer und runder.",
        "6K6 = original, snappy. 6V6 = warmer and rounder." } },
    { 2, 1, { "VOICING", "VOICING" },
      { "THIN = schlank, STOCK = Original, FAT = mehr Bass.", "THIN = lean, STOCK = original, FAT = more bass." } },
    { 2, 1, { "KICK TANK", "KICK TANK" },
      { "Ein Stoß gegen das Gerät. Geht auch mit einem Klick auf die Federn.",
        "A kick against the unit. Clicking the springs does the same." } },

    { 3, 0, { "SURF ZUM START", "SURF STARTING POINT" },
      { "Preset \"King of the Surf\" oder \"Miserlou '63 Drip\" wählen. Von Hand: DWELL 5 bis 6, MIXER um 3, TONE um 7.",
        "Pick \"King of the Surf\" or \"Miserlou '63 Drip\". By hand: DWELL 5 to 6, MIXER around 3, TONE around 7." } },
    { 3, 0, { "ZU VIEL HALL?", "TOO MUCH REVERB?" },
      { "Zuerst MIXER zurückdrehen. Klingt es danach noch verwaschen, unter MOD / TANK auch DECAY.",
        "Turn MIXER down first. If it still sounds washed out, lower DECAY under MOD / TANK as well." } },
    { 3, 0, { "MEHR TROPFEN", "MORE DRIP" },
      { "DRIP und DWELL erhöhen und kurz abgestoppt anschlagen.",
        "Raise DRIP and DWELL and play short, muted notes." } },
    { 3, 1, { "WOHIN IN DER KETTE?", "WHERE IN THE CHAIN?" },
      { "Wie das Original vor den Verstärker, also vor die Amp-Simulation. Dahinter klingt es sauberer und mehr nach Studio.",
        "Before the amp like the original, so before your amp simulation. After it, the sound is cleaner and more studio-like." } },
    { 3, 1, { "AUF EINER HALLSPUR", "ON AN EFFECT SEND" },
      { "Auf einer eigenen Hallspur MIXER auf 10 stellen, dann kommt nur Hall heraus.",
        "On a separate reverb track set MIXER to 10, so only reverb comes out." } },
    { 3, 1, { "QUELLCODE UND NEUE VERSIONEN", "SOURCE CODE AND UPDATES" },
      { "Kostenlos und offen (GPL-3.0):\ngithub.com/warspite-ctrl/blender-reverb-63",
        "Free and open (GPL-3.0):\ngithub.com/warspite-ctrl/blender-reverb-63" } },
};

} // namespace v63help
