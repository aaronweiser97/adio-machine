#include "PluginEditor.h"

#include "Effects.h"
#include "ParamIDs.h"
#include "Modulation.h"

using namespace ui;

namespace
{
// Eine Zeile der Mod-Matrix: Quelle, Ziel, Stärke
class MatrixRow : public juce::Component
{
public:
    MatrixRow (juce::AudioProcessorValueTreeState& s, int slot)
        : src (s, juce::String (adio::id::modId (slot, "src")), {}),
          dst (s, juce::String (adio::id::modId (slot, "dst")), {}),
          amt (s, juce::String (adio::id::modId (slot, "amt")), {}, true)
    {
        number.setText (juce::String (slot), juce::dontSendNotification);
        number.setFont (font (11.0f));
        number.setColour (juce::Label::textColourId, kDim);
        number.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (number);
        addAndMakeVisible (src);
        addAndMakeVisible (dst);
        addAndMakeVisible (amt);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        number.setBounds (r.removeFromLeft (24));
        src.setBounds (r.removeFromLeft (juce::jmax (90, r.getWidth() / 4)));
        dst.setBounds (r.removeFromLeft (juce::jmax (100, r.getWidth() / 3)));
        amt.setBounds (r.reduced (6, 0));
    }

private:
    juce::Label number;
    ChoiceControl src, dst;
    BarControl amt;
};

class MatrixPage : public juce::Component
{
public:
    explicit MatrixPage (juce::AudioProcessorValueTreeState& s)
    {
        for (int i = 1; i <= adio::kNumModSlots; ++i)
        {
            rows.push_back (std::make_unique<MatrixRow> (s, i));
            content.addAndMakeVisible (*rows.back());
        }
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (8);
        addAndMakeVisible (viewport);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (kPanel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 18.0f);
    }

    void resized() override
    {
        viewport.setBounds (getLocalBounds().reduced (8, 10));
        const int w = viewport.getMaximumVisibleWidth();
        const int colW = w / 2;
        const int rowH = 32;
        const int perCol = (int) rows.size() / 2;
        content.setSize (w, perCol * rowH + 4);
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const int col = (int) i / perCol, row = (int) i % perCol;
            rows[i]->setBounds (col * colW + 6, row * rowH + 2, colW - 12, rowH - 4);
        }
    }

private:
    juce::Component content;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<MatrixRow>> rows;
};

// Ein Effekt-Slot: Typ, An/Aus, Mix und vier Regler, deren Namen vom Typ abhängen
class FxRow : public juce::Component, private juce::Timer
{
public:
    FxRow (juce::AudioProcessorValueTreeState& s, int slot)
        : type (s, juce::String (adio::id::fxId (slot, "type")), {}),
          on (s, juce::String (adio::id::fxId (slot, "on")), {}),
          mix (s, juce::String (adio::id::fxId (slot, "mix")), "Mix")
    {
        number.setText (juce::String (slot), juce::dontSendNotification);
        number.setFont (font (11.0f));
        number.setColour (juce::Label::textColourId, kDim);
        number.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (number);
        addAndMakeVisible (type);
        addAndMakeVisible (on);
        addAndMakeVisible (mix);
        for (int k = 0; k < 4; ++k)
        {
            params.push_back (std::make_unique<BarControl> (s, juce::String (adio::id::fxId (slot, ("p" + std::to_string (k + 1)).c_str())), "-"));
            addAndMakeVisible (*params.back());
        }
        updateLabels();
        startTimerHz (6);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        number.setBounds (r.removeFromLeft (24));
        type.setBounds (r.removeFromLeft (116));
        on.setBounds (r.removeFromLeft (44).reduced (0, 8));
        const int w = r.getWidth() / 5;
        mix.setBounds (r.removeFromLeft (w).reduced (8, 0));
        for (auto& p : params)
            p->setBounds (r.removeFromLeft (w).reduced (8, 0));
    }

private:
    void timerCallback() override { updateLabels(); }

