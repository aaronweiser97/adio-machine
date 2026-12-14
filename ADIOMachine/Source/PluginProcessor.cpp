#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamIDs.h"

ADIOMachineProcessor::ADIOMachineProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    // Wavetables jetzt erzeugen (ca. 0,2 s), nicht erst beim ersten Ton
    adio::WavetableBank::get();

    auto bindOsc = [this] (adio::OscParams& o, const adio::id::OscIds& id)
    {
        o.on        = apvts.getRawParameterValue (id.on);
        o.wave      = apvts.getRawParameterValue (id.wave);
        o.pos       = apvts.getRawParameterValue (id.pos);
        o.unison    = apvts.getRawParameterValue (id.unison);
        o.uniDetune = apvts.getRawParameterValue (id.uniDetune);
        o.uniBlend  = apvts.getRawParameterValue (id.uniBlend);
        o.uniStereo = apvts.getRawParameterValue (id.uniStereo);
        o.phase     = apvts.getRawParameterValue (id.phase);
        o.rand      = apvts.getRawParameterValue (id.rand);
        o.octave    = apvts.getRawParameterValue (id.octave);
        o.semi      = apvts.getRawParameterValue (id.semi);
        o.detune    = apvts.getRawParameterValue (id.detune);
        o.level     = apvts.getRawParameterValue (id.level);
        o.pan       = apvts.getRawParameterValue (id.pan);
        o.route     = apvts.getRawParameterValue (id.route);
    };
    bindOsc (voiceParams.oscA, adio::id::oscA);
    bindOsc (voiceParams.oscB, adio::id::oscB);

    voiceParams.sub.on     = apvts.getRawParameterValue (adio::id::subOn);
    voiceParams.sub.wave   = apvts.getRawParameterValue (adio::id::subWave);
    voiceParams.sub.octave = apvts.getRawParameterValue (adio::id::subOctave);
    voiceParams.sub.level  = apvts.getRawParameterValue (adio::id::subLevel);
    voiceParams.sub.route  = apvts.getRawParameterValue (adio::id::subRoute);

    voiceParams.noise.on    = apvts.getRawParameterValue (adio::id::noiseOn);
    voiceParams.noise.type  = apvts.getRawParameterValue (adio::id::noiseType);
    voiceParams.noise.level = apvts.getRawParameterValue (adio::id::noiseLevel);
    voiceParams.noise.pan   = apvts.getRawParameterValue (adio::id::noisePan);
    voiceParams.noise.route = apvts.getRawParameterValue (adio::id::noiseRoute);

    auto bindFilter = [this] (adio::FilterParams& f, const adio::id::FilterIds& id)
    {
        f.on     = apvts.getRawParameterValue (id.on);
        f.type   = apvts.getRawParameterValue (id.type);
        f.cutoff = apvts.getRawParameterValue (id.cutoff);
        f.res    = apvts.getRawParameterValue (id.res);
        f.drive  = apvts.getRawParameterValue (id.drive);
        f.mix    = apvts.getRawParameterValue (id.mix);
    };
    bindFilter (voiceParams.filter1, adio::id::filter1);
    bindFilter (voiceParams.filter2, adio::id::filter2);
    voiceParams.filterRouting = apvts.getRawParameterValue (adio::id::filterRouting);
    voiceParams.analogDrift  = apvts.getRawParameterValue (adio::id::analogDrift);
    voiceParams.analogSpread = apvts.getRawParameterValue (adio::id::analogSpread);
    analogDrive              = apvts.getRawParameterValue (adio::id::analogDrive);

    for (int e = 0; e < adio::kNumEnvs; ++e)
    {
        auto& ep = voiceParams.env[e];
        ep.attack  = apvts.getRawParameterValue (juce::String (adio::id::envId (e + 1, "attack")));
        ep.decay   = apvts.getRawParameterValue (juce::String (adio::id::envId (e + 1, "decay")));
        ep.sustain = apvts.getRawParameterValue (juce::String (adio::id::envId (e + 1, "sustain")));
        ep.release = apvts.getRawParameterValue (juce::String (adio::id::envId (e + 1, "release")));
    }

    for (int l = 0; l < adio::kNumLfos; ++l)
    {
        auto& lp = voiceParams.lfo[l];
        lp.rate   = apvts.getRawParameterValue (juce::String (adio::id::lfoId (l + 1, "rate")));
        lp.shape  = apvts.getRawParameterValue (juce::String (adio::id::lfoId (l + 1, "shape")));
        lp.retrig = apvts.getRawParameterValue (juce::String (adio::id::lfoId (l + 1, "retrig")));
        lp.fade   = apvts.getRawParameterValue (juce::String (adio::id::lfoId (l + 1, "fade")));
    }

    for (int m = 0; m < adio::kNumMacros; ++m)
        voiceParams.macro[m] = apvts.getRawParameterValue (juce::String (adio::id::macroId (m + 1)));

    for (int s = 0; s < adio::kNumModSlots; ++s)
    {
        auto& sp = voiceParams.slots[s];
        sp.src = apvts.getRawParameterValue (juce::String (adio::id::modId (s + 1, "src")));
        sp.dst = apvts.getRawParameterValue (juce::String (adio::id::modId (s + 1, "dst")));
        sp.amt = apvts.getRawParameterValue (juce::String (adio::id::modId (s + 1, "amt")));
    }

    voiceParams.voiceMode = apvts.getRawParameterValue (adio::id::voiceMode);
    voiceParams.glide     = apvts.getRawParameterValue (adio::id::voiceGlide);
    voiceParams.bendUp    = apvts.getRawParameterValue (adio::id::voiceBendUp);
    voiceParams.bendDown  = apvts.getRawParameterValue (adio::id::voiceBendDown);
    voiceParams.lastNote  = &lastPlayedNote;
    synth.setModeSource (voiceParams.voiceMode);

    arpOn      = apvts.getRawParameterValue (adio::id::arpOn);
    arpPattern = apvts.getRawParameterValue (adio::id::arpPattern);
    arpRate    = apvts.getRawParameterValue (adio::id::arpRate);
    arpOctaves = apvts.getRawParameterValue (adio::id::arpOctaves);
    arpGate    = apvts.getRawParameterValue (adio::id::arpGate);

    for (int i = 0; i < adio::kNumFxSlots; ++i)
    {
        auto& f = fxPtrs[i];
        f.type = apvts.getRawParameterValue (juce::String (adio::id::fxId (i + 1, "type")));
        f.on   = apvts.getRawParameterValue (juce::String (adio::id::fxId (i + 1, "on")));
        f.mix  = apvts.getRawParameterValue (juce::String (adio::id::fxId (i + 1, "mix")));
        for (int k = 0; k < 4; ++k)
            f.p[k] = apvts.getRawParameterValue (juce::String (adio::id::fxId (i + 1, ("p" + std::to_string (k + 1)).c_str())));
    }

    voiceParams.modWheel = &midiModWheel;
    voiceParams.aftertouch = &midiAftertouch;
    masterGain             = apvts.getRawParameterValue (adio::id::master);

    for (int i = 0; i < kNumVoices; ++i)
        synth.addVoice (new adio::SynthVoice (voiceParams));

    synth.addSound (new adio::SynthSound());
}

