# ADIO Machine, Beta 1

KI-gestützter Synthesizer (VST3, AU, Standalone) für macOS. Die KI läuft lokal und regelbasiert.

## Bauen
Voraussetzungen: Xcode, CMake 3.22 oder neuer, Internet beim ersten Konfigurieren (JUCE 8.0.4 wird geladen).

    cmake -B build -G Xcode
    cmake --build build --config Release

Das Plugin wird nach dem Bauen automatisch nach ~/Library/Audio/Plug-Ins/ kopiert (VST3 und Components).
Danach in Ableton Live: Einstellungen, Plug-ins, "Plug-In-Ordner neu scannen".

## Enthalten
- Klang: 2 Wavetable-Oszillatoren (8 Tabellen, Unison bis 16), Sub, Rauschen, 2 Filter (u. a. Ladder 24 wie bei Diva), Analog-Charakter (Drift, Streuung, Sättigung)
- Modulation: 4 Hüllkurven, 4 LFOs, 4 Macros, 32-Slot-Matrix, Velocity, Modwheel, Aftertouch
- Effekte: 10 Slots (Drive, Chorus, Phaser, Delay, Reverb, Compressor, EQ)
- Spielweise: Poly, Mono, Legato, Glide, Pitch-Bend-Bereich; Arpeggiator (Host-Takt)
- Prompt-Feld: Satz eingeben, 5 Varianten (Zwischenspeicher: ~/Library/Application Support/ADIO Machine/Presets/Generated)
- 111 Starter-Sounds, Preset-Browser, eigene Sounds speichern (Ordner User)
- MIDI-Tastatur und Bildschirm-Klaviatur

## Noch nicht enthalten
Stimme zu MIDI (Code PitchToMidi vorhanden, noch nicht angebunden), MIDI-Learn, Warp-Modi, Wavetable-Editor, echtes Sprachmodell.

## Werkzeuge
- Tools/GenerateFactoryPresets.cpp erzeugt Source/FactoryPresets.cpp
- Tools/validate_presets.py prüft alle Preset-Parameter-IDs
