#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PromptEngine.h"

// Verwaltet Presets: eingebaute Bibliothek (Factory), eigene (User) und die zuletzt erzeugten
// Varianten (Generated). Dateiformat: .adiopreset (JSON, nur Werte, die vom Standard abweichen).
class PresetManager
{
public:
    enum class Kind { factory, user, generated };

    struct Info
    {
        juce::String name, category, author, prompt;
        juce::StringArray tags;
        juce::String json;      // kompletter Inhalt
        Kind kind = Kind::factory;
        juce::File file;        // nur bei User und Generated
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    static juce::File presetRoot();
    static juce::File userFolder()      { return presetRoot().getChildFile ("User"); }
    static juce::File generatedFolder() { return presetRoot().getChildFile ("Generated"); }

    // Liest Bibliothek und Ordner neu ein
    void scan();
    const std::vector<Info>& all() const { return presets; }

    // Presets laden
    bool load (const Info& info);
    bool loadJson (const juce::String& json);

    // Presets speichern
    bool saveUser (const juce::String& name, const juce::String& category);
    // Ersetzt den Zwischenspeicher durch neue Varianten, gibt die Einträge in Reihenfolge zurück
    std::vector<Info> storeGenerated (const std::vector<adio::Patch>& patches);

    // Einträge nach Filter (Kategorie leer = alle, Suchtext leer = alle)
    std::vector<int> filter (const juce::String& category, const juce::String& search, int kindFilter /* -1 = alle */) const;

    juce::String currentName() const { return current; }
    void setCurrentName (const juce::String& n) { current = n; }

    static const juce::StringArray& categories();

private:
    static bool parse (const juce::String& json, Info& out);
    void resetAll();
    juce::AudioProcessorValueTreeState& apvts;
    std::vector<Info> presets;
    juce::String current { "Init" };
};
