#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>
#include <vector>

#include "SoftLookAndFeel.h"

namespace ui
{
// ---------------------------------------------------------------------------
// Drehregler mit Beschriftung
// ---------------------------------------------------------------------------
class KnobControl : public juce::Component
{
public:
    KnobControl (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text,
                 bool compactStyle = false)
        : compact (compactStyle)
    {
        param = state.getParameter (paramId);

        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (font (11.0f));
        label.setColour (juce::Label::textColourId, kDim);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (compact ? juce::Slider::NoTextBox : juce::Slider::TextBoxBelow, false, 56, 12);
        addAndMakeVisible (slider);

        if (param != nullptr)
        {
            attach = std::make_unique<juce::SliderParameterAttachment> (*param, slider, nullptr);

            const auto range = param->getNormalisableRange();
            const double span = (double) (range.end - range.start);
            const bool isInt = dynamic_cast<juce::AudioParameterInt*> (param) != nullptr;
            const int decimals = isInt ? 0 : (span >= 100.0 ? 0 : (span >= 10.0 ? 1 : 2));
            slider.textFromValueFunction = [decimals] (double v) { return juce::String (v, decimals); };
            slider.updateText();

            if (compact)
                slider.setPopupDisplayEnabled (true, false, nullptr);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (12));
        slider.setBounds (r);
    }

    juce::Label label;
    juce::Slider slider;

private:
    bool compact = false;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::SliderParameterAttachment> attach;
};

// ---------------------------------------------------------------------------
// Waagerechter Regler mit Beschriftung links (für Matrix und Effekte)
// ---------------------------------------------------------------------------
class BarControl : public juce::Component
{
public:
    BarControl (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text,
                bool showValue = false)
    {
        param = state.getParameter (paramId);

        label.setText (text, juce::dontSendNotification);
        label.setFont (font (10.5f));
        label.setColour (juce::Label::textColourId, kDim);
        label.setJustificationType (juce::Justification::centredLeft);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (showValue ? juce::Slider::TextBoxRight : juce::Slider::NoTextBox, false, 44, 16);
        addAndMakeVisible (slider);

        if (param != nullptr)
        {
            attach = std::make_unique<juce::SliderParameterAttachment> (*param, slider, nullptr);
            const auto range = param->getNormalisableRange();
            const double span = (double) (range.end - range.start);
            const int decimals = span >= 100.0 ? 0 : (span >= 10.0 ? 1 : 2);
            slider.textFromValueFunction = [decimals] (double v) { return juce::String (v, decimals); };
            slider.updateText();
            if (! showValue)
                slider.setPopupDisplayEnabled (true, false, nullptr);
        }
    }

    void setLabelText (const juce::String& t) { label.setText (t, juce::dontSendNotification); }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (12));
        slider.setBounds (r);
    }

    juce::Label label;
    juce::Slider slider;

private:
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::SliderParameterAttachment> attach;
};

// ---------------------------------------------------------------------------
// Auswahlfeld (mit optionaler Beschriftung)
// ---------------------------------------------------------------------------
class ChoiceControl : public juce::Component
{
public:
    ChoiceControl (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text)
    {
        param = state.getParameter (paramId);

        label.setText (text, juce::dontSendNotification);
        label.setFont (font (11.0f));
        label.setColour (juce::Label::textColourId, kDim);
        label.setJustificationType (juce::Justification::centredLeft);
        label.setInterceptsMouseClicks (false, false);
        addChildComponent (label);
        label.setVisible (text.isNotEmpty());
        hasLabel = text.isNotEmpty();

        addAndMakeVisible (combo);
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            combo.addItemList (choice->choices, 1);
            attach = std::make_unique<juce::ComboBoxParameterAttachment> (*param, combo, nullptr);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        if (hasLabel)
            label.setBounds (r.removeFromTop (14).reduced (6, 0));
        combo.setBounds (r.withSizeKeepingCentre (r.getWidth() - 4, juce::jmin (26, r.getHeight())));
    }

    juce::Label label;
    juce::ComboBox combo;

private:
    bool hasLabel = false;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ComboBoxParameterAttachment> attach;
};

// ---------------------------------------------------------------------------
// Schalter
// ---------------------------------------------------------------------------
class ToggleControl : public juce::Component
{
public:
    ToggleControl (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text)
    {
        param = state.getParameter (paramId);
        button.setButtonText (text);
        addAndMakeVisible (button);
        if (param != nullptr)
            attach = std::make_unique<juce::ButtonParameterAttachment> (*param, button, nullptr);
    }

    void resized() override { button.setBounds (getLocalBounds()); }

    juce::ToggleButton button;

private:
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ButtonParameterAttachment> attach;
};

// ---------------------------------------------------------------------------
// Fläche mit Titel und einfachem Raster
// ---------------------------------------------------------------------------
class ControlPanel : public juce::Component
{
public:
    ControlPanel (const juce::String& panelTitle, int numColumns, juce::AudioProcessorValueTreeState& state)
        : title (panelTitle), cols (numColumns), apvts (state)
    {
    }

    KnobControl* knob (const juce::String& id, const juce::String& text, bool compact = false, int span = 1)
    {
        auto* c = new KnobControl (apvts, id, text, compact);
        place (c, span, compact ? 56 : 64);
        return c;
    }

    ChoiceControl* choice (const juce::String& id, const juce::String& text, int span = 1)
    {
        auto* c = new ChoiceControl (apvts, id, text);
        place (c, span, text.isNotEmpty() ? 42 : 30);
        return c;
    }

    ToggleControl* toggle (const juce::String& id, const juce::String& text, int span = 1)
    {
        auto* c = new ToggleControl (apvts, id, text);
        place (c, span, 30);
        return c;
    }

    void newRow() { breakNext = true; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (kPanel.brighter (0.08f), 0.0f, 0.0f, kPanel.darker (0.12f), 0.0f, r.getHeight(), false));
        g.fillRoundedRectangle (r, 18.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (r.reduced (0.5f), 18.0f, 1.0f);

        if (title.isNotEmpty())
        {
            // vier kleine Streifen wie im Logo
            const juce::Colour stripes[] = { kRed, kAccent, kYellow, kAccent2 };
            for (int i = 0; i < 4; ++i)
            {
                g.setColour (stripes[i]);
                g.fillRoundedRectangle (16.0f + 5.0f * (float) i, 11.0f, 3.5f, 11.0f, 1.5f);
            }
            g.setColour (kText);
            g.setFont (font (11.5f, true));
            g.drawText (title.toUpperCase(), juce::Rectangle<int> (42, 6, getWidth() - 56, 22), juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8, 8);
        if (title.isNotEmpty())
            area.removeFromTop (22);

        const int colW = area.getWidth() / juce::jmax (1, cols);
        int col = 0, y = area.getY(), rowH = 0;
        for (auto& it : items)
        {
            if (it.breakBefore || col + it.span > cols)
            {
                y += rowH;
                rowH = 0;
                col = 0;
            }
            it.comp->setBounds (area.getX() + col * colW, y, it.span * colW, it.height);
            col += it.span;
            rowH = juce::jmax (rowH, it.height);
        }
    }

private:
    struct Item { juce::Component* comp; int span; int height; bool breakBefore; };

    void place (juce::Component* c, int span, int height)
    {
        owned.emplace_back (c);
        addAndMakeVisible (c);
        items.push_back ({ c, span, height, breakNext });
        breakNext = false;
    }

    juce::String title;
    int cols;
    juce::AudioProcessorValueTreeState& apvts;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Item> items;
    bool breakNext = false;
};
} // namespace ui