juce::AudioProcessorValueTreeState::ParameterLayout ADIOMachineProcessor::createLayout()
{
    using namespace juce;

    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray tables;
    for (const char* name : adio::kTableNames)
        tables.add (name);

    const StringArray routes { "Filter 1", "Filter 2", "Both", "Direct" };

    auto addOsc = [&layout, &tables, &routes] (const adio::id::OscIds& id, const String& n,
                                      bool on, int defWave, float level, float detune)
    {
        auto pid = [] (const char* s) { return ParameterID { s, 1 }; };
        auto unit = NormalisableRange<float> (0.0f, 1.0f);

        layout.add (std::make_unique<AudioParameterBool> (pid (id.on), n + " On", on));
        layout.add (std::make_unique<AudioParameterChoice> (pid (id.wave), n + " Wavetable", tables, defWave));
        layout.add (std::make_unique<AudioParameterFloat> (pid (id.pos), n + " Position", unit, 0.0f));
        layout.add (std::make_unique<AudioParameterInt> (pid (id.unison), n + " Unison", 1, 16, 1));
        layout.add (std::make_unique<AudioParameterFloat> (pid (id.uniDetune), n + " Unison Detune", unit, 0.25f));
        layout.add (std::make_unique<AudioParameterFloat> (pid (id.uniBlend), n + " Unison Blend", unit, 0.75f));
        layout.add (std::make_unique<AudioParameterFloat> (pid (id.uniStereo), n + " Unison Stereo", unit, 0.5f));
        layout.add (std::make_unique<AudioParameterFloat> (pid (id.phase), n + " Phase",
                                                           NormalisableRange<float> (0.0f, 360.0f), 0.0f));
        layout.add (std::make_unique<AudioParameterFloat> (pid (id.rand), n + " Random Phase",
                                                           NormalisableRange<float> (0.0f, 100.0f), 100.0f));
        layout.add (std::make_unique<AudioParameterInt> (pid (id.octave), n + " Octave", -4, 4, 0));
        layout.add (std::make_unique<AudioParameterInt> (pid (id.semi), n + " Semitones", -24, 24, 0));
        layout.add (std::make_unique<AudioParameterFloat> (pid (id.detune), n + " Detune",
                                                           NormalisableRange<float> (-50.0f, 50.0f), detune));
        layout.add (std::make_unique<AudioParameterFloat> (pid (id.level), n + " Level", unit, level));
        layout.add (std::make_unique<AudioParameterFloat> (pid (id.pan), n + " Pan",
                                                           NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
        layout.add (std::make_unique<AudioParameterChoice> (pid (id.route), n + " Output", routes, 0));
    };

    addOsc (adio::id::oscA, "Osc A", true,  2, 0.8f, 0.0f);   // Standard: Saw
    addOsc (adio::id::oscB, "Osc B", false, 3, 0.5f, 7.0f);   // Standard: Square, aus

    // Sub-Oszillator
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { adio::id::subOn, 1 }, "Sub On", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { adio::id::subWave, 1 }, "Sub Wave",
                                                        StringArray { "Sine", "Triangle", "Square", "Saw" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { adio::id::subOctave, 1 }, "Sub Octave", -2, -1, -1));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { adio::id::subLevel, 1 }, "Sub Level",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { adio::id::subRoute, 1 }, "Sub Output", routes, 0));

    // Rauschen
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { adio::id::noiseOn, 1 }, "Noise On", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { adio::id::noiseType, 1 }, "Noise Type",
                                                        StringArray { "White", "Pink", "Brown" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { adio::id::noiseLevel, 1 }, "Noise Level",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.2f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { adio::id::noisePan, 1 }, "Noise Pan",
                                                       NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { adio::id::noiseRoute, 1 }, "Noise Output", routes, 0));

    // Filter 1 und 2
    const StringArray filterTypes { "LP 12", "LP 24", "HP 12", "BP", "Ladder 24", "Ladder 12" };

    auto addFilter = [&layout, &filterTypes] (const adio::id::FilterIds& id, const String& n,
                                              bool on, int type, float cutoff)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id.on, 1 }, n + " On", on));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id.type, 1 }, n + " Type", filterTypes, type));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id.cutoff, 1 }, n + " Cutoff",
                                                           NormalisableRange<float> (20.0f, 20000.0f, 0.0f, 0.3f), cutoff));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id.res, 1 }, n + " Resonance",
                                                           NormalisableRange<float> (0.5f, 8.0f), 0.7f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id.drive, 1 }, n + " Drive",
                                                           NormalisableRange<float> (0.0f, 1.0f), 0.0f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id.mix, 1 }, n + " Mix",
                                                           NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    };

    addFilter (adio::id::filter1, "Filter 1", true,  4, 1200.0f);   // Standard: Ladder 24 (warm)
    addFilter (adio::id::filter2, "Filter 2", false, 2, 120.0f);   // Standard: aus, Hochpass
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { adio::id::filterRouting, 1 }, "Filter Routing",
                                                        StringArray { "Serial", "Parallel" }, 0));

    // Analog-Charakter
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { adio::id::analogDrift, 1 }, "Analog Drift",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.25f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { adio::id::analogSpread, 1 }, "Analog Spread",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.25f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { adio::id::analogDrive, 1 }, "Analog Drive",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.15f));

    // Hüllkurven (Zeiten in Sekunden). ENV 1 steuert die Lautstärke.
    for (int e = 1; e <= adio::kNumEnvs; ++e)
    {
        const String n = "Env " + String (e);
        const bool amp = (e == 1);
        const auto time = NormalisableRange<float> (0.001f, 8.0f, 0.0f, 0.4f);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { String (adio::id::envId (e, "attack")), 1 }, n + " Attack",
                                                           time, 0.005f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { String (adio::id::envId (e, "decay")), 1 }, n + " Decay",
                                                           time, amp ? 0.3f : 0.5f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { String (adio::id::envId (e, "sustain")), 1 }, n + " Sustain",
                                                           NormalisableRange<float> (0.0f, 1.0f), amp ? 0.7f : 0.0f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { String (adio::id::envId (e, "release")), 1 }, n + " Release",
                                                           time, amp ? 0.25f : 0.3f));
    }

    // LFOs
    const StringArray lfoShapes { "Sine", "Triangle", "Saw", "Square", "Sample & Hold", "Smooth Random" };
    for (int l = 1; l <= adio::kNumLfos; ++l)
    {
        const String n = "LFO " + String (l);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { String (adio::id::lfoId (l, "rate")), 1 }, n + " Rate",
                                                           NormalisableRange<float> (0.01f, 30.0f, 0.0f, 0.35f), 2.0f));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { String (adio::id::lfoId (l, "shape")), 1 }, n + " Shape",
                                                            lfoShapes, 0));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { String (adio::id::lfoId (l, "retrig")), 1 }, n + " Retrigger", true));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { String (adio::id::lfoId (l, "fade")), 1 }, n + " Fade In",
                                                           NormalisableRange<float> (0.0f, 5.0f, 0.0f, 0.5f), 0.0f));
    }

    // Macros
    for (int m = 1; m <= adio::kNumMacros; ++m)
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { String (adio::id::macroId (m)), 1 }, "Macro " + String (m),
                                                           NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    // Mod-Matrix
    StringArray sourceNames, destNames;
    for (const char* name : adio::kSourceNames) sourceNames.add (name);
    for (const char* name : adio::kDestNames)   destNames.add (name);

    for (int s = 1; s <= adio::kNumModSlots; ++s)
    {
        const String n = "Mod " + String (s);
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { String (adio::id::modId (s, "src")), 1 }, n + " Source",
                                                            sourceNames, 0));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { String (adio::id::modId (s, "dst")), 1 }, n + " Target",
                                                            destNames, 0));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { String (adio::id::modId (s, "amt")), 1 }, n + " Amount",
                                                           NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    }

    // Spielweise
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { adio::id::voiceMode, 1 }, "Voice Mode",
                                                        StringArray { "Poly", "Mono", "Legato" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { adio::id::voiceGlide, 1 }, "Glide",
                                                       NormalisableRange<float> (0.0f, 2.0f, 0.0f, 0.4f), 0.0f));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { adio::id::voiceBendUp, 1 }, "Bend Up", 0, 24, 2));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { adio::id::voiceBendDown, 1 }, "Bend Down", 0, 24, 2));

    // Arpeggiator
    StringArray arpPatterns, arpRates;
    for (const char* name : adio::kArpPatternNames) arpPatterns.add (name);
    for (const char* name : adio::kArpRateNames)    arpRates.add (name);

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { adio::id::arpOn, 1 }, "Arp On", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { adio::id::arpPattern, 1 }, "Arp Pattern", arpPatterns, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { adio::id::arpRate, 1 }, "Arp Rate", arpRates, 3));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { adio::id::arpOctaves, 1 }, "Arp Octaves", 1, 4, 1));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { adio::id::arpGate, 1 }, "Arp Gate",
                                                       NormalisableRange<float> (0.05f, 1.0f), 0.6f));

    // Effekte: 10 Slots
    StringArray fxTypes;
    for (const char* name : adio::kFxTypeNames) fxTypes.add (name);

    for (int i = 1; i <= adio::kNumFxSlots; ++i)
    {
        const String n = "FX " + String (i);
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { String (adio::id::fxId (i, "type")), 1 }, n + " Type", fxTypes, 0));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { String (adio::id::fxId (i, "on")), 1 }, n + " On", false));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { String (adio::id::fxId (i, "mix")), 1 }, n + " Mix",
                                                           NormalisableRange<float> (0.0f, 1.0f), 0.3f));
        for (int k = 1; k <= 4; ++k)
            layout.add (std::make_unique<AudioParameterFloat> (
                ParameterID { String (adio::id::fxId (i, ("p" + std::to_string (k)).c_str())), 1 }, n + " Param " + String (k),
                NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    }

    // Master
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { adio::id::master, 1 }, "Master",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.7f));

    return layout;
}

