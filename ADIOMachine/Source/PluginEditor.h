#pragma once

#include "PluginProcessor.h"
#include "PresetBrowser.h"
#include "SoftLookAndFeel.h"
#include "SoftPanels.h"
#include "UIComponents.h"

// Oberfläche im Soft-Stil: Prompt-Feld und Varianten oben, Klangerzeugung in der Mitte,
// Modulation und Effekte in Reitern, Klaviatur unten.
class ADIOMachineEditor : public juce::AudioProcessorEditor
{
public:
    explicit ADIOMachineEditor (ADIOMachineProcessor&);
    ~ADIOMachineEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    // Mehrere Flächen in Zeilen anordnen (Gewicht = relative Breite)
    class PageRows : public juce::Component
    {
    public:
        void addPanel (int row, float weight, juce::Component* c);
        void resized() override;
    private:
        struct Entry { int row; float weight; juce::Component* comp; };
        std::vector<Entry> entries;
        std::vector<std::unique_ptr<juce::Component>> owned;
    };

    void generate();
    void refreshVariants();
    void selectVariant (int index);
    void showTab (int index);
    void stepPreset (int direction);
    void updatePresetName();
    void savePreset();
    void toggleBrowser();

    SoftLookAndFeel laf;   // zuerst deklariert, damit er zuletzt zerstört wird
    ADIOMachineProcessor& proc;

    // Kopfbereich und Prompt
    juce::TextEditor promptEditor;
    juce::TextButton createButton { "Erzeugen" };
    juce::Label understoodLabel, variantsLabel, presetSubLabel;
    juce::TextButton variantButtons[5];
    std::vector<PresetManager::Info> variants;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetNameButton, browseButton { "Preset-Ordner" }, saveButton { "Speichern" };
    std::unique_ptr<ui::KnobControl> masterKnob;

    // Obere Reihe (Soft-Layout): Osc A, Osc B, Filter
    std::unique_ptr<ui::CardPanel> oscACard, oscBCard, filterCard;

    // Untere Reihe: Reiter mit Seiten
    juce::TextButton tabButtons[5];
    std::vector<std::unique_ptr<juce::Component>> pages;

    juce::MidiKeyboardComponent keyboard;
    std::unique_ptr<PresetBrowser> browser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ADIOMachineEditor)
};
