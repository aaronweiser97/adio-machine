#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "PresetManager.h"
#include "SoftLookAndFeel.h"

// Preset-Browser: Kategorien, Herkunft (Werk, Eigene, KI), Suche, Liste.
// Ein Klick auf einen Eintrag lädt ihn sofort, ein Doppelklick schließt den Browser.
class PresetBrowser : public juce::Component, private juce::ListBoxModel, private juce::TextEditor::Listener
{
public:
    explicit PresetBrowser (PresetManager& m) : manager (m)
    {
        auto makePill = [this] (juce::TextButton& b, const juce::String& text, int group, std::function<void()> fn)
        {
            b.setButtonText (text);
            b.setClickingTogglesState (true);
            b.setRadioGroupId (group);
            b.onClick = std::move (fn);
            addAndMakeVisible (b);
        };

        categoryNames.add ("Alle");
        categoryNames.addArray (PresetManager::categories());
        for (int i = 0; i < categoryNames.size(); ++i)
        {
            auto* b = categoryButtons.add (new juce::TextButton());
            makePill (*b, categoryNames[i], 2001, [this, i] { categoryIndex = i; applyFilter(); });
        }
        categoryButtons[0]->setToggleState (true, juce::dontSendNotification);

        const char* kinds[] = { "Alle", "Werk", "Eigene", "KI" };
        for (int i = 0; i < 4; ++i)
        {
            auto* b = kindButtons.add (new juce::TextButton());
            makePill (*b, kinds[i], 2002, [this, i] { kindIndex = i; applyFilter(); });
        }
        kindButtons[0]->setToggleState (true, juce::dontSendNotification);

        search.setTextToShowWhenEmpty ("Suchen ...", ui::kDim);
        search.setFont (ui::font (14.0f));
        search.setIndents (16, 7);
        search.setMultiLine (false);
        search.addListener (this);
        addAndMakeVisible (search);

        list.setModel (this);
        list.setRowHeight (34);
        list.setOutlineThickness (0);
        addAndMakeVisible (list);

        closeButton.setButtonText (juce::String::fromUTF8 ("Schließen"));
        closeButton.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible (closeButton);

        applyFilter();
    }

    std::function<void (const PresetManager::Info&)> onLoaded;
    std::function<void()> onClose;

    void refresh() { applyFilter(); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (ui::kPanel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 22.0f);
        g.setColour (ui::kDim);
        g.setFont (ui::font (11.5f, true));
        g.drawText ("PRESET-BROWSER", juce::Rectangle<int> (24, 14, 200, 18), juce::Justification::centredLeft);
        g.setColour (ui::kDim);
        g.setFont (ui::font (12.0f));
        g.drawText (juce::String ((int) rows.size()) + " Sounds", getLocalBounds().removeFromTop (46).removeFromRight (240).withTrimmedRight (130),
                    juce::Justification::centredRight);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (20, 12);
        auto top = r.removeFromTop (30);
        closeButton.setBounds (top.removeFromRight (110));
        r.removeFromTop (8);

        auto cats = r.removeFromTop (30);
        const int cw = juce::jmin (96, cats.getWidth() / juce::jmax (1, categoryButtons.size()));
        for (auto* b : categoryButtons)
            b->setBounds (cats.removeFromLeft (cw).reduced (3, 0));

        r.removeFromTop (8);
        auto row = r.removeFromTop (30);
        auto kinds = row.removeFromLeft (4 * 84);
        for (auto* b : kindButtons)
            b->setBounds (kinds.removeFromLeft (84).reduced (3, 0));
        search.setBounds (row.reduced (10, 0));

        r.removeFromTop (8);
        list.setBounds (r);
    }

private:
    void applyFilter()
    {
        const juce::String cat = categoryIndex == 0 ? juce::String() : categoryNames[categoryIndex];
        rows = manager.filter (cat, search.getText(), kindIndex == 0 ? -1 : (kindIndex == 1 ? 0 : (kindIndex == 2 ? 1 : 2)));
        list.updateContent();
        list.deselectAllRows();
        repaint();
    }

    void textEditorTextChanged (juce::TextEditor&) override { applyFilter(); }

    // ListBoxModel
    int getNumRows() override { return (int) rows.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) rows.size())
            return;
        const auto& info = manager.all()[(size_t) rows[(size_t) row]];

        auto r = juce::Rectangle<float> (0.0f, 1.0f, (float) w, (float) h - 2.0f);
        if (selected)
        {
            g.setColour (ui::kAccent.withAlpha (0.22f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        }

        g.setColour (ui::kText);
        g.setFont (ui::font (14.0f, true));
        g.drawText (info.name, juce::Rectangle<int> (18, 0, w / 2, h), juce::Justification::centredLeft, true);

        const char* kind = info.kind == PresetManager::Kind::factory ? "Werk" : (info.kind == PresetManager::Kind::user ? "Eigene" : "KI");
        g.setColour (ui::kDim);
        g.setFont (ui::font (12.0f));
        g.drawText (info.category + juce::String::fromUTF8 ("   ·   ") + kind, juce::Rectangle<int> (w / 2, 0, w / 2 - 18, h), juce::Justification::centredRight);
    }

    void selectedRowsChanged (int last) override
    {
        if (last < 0 || last >= (int) rows.size())
            return;
        const auto info = manager.all()[(size_t) rows[(size_t) last]];
        if (manager.load (info) && onLoaded)
            onLoaded (info);
    }

    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override
    {
        if (onClose) onClose();
    }

    PresetManager& manager;
    juce::StringArray categoryNames;
    juce::OwnedArray<juce::TextButton> categoryButtons, kindButtons;
    juce::TextButton closeButton;
    juce::TextEditor search;
    juce::ListBox list;
    std::vector<int> rows;
    int categoryIndex = 0, kindIndex = 0;
};
