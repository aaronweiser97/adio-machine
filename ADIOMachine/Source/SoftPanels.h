#pragma once

#include <cmath>

#include "ParamIDs.h"
#include "UIComponents.h"
#include "Wavetables.h"

// Anzeigen und Karten für die Hauptansicht (Soft-Layout im 70er-Look)
namespace ui
{
inline float rawParam (juce::AudioProcessorValueTreeState& s, const juce::String& id, float fallback = 0.0f)
{
    if (auto* v = s.getRawParameterValue (id))
        return v->load();
    return fallback;
}

// Basis für Anzeigen: dunkle Vertiefung, wird 15-mal pro Sekunde aktualisiert
class DisplayBase : public juce::Component, protected juce::Timer
{
public:
    explicit DisplayBase (juce::AudioProcessorValueTreeState& s) : apvts (s) { startTimerHz (15); }
    ~DisplayBase() override { stopTimer(); }

    void paint (juce::Graphics& g) final
    {
        auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (kBg.darker (0.4f), 0.0f, 0.0f, kBg, 0.0f, r.getHeight(), false));
        g.fillRoundedRectangle (r, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (r.reduced (0.5f), 14.0f, 1.0f);
        draw (g, r.reduced (10.0f, 8.0f));
    }

protected:
    virtual void draw (juce::Graphics&, juce::Rectangle<float> area) = 0;
    void timerCallback() override { if (isShowing()) repaint(); }
    float p (const juce::String& id, float fb = 0.0f) const { return rawParam (apvts, id, fb); }
    juce::AudioProcessorValueTreeState& apvts;
};

// Wavetable als gestapelte Wellenformen, aktueller Frame hervorgehoben
class WavetableDisplay : public DisplayBase
{
public:
    WavetableDisplay (juce::AudioProcessorValueTreeState& s, const adio::id::OscIds& ids)
        : DisplayBase (s), waveId (ids.wave), posId (ids.pos), onId (ids.on) {}

protected:
    void draw (juce::Graphics& g, juce::Rectangle<float> a) override
    {
        const auto& bank = adio::WavetableBank::get();
        const auto& table = bank.at (juce::jlimit (0, bank.size() - 1, (int) p (waveId)));
        const int nf = table.numFrames();
        const int rows = 10;
        const float step = (a.getHeight() - 12.0f) / (float) (rows - 1);
        const float amp = juce::jmax (4.0f, step * 1.5f);
        const float pos = juce::jlimit (0.0f, 1.0f, p (posId));
        const int active = (int) std::lround (pos * (float) (rows - 1));
        const bool on = p (onId, 1.0f) > 0.5f;

        auto drawFrame = [&] (int i, juce::Colour colour, float width)
        {
            const int frame = juce::jlimit (0, nf - 1, (int) std::lround ((float) i / (float) (rows - 1) * (float) (nf - 1)));
            const float* cyc = table.cycle (frame, 3);
            const float base = a.getY() + 8.0f + (float) i * step;
            juce::Path path;
            for (float x = 0.0f; x <= a.getWidth(); x += 3.0f)
            {
                float ph = x / a.getWidth() * 2.0f;
                ph -= std::floor (ph);
                const float y = base - cyc[(int) (ph * (float) adio::Wavetable::kSize)] * amp;
                if (x == 0.0f) path.startNewSubPath (a.getX() + x, y); else path.lineTo (a.getX() + x, y);
            }
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };

        for (int i = 0; i < rows; ++i)
            if (i != active)
                drawFrame (i, kYellow.withAlpha (on ? 0.18f + 0.045f * (float) i : 0.08f), 1.1f);
        drawFrame (active, on ? kAccent : kDim, 2.4f);
    }

private:
    juce::String waveId, posId, onId;
};

// Filterkurve (Näherung aus Typ, Cutoff, Resonanz)
class FilterDisplay : public DisplayBase
{
public:
    FilterDisplay (juce::AudioProcessorValueTreeState& s, const adio::id::FilterIds& ids)
        : DisplayBase (s), typeId (ids.type), cutoffId (ids.cutoff), resId (ids.res), onId (ids.on) {}

protected:
    static float magnitudeDb (int type, float x, float res)
    {
        const float q = juce::jmax (0.0f, res - 0.7f);
        float mag = 1.0f;
        switch (type)
        {
            case 0: case 5: mag = 1.0f / std::sqrt (1.0f + std::pow (x, 4.0f)); break;           // 12 dB Tiefpass
            case 1: case 4: mag = 1.0f / std::sqrt (1.0f + std::pow (x, 8.0f)); break;           // 24 dB Tiefpass
            case 2:         mag = 1.0f / std::sqrt (1.0f + std::pow (1.0f / x, 4.0f)); break;     // Hochpass
            default:        mag = 1.0f / std::sqrt (1.0f + 4.0f * (x - 1.0f / x) * (x - 1.0f / x)); break; // Bandpass
        }
        float db = 20.0f * std::log10 (juce::jmax (1.0e-5f, mag));
        const float lg = std::log2 (x);
        db += juce::jmin (18.0f, q * 3.0f) * std::exp (-lg * lg * 9.0f);
        return db;
    }

