#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#if defined (ADIO_HAS_RIGHTEOUS) && ADIO_HAS_RIGHTEOUS
 #include "BinaryData.h"
#endif

// Soft-Stil: runde Formen, ruhige dunkle Flächen, Cyan als Hauptakzent, Orange als Zweitakzent.
namespace ui
{
inline const juce::Colour kBg      { 0xff1b1612 };   // dunkles Nussholz
inline const juce::Colour kPanel   { 0xff2a221c };   // Gehaeuse
inline const juce::Colour kPanel2  { 0xff3d3027 };   // Vertiefungen
inline const juce::Colour kText    { 0xffffefd2 };   // Creme
inline const juce::Colour kDim     { 0xffb39c80 };   // warmes Beige
inline const juce::Colour kAccent  { 0xffff9a3d };   // Bernstein (Hauptakzent)
inline const juce::Colour kAccent2 { 0xff19e6ff };   // Cyan (Zukunft)
inline const juce::Colour kCream   { 0xfffff1d6 };
inline const juce::Colour kRed     { 0xffff5e3a };
inline const juce::Colour kYellow  { 0xffffd23f };
inline const juce::Colour kWood1   { 0xff6b3f22 };
inline const juce::Colour kWood2   { 0xff3f2412 };

inline juce::Font font (float size, bool bold = false)
{
    auto o = juce::FontOptions (size);
    if (bold)
        o = o.withStyle ("Bold");
    return juce::Font (o);
}

// Schrift für das Logo: Righteous, falls Assets/Righteous-Regular.ttf vorhanden ist, sonst eine kräftige Standardschrift
inline juce::Font logoFont (float size, float kerning)
{
#if defined (ADIO_HAS_RIGHTEOUS) && ADIO_HAS_RIGHTEOUS
    static juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (BinaryData::RighteousRegular_ttf,
                                                                              (size_t) BinaryData::RighteousRegular_ttfSize);
    if (face != nullptr)
        return juce::Font (juce::FontOptions (face).withHeight (size).withKerningFactor (kerning));
#endif
    return juce::Font (juce::FontOptions (size).withStyle ("Bold").withKerningFactor (kerning));
}

// Logo wie im 70er-Entwurf: Bögen und Balken, daneben ADIO (Verlauf), MACHINE (Creme) und drei Streifen
inline void drawLogo (juce::Graphics& g, juce::Rectangle<float> area)
{
    // Zeichen: Bögen und Balken (Entwurf 200 x 150)
    const float sc = 0.34f;
    const float ox = area.getX(), oy = area.getCentreY() - 75.0f * sc;
    const float cx = ox + 100.0f * sc, cy = oy + 96.0f * sc;
    const juce::Colour cols[] = { kRed, kAccent, kYellow, kAccent2 };
    const float radii[] = { 80.0f, 62.0f, 44.0f, 26.0f };
    for (int i = 0; i < 4; ++i)
    {
        juce::Path arc;
        arc.addCentredArc (cx, cy, radii[i] * sc, radii[i] * sc, 0.0f, -juce::MathConstants<float>::halfPi,
                           juce::MathConstants<float>::halfPi, true);
        g.setColour (cols[i]);
        g.strokePath (arc, juce::PathStrokeType (14.0f * sc, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const float barW[] = { 160.0f, 110.0f, 60.0f }, barY[] = { 112.0f, 126.0f, 140.0f }, barA[] = { 0.85f, 0.6f, 0.4f };
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (cols[i].withAlpha (barA[i]));
        g.fillRoundedRectangle (cx - barW[i] * 0.5f * sc, oy + barY[i] * sc, barW[i] * sc, 8.0f * sc, 1.4f);
    }

    // Schriftzug rechts vom Zeichen
    const float tx = ox + 200.0f * sc + 14.0f;
    const float tw = area.getRight() - tx;
    g.setColour (kCream);
    g.setFont (logoFont (38.0f, 0.12f));
    g.drawText ("ADIO", juce::Rectangle<float> (tx, area.getY(), tw, 40.0f), juce::Justification::centredLeft, false);
    g.setGradientFill (juce::ColourGradient (kAccent, tx, 0.0f, kYellow, tx + tw * 0.6f, 0.0f, false));
    g.setFont (logoFont (15.0f, 0.42f));
    g.drawText ("MACHINE", juce::Rectangle<float> (tx + 2.0f, area.getY() + 40.0f, tw, 18.0f), juce::Justification::centredLeft, false);
}
} // namespace ui

class SoftLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SoftLookAndFeel()
    {
        using namespace ui;
        setColourScheme ({ kBg, kPanel, kPanel, kPanel2, kText, kAccent, kBg, kAccent, kText });

        setColour (juce::Label::textColourId, kText);
        setColour (juce::Slider::textBoxTextColourId, kDim);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, kAccent.withAlpha (0.4f));
        setColour (juce::TextEditor::backgroundColourId, kPanel2);
        setColour (juce::TextEditor::textColourId, kText);
        setColour (juce::TextEditor::highlightColourId, kAccent.withAlpha (0.35f));
        setColour (juce::TextEditor::highlightedTextColourId, kText);
        setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::focusedOutlineColourId, kAccent);
        setColour (juce::CaretComponent::caretColourId, kAccent);
        setColour (juce::ComboBox::textColourId, kText);
        setColour (juce::PopupMenu::backgroundColourId, kPanel);
        setColour (juce::PopupMenu::textColourId, kText);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccent.withAlpha (0.25f));
        setColour (juce::PopupMenu::highlightedTextColourId, kText);
        setColour (juce::TextButton::buttonColourId, kPanel2);
        setColour (juce::TextButton::buttonOnColourId, kAccent);
        setColour (juce::TextButton::textColourOffId, kText);
        setColour (juce::TextButton::textColourOnId, kBg);
        setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ScrollBar::thumbColourId, kPanel2.brighter (0.3f));
    }

    // ------------------------------------------------------------------ Schrift
    juce::Font getLabelFont (juce::Label& l) override
    {
        if (dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr)
            return ui::font (10.5f);
        return l.getFont();
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return ui::font (12.5f); }
    juce::Font getPopupMenuFont() override { return ui::font (13.5f); }
    juce::Font getTextButtonFont (juce::TextButton&, int height) override { return ui::font (juce::jmin (13.0f, (float) height * 0.5f), true); }

    // ------------------------------------------------------------------ Drehregler
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace ui;
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (2.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const float arcR = r - 1.5f;
        const float thickness = juce::jmax (2.5f, r * 0.13f);

        juce::Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (kPanel2);
        g.strokePath (track, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float zero = bipolar ? (float) s.valueToProportionOfLength (0.0) : 0.0f;
        const float a0 = startAngle + zero * (endAngle - startAngle);
        const float from = juce::jmin (a0, angle), to = juce::jmax (a0, angle);
        if (to - from > 0.01f)
        {
            juce::Path value;
            value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, from, to, true);
            g.setColour (s.isEnabled() ? kAccent : kDim);
            g.strokePath (value, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float kr = r - thickness - 3.0f;
        if (kr > 4.0f)
        {
            g.setGradientFill (juce::ColourGradient (kPanel2.brighter (0.25f), c.x, c.y - kr, kPanel2.darker (0.3f), c.x, c.y + kr, false));
            g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);

            g.setColour (kBg.withAlpha (0.55f));
            g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.2f);
            // Zeigerstrich wie bei alten Geraeten
            juce::Path pointer;
            pointer.addRoundedRectangle (-1.6f, -kr + 2.0f, 3.2f, kr * 0.52f, 1.5f);
            g.setColour (kCream);
            g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
        }
    }

    // ------------------------------------------------------------------ Waagerechter Regler
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float, float, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        using namespace ui;
        if (style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, 0, 0, style, s);
            return;
        }

        const float cy = (float) y + (float) height * 0.5f;
        const juce::Rectangle<float> track ((float) x + 4.0f, cy - 2.0f, (float) width - 8.0f, 4.0f);
        g.setColour (kPanel2);
        g.fillRoundedRectangle (track, 2.0f);

        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float zeroX = bipolar ? track.getX() + (float) s.valueToProportionOfLength (0.0) * track.getWidth() : track.getX();
        const float left = juce::jmin (zeroX, sliderPos), right = juce::jmax (zeroX, sliderPos);
        g.setColour (kAccent);
        g.fillRoundedRectangle (juce::Rectangle<float> (left, cy - 2.0f, right - left, 4.0f), 2.0f);

        g.setColour (kCream);
        g.fillEllipse (sliderPos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
    }

    // ------------------------------------------------------------------ Schalter (Pillen)
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        using namespace ui;
        const auto r = b.getLocalBounds().toFloat();
        const float h = 16.0f, w = 22.0f;
        const bool on = b.getToggleState();
        const juce::Rectangle<float> led (r.getX() + 3.0f, r.getCentreY() - 6.0f, 12.0f, 12.0f);
        if (on)
        {
            g.setColour (kAccent.withAlpha (0.25f));
            g.fillEllipse (led.expanded (4.0f));
        }
        g.setGradientFill (juce::ColourGradient (on ? kYellow : kPanel2.darker (0.2f), led.getCentreX(), led.getY(),
                                                 on ? kRed : kPanel2, led.getCentreX(), led.getBottom(), false));
        g.fillEllipse (led);
        g.setColour (kBg);
        g.drawEllipse (led, 1.0f);
        (void) h; (void) highlighted;

        g.setColour (on ? kText : kDim);
        g.setFont (font (12.0f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (w + 8.0f), juce::Justification::centredLeft, true);
    }

    // ------------------------------------------------------------------ Knöpfe
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto colour = bg;
        if (highlighted) colour = colour.brighter (0.12f);
        if (down) colour = colour.darker (0.15f);
        g.setColour (colour);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    }

    // ------------------------------------------------------------------ Auswahlfeld
    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace ui;
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
        g.setColour (box.isEnabled() ? kPanel2 : kPanel2.darker());
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);

        const float ax = (float) width - 16.0f, ay = (float) height * 0.5f;
        juce::Path arrow;
        arrow.addTriangle (ax - 3.5f, ay - 2.0f, ax + 3.5f, ay - 2.0f, ax, ay + 2.5f);
        g.setColour (kDim);
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 1, box.getWidth() - 30, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    // ------------------------------------------------------------------ Textfelder
    void fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& e) override
    {
        g.setColour (e.findColour (juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle (0.0f, 0.0f, (float) width, (float) height, (float) height * 0.5f);
    }

    void drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& e) override
    {
        if (e.hasKeyboardFocus (true) && ! e.isReadOnly())
        {
            g.setColour (e.findColour (juce::TextEditor::focusedOutlineColourId));
            g.drawRoundedRectangle (1.0f, 1.0f, (float) width - 2.0f, (float) height - 2.0f, (float) height * 0.5f - 1.0f, 1.5f);
        }
    }
};