    void updateLabels()
    {
        const int t = type.combo.getSelectedItemIndex();
        if (t == lastType)
            return;
        lastType = t;
        for (int k = 0; k < 4; ++k)
        {
            params[(size_t) k]->setLabelText (adio::fxParamName (t, k));
            params[(size_t) k]->setVisible (t > 0);
        }
        mix.setVisible (t > 0);
    }

    int lastType = -2;
    juce::Label number;
    ChoiceControl type;
    ToggleControl on;
    BarControl mix;
    std::vector<std::unique_ptr<BarControl>> params;
};

class FxPage : public juce::Component
{
public:
    explicit FxPage (juce::AudioProcessorValueTreeState& s)
    {
        for (int i = 1; i <= adio::kNumFxSlots; ++i)
        {
            rows.push_back (std::make_unique<FxRow> (s, i));
            content.addAndMakeVisible (*rows.back());
        }
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (8);
        addAndMakeVisible (viewport);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (kPanel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 18.0f);
    }

    void resized() override
    {
        viewport.setBounds (getLocalBounds().reduced (8, 10));
        const int w = viewport.getMaximumVisibleWidth();
        const int rowH = 46;
        content.setSize (w, (int) rows.size() * rowH + 4);
        for (size_t i = 0; i < rows.size(); ++i)
            rows[i]->setBounds (10, (int) i * rowH + 2, w - 20, rowH - 4);
    }

private:
    juce::Component content;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<FxRow>> rows;
};
// Chip: LED plus Effekt-Typ
class FxChip : public juce::Component
{
public:
    FxChip (juce::AudioProcessorValueTreeState& s, int slot)
        : on (s, juce::String (adio::id::fxId (slot, "on")), {}),
          type (s, juce::String (adio::id::fxId (slot, "type")), {})
    {
        addAndMakeVisible (on);
        addAndMakeVisible (type);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        on.setBounds (r.removeFromLeft (26));
        type.setBounds (r);
    }
private:
    ToggleControl on;
    ChoiceControl type;
};

// Dritte Karte der unteren Reihe: erste Mod-Slots und Effektkette
class ModFxPanel : public juce::Component
{
public:
    explicit ModFxPanel (juce::AudioProcessorValueTreeState& s)
    {
        for (int i = 1; i <= 4; ++i)
        {
            rows.push_back (std::make_unique<MatrixRow> (s, i));
            addAndMakeVisible (*rows.back());
        }
        for (int i = 1; i <= 4; ++i)
        {
            chips.push_back (std::make_unique<FxChip> (s, i));
            addAndMakeVisible (*chips.back());
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (kPanel.brighter (0.09f), 0.0f, 0.0f, kPanel.darker (0.15f), 0.0f, r.getHeight(), false));
        g.fillRoundedRectangle (r, 24.0f);
        g.setColour (kAccent.withAlpha (0.06f));
        g.drawRoundedRectangle (r.reduced (0.5f), 24.0f, 1.0f);

        const juce::Colour stripes[] = { kRed, kAccent, kYellow, kAccent2 };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (stripes[i]);
            g.fillRoundedRectangle (18.0f + 5.0f * (float) i, 17.0f, 3.5f, 14.0f, 1.5f);
        }
        g.setColour (kText);
        g.setFont (font (13.0f, true));
        g.drawText ("MODULATION", juce::Rectangle<int> (44, 12, 200, 24), juce::Justification::centredLeft);
        g.setColour (kDim);
        g.setFont (font (11.0f));
        g.drawText ("Alle 32 Slots im Reiter Matrix", juce::Rectangle<int> (getWidth() - 216, 12, 200, 24), juce::Justification::centredRight);
        g.setFont (font (11.5f, true));
        g.drawText ("EFFEKTE", juce::Rectangle<int> (18, getHeight() - 70, 80, 18), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 12);
        r.removeFromTop (34);
        auto fxArea = r.removeFromBottom (50);
        fxArea.removeFromTop (20);
        const int cw = fxArea.getWidth() / 4;
        for (auto& c : chips)
            c->setBounds (fxArea.removeFromLeft (cw).reduced (3, 0));
        const int rh = juce::jmin (32, r.getHeight() / 4);
        for (auto& row : rows)
            row->setBounds (r.removeFromTop (rh));
    }