void ADIOMachineProcessor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    fx.prepare (sampleRate);
    arp.reset (arpEvents);
    arpEvents.clear();
    arpWasOn = false;
}

bool ADIOMachineProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void ADIOMachineProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    // MIDI von der Bildschirmtastatur zu den Noten aus Ableton dazumischen
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    // Arpeggiator: gespielte Noten werden zu einer Notenfolge im Takt des Hosts
    {
        const bool arpActive = arpOn->load() > 0.5f;
        const int n = buffer.getNumSamples();
        arpEvents.clear();

        if (arpActive)
        {
            double bpm = 120.0, beatStart = freeBeat;
            if (auto* ph = getPlayHead())
                if (auto pos = ph->getPosition())
                {
                    bpm = pos->getBpm().orFallback (120.0);
                    if (pos->getIsPlaying())
                        if (auto ppq = pos->getPpqPosition())
                            beatStart = *ppq;
                }

            juce::MidiBuffer passThrough;
            for (const auto metadata : midi)
            {
                const auto msg = metadata.getMessage();
                if (msg.isNoteOn())
                    arp.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
                else if (msg.isNoteOff())
                    arp.noteOff (msg.getNoteNumber());
                else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                    arp.reset (arpEvents, metadata.samplePosition);
                else
                    passThrough.addEvent (msg, metadata.samplePosition);
            }

            adio::ArpSettings as;
            as.pattern = juce::roundToInt (arpPattern->load());
            as.rate = juce::roundToInt (arpRate->load());
            as.octaves = juce::roundToInt (arpOctaves->load());
            as.gate = arpGate->load();
            arp.process (n, bpm, beatStart, getSampleRate(), as, arpEvents);

            for (const auto& e : arpEvents)
                passThrough.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, e.velocity)
                                           : juce::MidiMessage::noteOff (1, e.note),
                                      e.sample);

            midi.swapWith (passThrough);
            freeBeat = beatStart + (double) n * bpm / (60.0 * getSampleRate());
        }
        else if (arpWasOn)
        {
            arp.reset (arpEvents);
            for (const auto& e : arpEvents)
                midi.addEvent (juce::MidiMessage::noteOff (1, e.note), 0);
        }

        arpWasOn = arpActive;
    }

    // Modwheel (CC 1) und Aftertouch als gemeinsame Werte für alle Stimmen (blockweise)
    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        if (msg.isController() && msg.getControllerNumber() == 1)
            midiModWheel.store ((float) msg.getControllerValue() / 127.0f);
        else if (msg.isChannelPressure())
            midiAftertouch.store ((float) msg.getChannelPressureValue() / 127.0f);
        else if (msg.isAftertouch())
            midiAftertouch.store ((float) msg.getAfterTouchValue() / 127.0f);
    }

    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());

    // Effekte
    if (buffer.getNumChannels() >= 2)
    {
        for (int i = 0; i < adio::kNumFxSlots; ++i)
        {
            adio::FxSlotSettings s;
            s.type = juce::roundToInt (fxPtrs[i].type->load());
            s.on = fxPtrs[i].on->load() > 0.5f;
            s.mix = fxPtrs[i].mix->load();
            for (int k = 0; k < 4; ++k)
                s.p[k] = fxPtrs[i].p[k]->load();
            fx.set (i, s);
        }
        fx.process (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples());
    }

    // Warme Sättigung: leicht unsymmetrische Kennlinie (gerade Obertöne), Kleinsignal-Verstärkung bleibt 1
    const float drive = analogDrive->load();
    if (drive > 0.001f)
    {
        const float g = 1.0f + drive * 3.0f;
        const float bias = 0.15f * drive;
        const float offset = std::tanh (bias);
        const float norm = 1.0f / (g * (1.0f - offset * offset));

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                d[i] = (std::tanh (g * d[i] + bias) - offset) * norm;
        }
    }

    buffer.applyGain (masterGain->load());
}

juce::AudioProcessorEditor* ADIOMachineProcessor::createEditor()
{
    return new ADIOMachineEditor (*this);
}

void ADIOMachineProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presets.currentName(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ADIOMachineProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.setCurrentName (apvts.state.getProperty ("presetName", "Init").toString());
        }
}

// Wird von JUCE benötigt, um das Plugin zu erzeugen
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ADIOMachineProcessor();
}