    void draw (juce::Graphics& g, juce::Rectangle<float> a) override
    {
        const int type = (int) p (typeId);
        const float fc = p (cutoffId, 1000.0f), res = p (resId, 0.7f);
        const bool on = p (onId, 1.0f) > 0.5f;

        g.setColour (juce::Colours::white.withAlpha (0.07f));
        const float zeroY = a.getY() + a.getHeight() * (18.0f / 66.0f);
        g.drawHorizontalLine ((int) zeroY, a.getX(), a.getRight());

        juce::Path line, fill;
        for (float x = 0.0f; x <= a.getWidth(); x += 2.0f)
        {
            const float f = 20.0f * std::pow (1000.0f, x / a.getWidth());
            const float db = juce::jlimit (-48.0f, 18.0f, magnitudeDb (type, f / fc, res));
            const float y = a.getY() + (18.0f - db) / 66.0f * a.getHeight();
            if (x == 0.0f) { line.startNewSubPath (a.getX(), y); fill.startNewSubPath (a.getX(), a.getBottom()); fill.lineTo (a.getX(), y); }
            else { line.lineTo (a.getX() + x, y); fill.lineTo (a.getX() + x, y); }
        }
        fill.lineTo (a.getRight(), a.getBottom());
        fill.closeSubPath();
        g.setColour ((on ? kAccent : kDim).withAlpha (0.16f));
        g.fillPath (fill);
        g.setColour (on ? kAccent : kDim);
        g.strokePath (line, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    juce::String typeId, cutoffId, resId, onId;
};

// Hüllkurvenform
class EnvDisplay : public DisplayBase
{
public:
    EnvDisplay (juce::AudioProcessorValueTreeState& s, int envIndex)
        : DisplayBase (s), n (envIndex) {}

protected:
    void draw (juce::Graphics& g, juce::Rectangle<float> a) override
    {
        auto norm = [] (float t) { return std::pow (juce::jlimit (0.001f, 8.0f, t) / 8.0f, 0.4f); };
        const float nA = norm (p (juce::String (adio::id::envId (n, "attack")), 0.01f));
        const float nD = norm (p (juce::String (adio::id::envId (n, "decay")), 0.3f));
        const float nR = norm (p (juce::String (adio::id::envId (n, "release")), 0.2f));
        const float sus = juce::jlimit (0.0f, 1.0f, p (juce::String (adio::id::envId (n, "sustain")), 0.7f));
        const float nS = 0.35f * (nA + nD + nR) + 0.1f;
        const float total = nA + nD + nS + nR;
        const float sx = a.getWidth() / total;
        const float top = a.getY() + 4.0f, bottom = a.getBottom() - 2.0f;
        const float ys = bottom - sus * (bottom - top);

        float x = a.getX();
        juce::Path line, fill;
        line.startNewSubPath (x, bottom);
        fill.startNewSubPath (x, bottom);
        auto to = [&] (float dx, float y) { x += dx * sx; line.lineTo (x, y); fill.lineTo (x, y); };
        to (nA, top);
        to (nD, ys);
        to (nS, ys);
        to (nR, bottom);
        fill.closeSubPath();
        g.setColour (kAccent.withAlpha (0.16f));
        g.fillPath (fill);
        g.setColour (kAccent);
        g.strokePath (line, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    int n;
};

// LFO-Form
class LfoDisplay : public DisplayBase
{
public:
    LfoDisplay (juce::AudioProcessorValueTreeState& s, int lfoIndex) : DisplayBase (s), n (lfoIndex) {}

protected:
    void draw (juce::Graphics& g, juce::Rectangle<float> a) override
    {
        const int shape = (int) p (juce::String (adio::id::lfoId (n, "shape")));
        static const float rnd[] = { 0.7f, -0.4f, 0.2f, -0.9f, 0.5f, -0.1f, 0.85f, -0.6f };
        const float mid = a.getCentreY(), amp = a.getHeight() * 0.42f;

        juce::Path path;
        for (float x = 0.0f; x <= a.getWidth(); x += 2.0f)
        {
            const float t = x / a.getWidth() * 2.0f;                 // zwei Perioden
            const float ph = t - std::floor (t);
            float v = 0.0f;
            switch (shape)
            {
                case 0: v = std::sin (ph * 6.2831853f); break;
                case 1: v = 1.0f - 4.0f * std::abs (ph - 0.5f); break;
                case 2: v = 2.0f * ph - 1.0f; break;
                case 3: v = ph < 0.5f ? 1.0f : -1.0f; break;
                case 4: v = rnd[(int) (t * 4.0f) % 8]; break;
                default:
                {
                    const float u = t * 4.0f; const int i = (int) u; const float f = u - (float) i;
                    const float s = f * f * (3.0f - 2.0f * f);
                    v = rnd[i % 8] * (1.0f - s) + rnd[(i + 1) % 8] * s;
                    break;
                }
            }
            const float y = mid - v * amp;
            if (x == 0.0f) path.startNewSubPath (a.getX(), y); else path.lineTo (a.getX() + x, y);
        }
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawHorizontalLine ((int) mid, a.getX(), a.getRight());
        g.setColour (kAccent);
        g.strokePath (path, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    int n;
};

// Anzeige oben, Regler unten
class PanelBody : public juce::Component
{
public:
    PanelBody (juce::AudioProcessorValueTreeState& s, std::unique_ptr<juce::Component> disp)
        : apvts (s), display (std::move (disp))
    {
        addAndMakeVisible (*display);
    }

    void addKnob (const juce::String& id, const juce::String& label)
    {
        knobs.push_back (std::make_unique<KnobControl> (apvts, id, label));
        addAndMakeVisible (*knobs.back());
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto row = r.removeFromBottom (76);
        const int w = row.getWidth() / juce::jmax (1, (int) knobs.size());
        for (auto& k : knobs)
            k->setBounds (row.removeFromLeft (w));
        r.removeFromBottom (6);
        display->setBounds (r);
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    std::unique_ptr<juce::Component> display;
    std::vector<std::unique_ptr<KnobControl>> knobs;
};

// Große Karte: Titel mit Streifen, optional LED-Schalter und Auswahlfeld, Inhalt, optional Umschalter
class CardPanel : public juce::Component
{
public:
    CardPanel (const juce::String& panelTitle, juce::AudioProcessorValueTreeState& s) : title (panelTitle), apvts (s) {}

    void addPower (const juce::String& id)
    {
        power = std::make_unique<ToggleControl> (apvts, id, juce::String());
        addAndMakeVisible (*power);
    }

    void addHeaderChoice (const juce::String& id)
    {
        headerChoice = std::make_unique<ChoiceControl> (apvts, id, juce::String());
        addAndMakeVisible (*headerChoice);
    }

    PanelBody* addBody (std::unique_ptr<PanelBody> body, const juce::String& pillText = {})
    {
        auto* raw = body.get();
        addChildComponent (*raw);
        raw->setVisible (bodies.empty());
        bodies.push_back (std::move (body));

        if (pillText.isNotEmpty())
        {
            const int index = (int) bodies.size() - 1;
            auto b = std::make_unique<juce::TextButton>();
            b->setButtonText (pillText);
            b->setClickingTogglesState (true);
            b->setRadioGroupId (group);
            b->setToggleState (index == 0, juce::dontSendNotification);
            b->onClick = [this, index]
            {
                for (size_t i = 0; i < bodies.size(); ++i)
                    bodies[i]->setVisible ((int) i == index);
            };
            addAndMakeVisible (*b);
            pills.push_back (std::move (b));
        }
        resized();
        return raw;
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (kPanel.brighter (0.09f), 0.0f, 0.0f, kPanel.darker (0.15f), 0.0f, r.getHeight(), false));
        g.fillRoundedRectangle (r, 24.0f);
        g.setColour (kAccent.withAlpha (0.06f));
        g.drawRoundedRectangle (r.reduced (0.5f), 24.0f, 1.0f);

        float x = power != nullptr ? 40.0f : 18.0f;
        const juce::Colour stripes[] = { kRed, kAccent, kYellow, kAccent2 };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (stripes[i]);
            g.fillRoundedRectangle (x + 5.0f * (float) i, 17.0f, 3.5f, 14.0f, 1.5f);
        }
        g.setColour (kText);
        g.setFont (font (13.0f, true));
        g.drawText (title.toUpperCase(), juce::Rectangle<int> ((int) x + 26, 12, 140, 24), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16, 12);
        auto header = r.removeFromTop (30);
        if (power != nullptr)
            power->setBounds (header.removeFromLeft (24).withSizeKeepingCentre (24, 24).translated (-2, 0));
        if (headerChoice != nullptr)
            headerChoice->setBounds (header.removeFromRight (150));
        for (int i = (int) pills.size() - 1; i >= 0; --i)
            pills[(size_t) i]->setBounds (header.removeFromRight (40).reduced (3, 1));

        r.removeFromTop (8);
        for (auto& b : bodies)
            b->setBounds (r);
    }

private:
    static int radioGroup() { static int next = 3000; return next++; }

    int group = radioGroup();
    juce::String title;
    juce::AudioProcessorValueTreeState& apvts;
    std::unique_ptr<ToggleControl> power;
    std::unique_ptr<ChoiceControl> headerChoice;
    std::vector<std::unique_ptr<PanelBody>> bodies;
    std::vector<std::unique_ptr<juce::TextButton>> pills;
};
} // namespace ui