private:
    std::vector<std::unique_ptr<MatrixRow>> rows;
    std::vector<std::unique_ptr<FxChip>> chips;
};
} // namespace

// ---------------------------------------------------------------------------
void ADIOMachineEditor::PageRows::addPanel (int row, float weight, juce::Component* c)
{
    entries.push_back ({ row, weight, c });
    owned.emplace_back (c);
    addAndMakeVisible (c);
}

void ADIOMachineEditor::PageRows::resized()
{
    int numRows = 0;
    for (auto& e : entries)
        numRows = juce::jmax (numRows, e.row + 1);
    if (numRows == 0)
        return;

    const int gap = 12;
    const int rowH = (getHeight() - (numRows - 1) * gap) / numRows;
    for (int row = 0; row < numRows; ++row)
    {
        float total = 0.0f;
        int count = 0;
        for (auto& e : entries)
            if (e.row == row) { total += e.weight; ++count; }

        const float usable = (float) (getWidth() - (count - 1) * gap);
        float x = 0.0f;
        for (auto& e : entries)
        {
            if (e.row != row)
                continue;
            const float w = usable * e.weight / total;
            e.comp->setBounds ((int) x, row * (rowH + gap), (int) w, rowH);
            x += w + (float) gap;
        }
    }
}

// ---------------------------------------------------------------------------
ADIOMachineEditor::ADIOMachineEditor (ADIOMachineProcessor& p)
    : juce::AudioProcessorEditor (&p),
      proc (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&laf);
    auto& s = proc.apvts;

    // ------------------------------------------------------------ Kopf und Prompt
    promptEditor.setFont (font (18.0f));
    promptEditor.setIndents (58, 16);
    promptEditor.setMultiLine (false);
    promptEditor.setReturnKeyStartsNewLine (false);
    promptEditor.setTextToShowWhenEmpty ("Erstelle mir eine Bassline im Stil von Boris Brejcha", kDim);
    promptEditor.onReturnKey = [this] { generate(); };
    addAndMakeVisible (promptEditor);

    createButton.setColour (juce::TextButton::buttonColourId, kAccent2);
    createButton.setColour (juce::TextButton::textColourOffId, kBg);
    createButton.onClick = [this] { generate(); };
    addAndMakeVisible (createButton);

    understoodLabel.setFont (font (12.0f));
    understoodLabel.setColour (juce::Label::textColourId, kDim);
    understoodLabel.setJustificationType (juce::Justification::centred);
    understoodLabel.setText (juce::String::fromUTF8 ("Die KI läuft lokal auf deinem Mac."), juce::dontSendNotification);
    addAndMakeVisible (understoodLabel);

    variantsLabel.setFont (font (13.0f));
    variantsLabel.setColour (juce::Label::textColourId, kDim);
    variantsLabel.setText ("5 Varianten", juce::dontSendNotification);
    variantsLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (variantsLabel);

    for (int i = 0; i < 5; ++i)
    {
        auto& b = variantButtons[i];
        b.setClickingTogglesState (true);
        b.setRadioGroupId (1001);
        b.setVisible (false);
        b.onClick = [this, i] { selectVariant (i); };
        addChildComponent (b);
    }

    presetSubLabel.setFont (font (12.0f));
    presetSubLabel.setColour (juce::Label::textColourId, kDim);
    presetSubLabel.setJustificationType (juce::Justification::centred);
    presetSubLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (presetSubLabel);

    for (auto* b : { &prevButton, &nextButton, &presetNameButton })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        b->setColour (juce::TextButton::textColourOffId, kText);
    }
    prevButton.setColour (juce::TextButton::textColourOffId, kDim);
    nextButton.setColour (juce::TextButton::textColourOffId, kDim);
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    presetNameButton.onClick = [this] { toggleBrowser(); };
    browseButton.onClick = [this] { toggleBrowser(); };
    saveButton.onClick = [this] { savePreset(); };
    for (auto* b : { &prevButton, &nextButton, &presetNameButton, &browseButton, &saveButton })
        addAndMakeVisible (b);

    masterKnob = std::make_unique<KnobControl> (s, adio::id::master, "Master");
    addAndMakeVisible (*masterKnob);

    // ------------------------------------------------------------ Obere Reihe
    auto makeOsc = [&s] (const adio::id::OscIds& id, const juce::String& title)
    {
        auto card = std::make_unique<CardPanel> (title, s);
        card->addPower (id.on);
        card->addHeaderChoice (id.wave);
        auto body = std::make_unique<PanelBody> (s, std::make_unique<WavetableDisplay> (s, id));
        body->addKnob (id.pos, "WT-Pos");
        body->addKnob (id.unison, "Unison");
        body->addKnob (id.uniDetune, "Detune");
        body->addKnob (id.octave, "Oktave");
        body->addKnob (id.level, "Level");
        body->addKnob (id.pan, "Pan");
        card->addBody (std::move (body));
        return card;
    };
    oscACard = makeOsc (adio::id::oscA, "Osc A");
    oscBCard = makeOsc (adio::id::oscB, "Osc B");

    filterCard = std::make_unique<CardPanel> ("Filter", s);
    filterCard->addPower (adio::id::filter1.on);
    filterCard->addHeaderChoice (adio::id::filter1.type);
    {
        auto body = std::make_unique<PanelBody> (s, std::make_unique<FilterDisplay> (s, adio::id::filter1));
        body->addKnob (adio::id::filter1.cutoff, "Cutoff");
        body->addKnob (adio::id::filter1.res, "Resonanz");
        body->addKnob (adio::id::filter1.drive, "Drive");
        body->addKnob (adio::id::filter1.mix, "Mix");
        body->addKnob (adio::id::analogDrive, juce::String::fromUTF8 ("Wärme"));
        body->addKnob (adio::id::analogDrift, "Drift");
        filterCard->addBody (std::move (body));
    }
    for (auto* c : { oscACard.get(), oscBCard.get(), filterCard.get() })
        addAndMakeVisible (c);

    // ------------------------------------------------------------ Untere Reihe, Seite 1: Überblick
    {
        auto page = std::make_unique<PageRows>();

        auto* env = new CardPanel (juce::String::fromUTF8 ("Hüllkurve"), s);
        for (int e = 1; e <= 4; ++e)
        {
            auto body = std::make_unique<PanelBody> (s, std::make_unique<EnvDisplay> (s, e));
            body->addKnob (adio::id::envId (e, "attack"), "Attack");
            body->addKnob (adio::id::envId (e, "decay"), "Decay");
            body->addKnob (adio::id::envId (e, "sustain"), "Sustain");
            body->addKnob (adio::id::envId (e, "release"), "Release");
            env->addBody (std::move (body), juce::String (e));
        }
        page->addPanel (0, 1.0f, env);

        auto* lfo = new CardPanel ("LFO", s);
        for (int l = 1; l <= 4; ++l)
        {
            auto body = std::make_unique<PanelBody> (s, std::make_unique<LfoDisplay> (s, l));
            body->addKnob (adio::id::lfoId (l, "rate"), "Rate");
            body->addKnob (adio::id::lfoId (l, "fade"), "Fade In");
            lfo->addBody (std::move (body), juce::String (l));
        }
        page->addPanel (0, 1.0f, lfo);
        page->addPanel (0, 1.0f, new ModFxPanel (s));
        pages.push_back (std::move (page));
    }

    // Seite 2 und 3: Matrix, Effekte
    pages.push_back (std::make_unique<MatrixPage> (s));
    pages.push_back (std::make_unique<FxPage> (s));

    // Seite 4: Mehr Klang
    {
        auto page = std::make_unique<PageRows>();
        auto extra = [&s] (const adio::id::OscIds& id, const juce::String& title)
        {
            auto* panel = new ControlPanel (title, 3, s);
            panel->choice (id.route, "Ausgang", 2);
            panel->newRow();
            panel->knob (id.semi, "Halbton");
            panel->knob (id.detune, "Fein");
            panel->knob (id.phase, "Phase");
            panel->knob (id.rand, "Zufall");
            panel->knob (id.uniBlend, "Blend");
            panel->knob (id.uniStereo, "Stereo");
            return panel;
        };
        page->addPanel (0, 1.0f, extra (adio::id::oscA, "Osc A mehr"));
        page->addPanel (0, 1.0f, extra (adio::id::oscB, "Osc B mehr"));

        auto* sub = new ControlPanel ("Sub und Rauschen", 3, s);
        sub->toggle (adio::id::subOn, "Sub");
        sub->choice (adio::id::subWave, "Welle", 2);
        sub->newRow();
        sub->knob (adio::id::subOctave, "Oktave");
        sub->knob (adio::id::subLevel, "Level");
        sub->choice (adio::id::subRoute, "Ausgang");
        sub->newRow();
        sub->toggle (adio::id::noiseOn, "Rauschen");
        sub->choice (adio::id::noiseType, "Art", 2);
        sub->newRow();
        sub->knob (adio::id::noiseLevel, "Level");
        sub->knob (adio::id::noisePan, "Pan");
        sub->choice (adio::id::noiseRoute, "Ausgang");
        page->addPanel (0, 1.0f, sub);

        auto* f2 = new ControlPanel ("Filter 2", 3, s);
        f2->toggle (adio::id::filter2.on, "An");
        f2->choice (adio::id::filter2.type, "Typ", 2);
        f2->newRow();
        f2->knob (adio::id::filter2.cutoff, "Cutoff");
        f2->knob (adio::id::filter2.res, "Resonanz");
        f2->knob (adio::id::filter2.drive, "Drive");
        f2->newRow();
        f2->knob (adio::id::filter2.mix, "Mix");
        f2->choice (adio::id::filterRouting, "Routing", 2);
        page->addPanel (0, 1.0f, f2);
        pages.push_back (std::move (page));
    }

    // Seite 5: Spielweise, Arpeggiator, Macros, Analog
    {
        auto page = std::make_unique<PageRows>();
        auto* play = new ControlPanel ("Spielweise", 3, s);
        play->choice (adio::id::voiceMode, "Modus", 3);
        play->newRow();
        play->knob (adio::id::voiceGlide, "Glide");
        play->knob (adio::id::voiceBendUp, "Bend hoch");
        play->knob (adio::id::voiceBendDown, "Bend runter");
        page->addPanel (0, 1.0f, play);

        auto* arp = new ControlPanel ("Arpeggiator", 5, s);
        arp->toggle (adio::id::arpOn, "An");
        arp->choice (adio::id::arpPattern, "Muster", 2);
        arp->choice (adio::id::arpRate, "Tempo", 2);
        arp->newRow();
        arp->knob (adio::id::arpOctaves, "Oktaven");
        arp->knob (adio::id::arpGate, "Gate");
        page->addPanel (0, 1.6f, arp);

        auto* macros = new ControlPanel ("Macros", 4, s);
        for (int m = 1; m <= 4; ++m)
            macros->knob (adio::id::macroId (m), "Macro " + juce::String (m));
        page->addPanel (1, 1.0f, macros);

        auto* analog = new ControlPanel ("Analog-Charakter", 3, s);
        analog->knob (adio::id::analogDrift, "Drift");
        analog->knob (adio::id::analogSpread, "Streuung");
        analog->knob (adio::id::analogDrive, juce::String::fromUTF8 ("Wärme"));
        page->addPanel (1, 0.8f, analog);
        pages.push_back (std::move (page));
    }

    const juce::String tabNames[] = { juce::String::fromUTF8 ("Überblick"), "Matrix", "Effekte", "Mehr Klang", "Spiel und Arp" };
    for (int i = 0; i < 5; ++i)
    {
        tabButtons[i].setButtonText (tabNames[i]);
        tabButtons[i].setClickingTogglesState (true);
        tabButtons[i].setRadioGroupId (1002);
        tabButtons[i].onClick = [this, i] { showTab (i); };
        addAndMakeVisible (tabButtons[i]);
        addChildComponent (*pages[(size_t) i]);
    }
    tabButtons[0].setToggleState (true, juce::dontSendNotification);
    showTab (0);

    // ------------------------------------------------------------ Klaviatur
    keyboard.setAvailableRange (24, 96);
    keyboard.setLowestVisibleKey (24);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, kCream);
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, kBg);
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, kCream.darker (0.25f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, kAccent.withAlpha (0.75f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, kAccent.withAlpha (0.25f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (keyboard);

    // ------------------------------------------------------------ Preset-Browser
    browser = std::make_unique<PresetBrowser> (proc.presets);
    browser->onClose = [this] { browser->setVisible (false); };
    browser->onLoaded = [this] (const PresetManager::Info&) { updatePresetName(); };
    addChildComponent (*browser);

    refreshVariants();
    updatePresetName();

    setResizable (true, true);
    setResizeLimits (1100, 900, 2000, 1400);
    setSize (1360, 920);
}

ADIOMachineEditor::~ADIOMachineEditor()
{
    setLookAndFeel (nullptr);
}

// ---------------------------------------------------------------------------
void ADIOMachineEditor::paint (juce::Graphics& g)
{
    // Hintergrund mit warmem Schein, wie im Soft-Entwurf
    g.fillAll (kBg);
    g.setGradientFill (juce::ColourGradient (kAccent.withAlpha (0.08f), (float) getWidth() * 0.2f, 0.0f,
                                             juce::Colours::transparentBlack, (float) getWidth() * 0.2f, 460.0f, true));
    g.fillRect (getLocalBounds());
    g.setGradientFill (juce::ColourGradient (kAccent2.withAlpha (0.05f), (float) getWidth() * 0.85f, (float) getHeight(),
                                             juce::Colours::transparentBlack, (float) getWidth() * 0.85f, (float) getHeight() - 420.0f, true));
    g.fillRect (getLocalBounds());

    // Holzwangen
    for (int side = 0; side < 2; ++side)
    {
        const int x = side == 0 ? 0 : getWidth() - 10;
        g.setGradientFill (juce::ColourGradient (side == 0 ? kWood1 : kWood2, (float) x, 0.0f,
                                                 side == 0 ? kWood2 : kWood1, (float) x + 10.0f, 0.0f, false));
        g.fillRect (x, 0, 10, getHeight());
    }

    // Logo wie im 70er-Entwurf
    drawLogo (g, juce::Rectangle<float> (32.0f, 8.0f, 290.0f, 70.0f));

    // Prompt: Schein und Funkeln
    {
        auto pb = promptEditor.getBounds().toFloat();
        g.setColour (kAccent2.withAlpha (0.07f));
        g.fillRoundedRectangle (pb.expanded (8.0f), pb.getHeight() * 0.5f + 8.0f);
    }
}

void ADIOMachineEditor::paintOverChildren (juce::Graphics& g)
{
    auto pb = promptEditor.getBounds().toFloat();
    juce::Path star;
    star.addStar ({ pb.getX() + 32.0f, pb.getCentreY() }, 4, 3.0f, 11.0f, 0.0f);
    g.setColour (kAccent2);
    g.fillPath (star);
}

void ADIOMachineEditor::resized()
{
    auto bounds = getLocalBounds().reduced (16, 0);

    // Obere Leiste
    auto top = bounds.removeFromTop (84);
    {
        auto right = top.withTrimmedLeft (top.getWidth() - 270).withSizeKeepingCentre (270, 40);
        saveButton.setBounds (right.removeFromRight (110));
        right.removeFromRight (8);
        browseButton.setBounds (right.removeFromRight (140));

        const int navW = 44 + 220 + 44;
        auto nav = top.withSizeKeepingCentre (navW, 48);
        prevButton.setBounds (nav.removeFromLeft (44));
        nextButton.setBounds (nav.removeFromRight (44));
        presetNameButton.setBounds (nav.removeFromTop (28));
        presetSubLabel.setBounds (nav);
    }

    // Prompt in der Mitte
    bounds.removeFromTop (14);
    {
        const int pw = juce::jmin (800, bounds.getWidth());
        auto row = bounds.removeFromTop (60).withSizeKeepingCentre (pw, 60);
        promptEditor.setBounds (row);
        promptEditor.setBorder (juce::BorderSize<int> (0, 0, 0, 140));
        createButton.setBounds (juce::Rectangle<int> (row.getRight() - 132, row.getY() + 7, 124, 46));
        bounds.removeFromTop (4);
        understoodLabel.setBounds (bounds.removeFromTop (18).withSizeKeepingCentre (pw, 18));
        bounds.removeFromTop (8);

        auto pills = bounds.removeFromTop (44);
        const int bw = 150, gap = 10, labelW = 100;
        const int total = labelW + 5 * (bw + gap);
        pills = pills.withSizeKeepingCentre (juce::jmin (total, pills.getWidth()), 44);
        variantsLabel.setBounds (pills.removeFromLeft (labelW - 10));
        pills.removeFromLeft (10);
        for (int i = 0; i < 5; ++i)
        {
            variantButtons[i].setBounds (pills.removeFromLeft (bw).reduced (0, 0));
            pills.removeFromLeft (gap);
        }
    }
    bounds.removeFromTop (14);

    // Klaviatur unten
    auto bottom = bounds.removeFromBottom (110);
    bottom.removeFromTop (8);
    bottom.removeFromBottom (14);
    masterKnob->setBounds (bottom.removeFromLeft (80));
    bottom.removeFromLeft (8);
    keyboard.setBounds (bottom);
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 43.0f);

    // Obere Reihe: drei Karten
    const int rowAH = 268;
    auto rowA = bounds.removeFromTop (rowAH);
    {
        const int gap = 14;
        const int w = (rowA.getWidth() - 2 * gap) / 3;
        oscACard->setBounds (rowA.removeFromLeft (w));
        rowA.removeFromLeft (gap);
        oscBCard->setBounds (rowA.removeFromLeft (w));
        rowA.removeFromLeft (gap);
        filterCard->setBounds (rowA);
    }

    bounds.removeFromTop (10);
    auto tabRow = bounds.removeFromTop (30);
    for (int i = 0; i < 5; ++i)
        tabButtons[i].setBounds (tabRow.removeFromLeft (124).reduced (3, 0));
    bounds.removeFromTop (8);
    bounds.removeFromBottom (6);
    for (auto& page : pages)
        page->setBounds (bounds);

    // Browser deckt die Karten ab
    auto browserArea = getLocalBounds().reduced (16, 0).withTrimmedTop (250).withTrimmedBottom (126);
    browser->setBounds (browserArea);
}

// ---------------------------------------------------------------------------
void ADIOMachineEditor::generate()
{
    const juce::String text = promptEditor.getText().trim();
    if (text.isEmpty())
        return;

    const auto result = adio::generateFromPrompt (text.toStdString(), 5);

    juce::StringArray lines;
    for (auto& u : result.understood)
        lines.add (juce::String::fromUTF8 (u.c_str()));
    understoodLabel.setText ("Erkannt: " + lines.joinIntoString (juce::String::fromUTF8 ("  ·  ")), juce::dontSendNotification);

    proc.presets.storeGenerated (result.variants);
    refreshVariants();
    if (! variants.empty())
    {
        variantButtons[0].setToggleState (true, juce::dontSendNotification);
        selectVariant (0);
    }
    if (browser->isVisible())
        browser->refresh();
}

void ADIOMachineEditor::refreshVariants()
{
    variants.clear();
    for (auto& info : proc.presets.all())
        if (info.kind == PresetManager::Kind::generated)
            variants.push_back (info);

    std::sort (variants.begin(), variants.end(),
               [] (const PresetManager::Info& a, const PresetManager::Info& b) { return a.file.getFileName() < b.file.getFileName(); });

    for (int i = 0; i < 5; ++i)
    {
        const bool show = i < (int) variants.size();
        variantButtons[i].setVisible (show);
        if (show)
            variantButtons[i].setButtonText (variants[(size_t) i].name);
    }
}

void ADIOMachineEditor::selectVariant (int index)
{
    if (index < 0 || index >= (int) variants.size())
        return;
    proc.presets.load (variants[(size_t) index]);
    updatePresetName();
}

void ADIOMachineEditor::showTab (int index)
{
    for (size_t i = 0; i < pages.size(); ++i)
        pages[i]->setVisible ((int) i == index);
}

void ADIOMachineEditor::updatePresetName()
{
    const auto name = proc.presets.currentName();
    presetNameButton.setButtonText (name);

    juce::String sub = "Preset";
    for (int i = 0; i < (int) variants.size(); ++i)
        if (variants[(size_t) i].name == name)
            sub = "Variante " + juce::String (i + 1) + " von " + juce::String ((int) variants.size());
    if (sub == "Preset")
        for (auto& info : proc.presets.all())
            if (info.name == name)
            {
                sub = info.category + juce::String::fromUTF8 (" · ") + (info.kind == PresetManager::Kind::factory ? "Werk"
                      : info.kind == PresetManager::Kind::user ? "Eigene" : "KI");
                break;
            }
    presetSubLabel.setText (sub, juce::dontSendNotification);
}

void ADIOMachineEditor::stepPreset (int direction)
{
    const auto& all = proc.presets.all();
    if (all.empty())
        return;

    int current = -1;
    for (int i = 0; i < (int) all.size(); ++i)
        if (all[(size_t) i].name == proc.presets.currentName())
        {
            current = i;
            break;
        }

    const int n = (int) all.size();
    const int next = ((current < 0 ? (direction > 0 ? -1 : 0) : current) + direction + n) % n;
    const auto info = all[(size_t) next];
    proc.presets.load (info);
    updatePresetName();
}

void ADIOMachineEditor::toggleBrowser()
{
    const bool show = ! browser->isVisible();
    if (show)
    {
        browser->refresh();
        browser->toFront (false);
    }
    browser->setVisible (show);
}

void ADIOMachineEditor::savePreset()
{
    auto* window = new juce::AlertWindow ("Sound speichern", "Gib deinem Sound einen Namen und eine Kategorie.",
                                          juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", proc.presets.currentName(), "Name");
    window->addComboBox ("category", PresetManager::categories(), "Kategorie");
    window->addButton ("Speichern", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Abbrechen", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<ADIOMachineEditor> safe (this);
    juce::Component::SafePointer<juce::AlertWindow> safeWindow (window);

    window->enterModalState (true,
        juce::ModalCallbackFunction::create ([safe, safeWindow] (int result)
        {
            if (result != 1 || safe == nullptr || safeWindow == nullptr)
                return;
            const auto name = safeWindow->getTextEditorContents ("name");
            const auto category = safeWindow->getComboBoxComponent ("category")->getText();
            if (safe->proc.presets.saveUser (name, category))
            {
                safe->updatePresetName();
                safe->browser->refresh();
            }
        }),
        true);
}
