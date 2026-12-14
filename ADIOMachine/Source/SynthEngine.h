#pragma once

#include <atomic>
#include <cmath>
#include <vector>
#include <algorithm>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "Modulation.h"
#include "Wavetables.h"

namespace adio
{
// ---------------------------------------------------------------------------
// Parameterzeiger. Alle Stimmen lesen aus denselben Atomics.
// ---------------------------------------------------------------------------
struct OscParams
{
    std::atomic<float>* on = nullptr;
    std::atomic<float>* wave = nullptr;
    std::atomic<float>* pos = nullptr;
    std::atomic<float>* unison = nullptr;
    std::atomic<float>* uniDetune = nullptr;
    std::atomic<float>* uniBlend = nullptr;
    std::atomic<float>* uniStereo = nullptr;
    std::atomic<float>* phase = nullptr;
    std::atomic<float>* rand = nullptr;
    std::atomic<float>* octave = nullptr;
    std::atomic<float>* semi = nullptr;
    std::atomic<float>* detune = nullptr;
    std::atomic<float>* level = nullptr;
    std::atomic<float>* pan = nullptr;
    std::atomic<float>* route = nullptr;
};

struct SubParams
{
    std::atomic<float>* on = nullptr;
    std::atomic<float>* wave = nullptr;
    std::atomic<float>* octave = nullptr;
    std::atomic<float>* level = nullptr;
    std::atomic<float>* route = nullptr;
};

struct NoiseParams
{
    std::atomic<float>* on = nullptr;
    std::atomic<float>* type = nullptr;
    std::atomic<float>* level = nullptr;
    std::atomic<float>* pan = nullptr;
    std::atomic<float>* route = nullptr;
};

struct FilterParams
{
    std::atomic<float>* on = nullptr;
    std::atomic<float>* type = nullptr;
    std::atomic<float>* cutoff = nullptr;
    std::atomic<float>* res = nullptr;
    std::atomic<float>* drive = nullptr;
    std::atomic<float>* mix = nullptr;
};

struct EnvParams
{
    std::atomic<float>* attack = nullptr;
    std::atomic<float>* decay = nullptr;
    std::atomic<float>* sustain = nullptr;
    std::atomic<float>* release = nullptr;
};

struct LfoParams
{
    std::atomic<float>* rate = nullptr;
    std::atomic<float>* shape = nullptr;
    std::atomic<float>* retrig = nullptr;
    std::atomic<float>* fade = nullptr;
};

struct ModSlotParams
{
    std::atomic<float>* src = nullptr;
    std::atomic<float>* dst = nullptr;
    std::atomic<float>* amt = nullptr;
};

// Modulationswerte, die eine Stimme pro Rechenschritt an die Oszillatoren und Filter weitergibt
struct OscMod
{
    float level = 0.0f, pos = 0.0f, pitchSemis = 0.0f, pan = 0.0f, uniDetune = 0.0f;
};

struct FilterMod
{
    float cutoffOctaves = 0.0f, res = 0.0f, drive = 0.0f;
};

struct VoiceParams
{
    EnvParams env[kNumEnvs];
    LfoParams lfo[kNumLfos];
    std::atomic<float>* macro[kNumMacros] {};
    ModSlotParams slots[kNumModSlots];
    std::atomic<float>* modWheel = nullptr;
    std::atomic<float>* aftertouch = nullptr;

    // Spielweise
    std::atomic<float>* voiceMode = nullptr;   // 0 Poly, 1 Mono, 2 Legato
    std::atomic<float>* glide = nullptr;       // Sekunden
    std::atomic<float>* bendUp = nullptr;      // Halbtöne
    std::atomic<float>* bendDown = nullptr;
    std::atomic<float>* lastNote = nullptr;    // zuletzt gespielte Note (für Glide), gemeinsam für alle Stimmen

    OscParams oscA, oscB;
    SubParams sub;
    NoiseParams noise;
    FilterParams filter1, filter2;
    std::atomic<float>* filterRouting = nullptr;
    std::atomic<float>* analogDrift = nullptr;
    std::atomic<float>* analogSpread = nullptr;
};

// ---------------------------------------------------------------------------
// Einfache Wellenformen für den Sub-Oszillator
// ---------------------------------------------------------------------------

// PolyBLEP: glättet die Sprungstellen von Saw und Square gegen Aliasing
inline float polyBlep (double t, double dt)
{
    if (t < dt)
    {
        t /= dt;
        return (float) (t + t - t * t - 1.0);
    }
    if (t > 1.0 - dt)
    {
        t = (t - 1.0) / dt;
        return (float) (t * t + t + t + 1.0);
    }
    return 0.0f;
}

// 0 = Sine, 1 = Triangle, 2 = Saw, 3 = Square. Phase läuft von 0 bis 1.
inline float renderWave (int wave, double phase, double dt)
{
    switch (wave)
    {
        case 0:
            return (float) std::sin (juce::MathConstants<double>::twoPi * phase);
        case 1:
            return (float) (4.0 * std::abs (phase - 0.5) - 1.0);
        case 2:
            return (float) (2.0 * phase - 1.0) - polyBlep (phase, dt);
        default:
        {
            float v = phase < 0.5 ? 1.0f : -1.0f;
            v += polyBlep (phase, dt);
            v -= polyBlep (std::fmod (phase + 0.5, 1.0), dt);
            return v;
        }
    }
}

// ---------------------------------------------------------------------------
// Wavetable-Oszillator mit bis zu 16 Unison-Stimmen
// ---------------------------------------------------------------------------
class WavetableOsc
{
public:
    static constexpr int kMaxUnison = 16;

    // Beim Notenstart: Anfangsphasen setzen (fest plus Zufallsanteil)
    void start (const OscParams& p, juce::Random& rng)
    {
        const double base = (double) p.phase->load() / 360.0;
        const double rnd = (double) p.rand->load() / 100.0;

        for (int i = 0; i < kMaxUnison; ++i)
            phase[i] = wrap (base + rnd * rng.nextDouble());
    }

    // Einmal pro Block: Parameter lesen, Tonhöhen, Gewichte und Panorama berechnen
    void prepareBlock (const OscParams& p, double noteFreq, double sr, const OscMod& m)
    {
        const float level = juce::jlimit (0.0f, 1.5f, p.level->load() + m.level);
        active = p.on->load() > 0.5f && level > 0.0f;
        if (! active)
            return;

        const auto& bank = WavetableBank::get();
        const int waveIdx = juce::jlimit (0, bank.size() - 1, juce::roundToInt (p.wave->load()));
        const Wavetable& table = bank.at (waveIdx);

        const float framePos = juce::jlimit (0.0f, 1.0f, p.pos->load() + m.pos) * (float) (table.numFrames() - 1);
        const int frame0 = juce::jmin ((int) framePos, table.numFrames() - 1);
        const int frame1 = juce::jmin (frame0 + 1, table.numFrames() - 1);
        frameFrac = framePos - (float) frame0;
        useSecondFrame = frameFrac > 1.0e-4f && frame1 != frame0;

        numVoices = juce::jlimit (1, kMaxUnison, juce::roundToInt (p.unison->load()));

        const float det = juce::jlimit (0.0f, 1.0f, p.uniDetune->load() + m.uniDetune);
        const double maxCents = 100.0 * (double) det * (double) det;
        const float blend = p.uniBlend->load();
        const float stereo = p.uniStereo->load();
        const float oscPan = juce::jlimit (-1.0f, 1.0f, p.pan->load() + m.pan);

        const double cents = (double) (juce::roundToInt (p.octave->load()) * 12
                                       + juce::roundToInt (p.semi->load())) * 100.0
                             + (double) p.detune->load() + (double) m.pitchSemis * 100.0;
        const double baseFreq = noteFreq * std::pow (2.0, cents / 1200.0);

        float weights[kMaxUnison];
        float sumSq = 0.0f;
        float spreads[kMaxUnison];

        for (int i = 0; i < numVoices; ++i)
        {
            const float spread = numVoices > 1 ? 2.0f * (float) i / (float) (numVoices - 1) - 1.0f : 0.0f;
            spreads[i] = spread;
            weights[i] = juce::jmax (0.05f, blend + (1.0f - blend) * (1.0f - std::abs (spread)));
            sumSq += weights[i] * weights[i];
        }

        const float norm = 1.0f / std::sqrt (sumSq);

        for (int i = 0; i < numVoices; ++i)
        {
            const double freq = baseFreq * std::pow (2.0, (double) spreads[i] * maxCents / 1200.0);
            inc[i] = juce::jmin (0.49, freq / sr);

            const int mip = Wavetable::mipFor (freq, sr);
            cyc0[i] = table.cycle (frame0, mip);
            cyc1[i] = table.cycle (frame1, mip);

            // Panorama: Unison-Stimmen fächern sich um die Oszillator-Position auf
            const float panPos = juce::jlimit (-1.0f, 1.0f,
                                               oscPan + spreads[i] * stereo * (1.0f - std::abs (oscPan)));
            const float angle = (panPos + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            const float g = weights[i] * norm * level * juce::MathConstants<float>::sqrt2;
            gainL[i] = g * std::cos (angle);
            gainR[i] = g * std::sin (angle);
        }
    }

    // Addiert ein Sample auf outL und outR
    void next (float& outL, float& outR) noexcept
    {
        if (! active)
            return;

        for (int i = 0; i < numVoices; ++i)
        {
            const double idx = phase[i] * (double) Wavetable::kSize;
            const int i0 = (int) idx;
            const float fr = (float) (idx - (double) i0);

            const float* a = cyc0[i];
            float s = a[i0] + fr * (a[i0 + 1] - a[i0]);

            if (useSecondFrame)
            {
                const float* b = cyc1[i];
                const float s2 = b[i0] + fr * (b[i0 + 1] - b[i0]);
                s += frameFrac * (s2 - s);
            }

            outL += s * gainL[i];
            outR += s * gainR[i];

            phase[i] += inc[i];
            if (phase[i] >= 1.0)
                phase[i] -= 1.0;
        }
    }

private:
    static double wrap (double x) { return x - std::floor (x); }

    bool active = false;
    bool useSecondFrame = false;
    int numVoices = 1;
    float frameFrac = 0.0f;

    double phase[kMaxUnison] {};
    double inc[kMaxUnison] {};
    const float* cyc0[kMaxUnison] {};
    const float* cyc1[kMaxUnison] {};
    float gainL[kMaxUnison] {};
    float gainR[kMaxUnison] {};
};

// ---------------------------------------------------------------------------
// Rauschen: weiß, rosa (Paul Kellet) und braun
// ---------------------------------------------------------------------------
class NoiseGen
{
public:
    void reset() { b0 = b1 = b2 = b3 = b4 = b5 = b6 = brown = 0.0f; }

    float next (int type, juce::Random& rng) noexcept
    {
        const float white = rng.nextFloat() * 2.0f - 1.0f;

        if (type == 0)
            return white;

        if (type == 1)
        {
            b0 = 0.99886f * b0 + white * 0.0555179f;
            b1 = 0.99332f * b1 + white * 0.0750759f;
            b2 = 0.96900f * b2 + white * 0.1538520f;
            b3 = 0.86650f * b3 + white * 0.3104856f;
            b4 = 0.55000f * b4 + white * 0.5329522f;
            b5 = -0.7616f * b5 - white * 0.0168980f;
            const float out = b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362f;
            b6 = white * 0.115926f;
            return out * 0.11f;
        }

        brown = (brown + 0.02f * white) / 1.02f;
        return brown * 3.5f;
    }

private:
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, brown = 0;
};

// ---------------------------------------------------------------------------
// Schnelle tanh-Näherung für die Sättigung (bis ca. 2 % Abweichung)
// ---------------------------------------------------------------------------
inline float fastTanh (float x) noexcept
{
    x = juce::jlimit (-3.0f, 3.0f, x);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// ---------------------------------------------------------------------------
// Filtereinheit (stereo).
// Typen: 0 = LP 12, 1 = LP 24, 2 = HP 12, 3 = BP (saubere Filter),
//        4 = Ladder 24, 5 = Ladder 12 (analoge Leiter mit Sättigung, Moog-Charakter)
// ---------------------------------------------------------------------------
class FilterUnit
{
public:
    void prepare (double sr)
    {
        juce::dsp::ProcessSpec spec { sr, 512u, 2u };
        stage1.prepare (spec);
        stage2.prepare (spec);
        stage2.setResonance (0.707f);
        reset();
    }

    void reset()
    {
        stage1.reset();
        stage2.reset();
        for (auto& ch : ladder)
            for (float& v : ch)
                v = 0.0f;
    }

    void prepareBlock (const FilterParams& p, double sr, const FilterMod& m)
    {
        on = p.on->load() > 0.5f;
        if (! on)
            return;

        type = juce::jlimit (0, 5, juce::roundToInt (p.type->load()));
        mix = p.mix->load();
        satGain = 1.0f + juce::jlimit (0.0f, 1.0f, p.drive->load() + m.drive) * 5.0f;

        const float cutoff = juce::jlimit (20.0f, (float) (sr * 0.40),
                                           p.cutoff->load() * std::exp2 (m.cutoffOctaves));
        const float res = juce::jlimit (0.5f, 8.0f, p.res->load() + m.res * 7.5f);

        if (type <= 3)
        {
            const auto mode = type == 2 ? juce::dsp::StateVariableTPTFilterType::highpass
                            : type == 3 ? juce::dsp::StateVariableTPTFilterType::bandpass
                                        : juce::dsp::StateVariableTPTFilterType::lowpass;
            stage1.setType (mode);
            stage2.setType (mode);
            stage1.setCutoffFrequency (cutoff);
            stage2.setCutoffFrequency (cutoff);
            stage1.setResonance (res);
        }
        else
        {
            // Leiter läuft mit doppelter Abtastrate (2 Durchgänge je Sample)
            ladderG = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * cutoff / (2.0f * (float) sr));
            // Resonanz 0,5..8 -> Rückkopplung. Das Maximum steigt mit der Frequenz, weil die
            // Verzögerung im Rückkopplungsweg bei hohen Tönen Verstärkung kostet
            // (gemessen: Selbstschwingung ab k = 4,5 bei 1 kHz, ab 6 bei 5 kHz).
            const float resNorm = juce::jlimit (0.0f, 1.0f, (res - 0.5f) / 7.5f);
            const float kMax = 4.5f + 1.5f * juce::jmin (1.0f, cutoff / 5000.0f);
            ladderK = resNorm * kMax;
            ladderMakeup = 1.0f + 1.5f * resNorm; // gleicht den Bassverlust durch die Rückkopplung teilweise aus
        }
    }

    void process (float& l, float& r) noexcept
    {
        if (! on)
            return;

        float fl, fr;

        if (type <= 3)
        {
            float inL = l, inR = r;
            if (satGain > 1.0001f)
            {
                inL = fastTanh (satGain * inL) / satGain;
                inR = fastTanh (satGain * inR) / satGain;
            }

            fl = stage1.processSample (0, inL);
            fr = stage1.processSample (1, inR);

            if (type == 1)
            {
                fl = stage2.processSample (0, fl);
                fr = stage2.processSample (1, fr);
            }
        }
        else
        {
            fl = processLadder (0, l);
            fr = processLadder (1, r);
        }

        l += mix * (fl - l);
        r += mix * (fr - r);
    }

private:
    float processLadder (int ch, float x) noexcept
    {
        float* s = ladder[ch];
        const bool twoPole = (type == 5);
        float out = 0.0f;

        for (int os = 0; os < 2; ++os)
        {
            const float u = fastTanh (satGain * x - ladderK * s[3]);
            s[0] += ladderG * (u - fastTanh (s[0]));
            s[1] += ladderG * (fastTanh (s[0]) - fastTanh (s[1]));
            s[2] += ladderG * (fastTanh (s[1]) - fastTanh (s[2]));
            s[3] += ladderG * (fastTanh (s[2]) - fastTanh (s[3]));
            out = twoPole ? s[1] : s[3];
        }

        return out * ladderMakeup / std::sqrt (satGain);
    }

    juce::dsp::StateVariableTPTFilter<float> stage1, stage2;
    bool on = true;
    int type = 0;
    float mix = 1.0f;
    float satGain = 1.0f;

    float ladder[2][4] {};
    float ladderG = 0.1f, ladderK = 0.0f, ladderMakeup = 1.0f;
};

class SynthSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

// ---------------------------------------------------------------------------
// Eine Stimme: Osc A + Osc B + Sub + Noise -> Filter 1/2 -> Lautstärke (ENV 1).
// Die Modulation (4 Hüllkurven, 4 LFOs, Macros, MIDI, Mod-Matrix) wird alle 32 Samples
// neu berechnet und an Oszillatoren und Filter weitergegeben.
// ---------------------------------------------------------------------------
class SynthVoice : public juce::SynthesiserVoice
{
public:
    static constexpr int kChunk = 32;

    explicit SynthVoice (const VoiceParams& p) : params (p) {}

    bool canPlaySound (juce::SynthesiserSound* s) override
    {
        return dynamic_cast<SynthSound*> (s) != nullptr;
    }

    void setCurrentPlaybackSampleRate (double newRate) override
    {
        juce::SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);
        for (auto& e : env)
            e.setSampleRate (newRate);

        filter1.prepare (newRate);
        filter2.prepare (newRate);
    }

    void startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int currentPitchWheelPosition) override
    {
        noteNumber = midiNoteNumber;
        noteFreq = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
        noteVelocity = velocity;
        pitchWheelValue = currentPitchWheelPosition;

        // Glide: von der zuletzt gespielten Note zur neuen gleiten
        const float lastPlayed = params.lastNote->load();
        glideOffset = (params.glide->load() > 0.0005f && lastPlayed >= 0.0f) ? (double) lastPlayed - (double) midiNoteNumber : 0.0;
        params.lastNote->store ((float) midiNoteNumber);

        // Analog: jede Stimme bekommt eine feste Verstimmung und startet mit eigenem Drift
        staticDetune = random.nextFloat() * 2.0f - 1.0f;
        driftValue = random.nextFloat() * 2.0f - 1.0f;
        driftTarget = random.nextFloat() * 2.0f - 1.0f;
        driftTimer = 0.3f + 0.7f * random.nextFloat();
        randomSource = random.nextFloat() * 2.0f - 1.0f;

        oscA.start (params.oscA, random);
        oscB.start (params.oscB, random);
        subPhase = 0.0;
        noise.reset();
        filter1.reset();
        filter2.reset();

        updateEnvelopes();
        for (auto& e : env)
        {
            e.reset();
            e.noteOn();
        }

        for (int i = 0; i < kNumLfos; ++i)
            lfo[i].start (params.lfo[i].retrig->load() > 0.5f, (uint32_t) random.nextInt());
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            for (auto& e : env)
                e.noteOff();
        }
        else
        {
            for (auto& e : env)
                e.reset();
            clearCurrentNote();
        }
    }

    // Pitch-Bend: Wert 0..16383, Mitte 8192. Der Bereich kommt aus den Parametern.
    void pitchWheelMoved (int newValue) override { pitchWheelValue = newValue; }

    // Zu einer neuen Note wechseln, ohne die Hüllkurven neu zu starten (Legato).
    // Die Tonhöhe gleitet mit der eingestellten Glide-Zeit.
    void legatoTo (int newNote, float velocity)
    {
        glideOffset += (double) noteNumber - (double) newNote;
        noteNumber = newNote;
        noteFreq = juce::MidiMessage::getMidiNoteInHertz (newNote);
        noteVelocity = velocity;
        params.lastNote->store ((float) newNote);
    }

    int getNoteNumber() const noexcept { return noteNumber; }

    // Modwheel und Aftertouch kommen als gemeinsame Werte vom Prozessor
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples) override
    {
        if (! isVoiceActive())
            return;

        const double sr = getSampleRate();
        updateEnvelopes();

        // Analog-Drift: langsam wandernde Zufallswerte, alle 0,3 bis 1 s ein neues Ziel
        const float blockSeconds = (float) numSamples / (float) sr;
        driftTimer -= blockSeconds;
        if (driftTimer <= 0.0f)
        {
            driftTarget = random.nextFloat() * 2.0f - 1.0f;
            driftTimer = 0.3f + 0.7f * random.nextFloat();
        }
        driftValue += (1.0f - std::exp (-blockSeconds / 0.6f)) * (driftTarget - driftValue);

        const double analogCents = (double) params.analogDrift->load() * 8.0 * (double) driftValue
                                 + (double) params.analogSpread->load() * 6.0 * (double) staticDetune;
        const double bendNorm = (double) (pitchWheelValue - 8192) / 8192.0;
        const double bendSemitones = bendNorm >= 0.0 ? bendNorm * (double) params.bendUp->load()
                                                     : bendNorm * (double) params.bendDown->load();
        const double baseFreq = noteFreq * std::pow (2.0, bendSemitones / 12.0 + analogCents / 1200.0);

        const float glideTime = params.glide->load();
        const double glideTau = std::max (0.0005, (double) glideTime / 4.6);

        // Einstellungen, die sich innerhalb eines Blocks nicht ändern
        static constexpr int subMap[4] { 0, 1, 3, 2 }; // Sine, Triangle, Square, Saw -> renderWave
        const bool subOn = params.sub.on->load() > 0.5f;
        const int subWave = subMap[juce::jlimit (0, 3, juce::roundToInt (params.sub.wave->load()))];
        const float subLevelBase = params.sub.level->load();
        const int subOctave = juce::roundToInt (params.sub.octave->load());

        const bool noiseOn = params.noise.on->load() > 0.5f;
        const int noiseType = juce::roundToInt (params.noise.type->load());
        const float noiseLevelBase = params.noise.level->load();
        const float noisePan = juce::jlimit (-1.0f, 1.0f, params.noise.pan->load());
        const float noiseAngle = (noisePan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        const float noiseCos = std::cos (noiseAngle) * juce::MathConstants<float>::sqrt2;
        const float noiseSin = std::sin (noiseAngle) * juce::MathConstants<float>::sqrt2;

        const bool serial = juce::roundToInt (params.filterRouting->load()) == 0;
        const int routeA = juce::roundToInt (params.oscA.route->load());
        const int routeB = juce::roundToInt (params.oscB.route->load());
        const int routeSub = juce::roundToInt (params.sub.route->load());
        const int routeNoise = juce::roundToInt (params.noise.route->load());

        float lfoRate[kNumLfos], lfoFade[kNumLfos];
        int lfoShape[kNumLfos];
        for (int i = 0; i < kNumLfos; ++i)
        {
            lfoRate[i] = params.lfo[i].rate->load();
            lfoShape[i] = juce::roundToInt (params.lfo[i].shape->load());
            lfoFade[i] = params.lfo[i].fade->load();
        }

        float macros[kNumMacros];
        for (int i = 0; i < kNumMacros; ++i)
            macros[i] = params.macro[i]->load();

        // Aktive Zeilen der Mod-Matrix einsammeln
        int activeSrc[kNumModSlots], activeDst[kNumModSlots];
        float activeAmt[kNumModSlots];
        int numActive = 0;
        for (int i = 0; i < kNumModSlots; ++i)
        {
            const int src = juce::roundToInt (params.slots[i].src->load());
            const int dst = juce::roundToInt (params.slots[i].dst->load());
            const float amt = params.slots[i].amt->load();
            if (src > 0 && src < kNumSources && dst > 0 && dst < kNumDests && amt != 0.0f)
            {
                activeSrc[numActive] = src;
                activeDst[numActive] = dst;
                activeAmt[numActive] = amt;
                ++numActive;
            }
        }

        const float modWheel = params.modWheel->load();
        const float aftertouch = params.aftertouch->load();
        const float keyValue = juce::jlimit (-1.0f, 1.0f, (float) (noteNumber - 60) / 36.0f);
        const int numChannels = output.getNumChannels();

        for (int chunkStart = 0; chunkStart < numSamples; chunkStart += kChunk)
        {
            const int n = juce::jmin (kChunk, numSamples - chunkStart);

            // --- Quellen auswerten
            float src[kNumSources] {};
            for (int i = 0; i < kNumEnvs; ++i)
                src[srcEnv1 + i] = env[i].value();
            for (int i = 0; i < kNumLfos; ++i)
                src[srcLfo1 + i] = lfo[i].advance (lfoRate[i], lfoShape[i], lfoFade[i], (double) n / sr);
            src[srcVelocity] = noteVelocity;
            src[srcKey] = keyValue;
            src[srcModWheel] = modWheel;
            src[srcAftertouch] = aftertouch;
            for (int i = 0; i < kNumMacros; ++i)
                src[srcMacro1 + i] = macros[i];
            src[srcRandom] = randomSource;

            // --- Ziele aufsummieren
            float dst[kNumDests] {};
            for (int i = 0; i < numActive; ++i)
                dst[activeDst[i]] += src[activeSrc[i]] * activeAmt[i];

            OscMod modA { dst[dstOscALevel], dst[dstOscAPos], dst[dstOscAPitch] * 24.0f,
                          dst[dstOscAPan], dst[dstOscAUniDetune] };
            OscMod modB { dst[dstOscBLevel], dst[dstOscBPos], dst[dstOscBPitch] * 24.0f,
                          dst[dstOscBPan], dst[dstOscBUniDetune] };
            const FilterMod fm1 { dst[dstF1Cutoff] * 5.0f, dst[dstF1Res], dst[dstF1Drive] };
            const FilterMod fm2 { dst[dstF2Cutoff] * 5.0f, dst[dstF2Res], dst[dstF2Drive] };
            const float voiceGain = juce::jlimit (0.0f, 2.0f, 1.0f + dst[dstVoiceLevel]);

            // Glide: der Abstand zur Zielnote schrumpft exponentiell
            if (glideTime <= 0.0005f)
                glideOffset = 0.0;
            else
                glideOffset *= std::exp (-((double) n / sr) / glideTau);

            const double freq = baseFreq * std::pow (2.0, (double) dst[dstPitch] * 2.0 + glideOffset / 12.0);
            oscA.prepareBlock (params.oscA, freq, sr, modA);
            oscB.prepareBlock (params.oscB, freq, sr, modB);
            filter1.prepareBlock (params.filter1, sr, fm1);
            filter2.prepareBlock (params.filter2, sr, fm2);

            const float subLevel = juce::jlimit (0.0f, 1.5f, subLevelBase + dst[dstSubLevel]);
            const double subFreq = freq * std::pow (2.0, (double) subOctave);
            const double subDt = juce::jmin (0.49, subFreq / sr);

            const float noiseLevel = juce::jlimit (0.0f, 1.5f, noiseLevelBase + dst[dstNoiseLevel]);
            const float noiseGainL = noiseCos * noiseLevel;
            const float noiseGainR = noiseSin * noiseLevel;

            // --- Audio für diese 32 Samples
            for (int i = 0; i < n; ++i)
            {
                // Ziele: Bus 1 (Filter 1), Bus 2 (Filter 2), direkt am Filter vorbei
                float b1l = 0.0f, b1r = 0.0f, b2l = 0.0f, b2r = 0.0f, dl = 0.0f, dr = 0.0f;

                // Zuweisung: 0 = Filter 1, 1 = Filter 2, 2 = beide, 3 = direkt
                auto send = [&] (int route, float sl, float sr_)
                {
                    switch (route)
                    {
                        case 0: b1l += sl; b1r += sr_; break;
                        case 1: b2l += sl; b2r += sr_; break;
                        case 2:
                            b1l += sl; b1r += sr_;
                            if (! serial) { b2l += sl; b2r += sr_; }
                            break;
                        default: dl += sl; dr += sr_; break;
                    }
                };

                {
                    float sl = 0.0f, sr_ = 0.0f;
                    oscA.next (sl, sr_);
                    send (routeA, sl, sr_);
                }
                {
                    float sl = 0.0f, sr_ = 0.0f;
                    oscB.next (sl, sr_);
                    send (routeB, sl, sr_);
                }

                if (subOn)
                {
                    const float s = subLevel * renderWave (subWave, subPhase, subDt);
                    send (routeSub, s, s);
                    subPhase += subDt;
                    if (subPhase >= 1.0)
                        subPhase -= 1.0;
                }

                if (noiseOn)
                {
                    const float nz = noise.next (noiseType, random);
                    send (routeNoise, nz * noiseGainL, nz * noiseGainR);
                }

                float l, r;
                if (serial)
                {
                    // Filter 1 -> Filter 2. Was zu Filter 2 geschickt wurde, kommt dort dazu.
                    filter1.process (b1l, b1r);
                    float xl = b1l + b2l, xr = b1r + b2r;
                    filter2.process (xl, xr);
                    l = xl + dl;
                    r = xr + dr;
                }
                else
                {
                    filter1.process (b1l, b1r);
                    filter2.process (b2l, b2r);
                    l = b1l + b2l + dl;
                    r = b1r + b2r + dr;
                }

                // ENV 1 ist die Lautstärke-Hüllkurve. ENV 2 bis 4 laufen mit und dienen als Quellen.
                const float amp = env[0].next() * noteVelocity * voiceGain * 0.3f;
                for (int e = 1; e < kNumEnvs; ++e)
                    env[e].next();

                l *= amp;
                r *= amp;

                const int outIndex = startSample + chunkStart + i;
                if (numChannels >= 2)
                {
                    output.addSample (0, outIndex, l);
                    output.addSample (1, outIndex, r);
                }
                else if (numChannels == 1)
                {
                    output.addSample (0, outIndex, 0.5f * (l + r));
                }

                if (! env[0].isActive())
                {
                    clearCurrentNote();
                    return;
                }
            }
        }
    }

private:
    void updateEnvelopes()
    {
        for (int i = 0; i < kNumEnvs; ++i)
            env[i].setParams (params.env[i].attack->load(), params.env[i].decay->load(),
                              params.env[i].sustain->load(), params.env[i].release->load());
    }

    const VoiceParams& params;
    AnalogEnv env[kNumEnvs];
    LfoGen lfo[kNumLfos];
    FilterUnit filter1, filter2;
    juce::Random random;

    WavetableOsc oscA, oscB;
    NoiseGen noise;

    int noteNumber = 60;
    double noteFreq = 440.0;
    int pitchWheelValue = 8192;
    double glideOffset = 0.0;
    float staticDetune = 0.0f, driftValue = 0.0f, driftTarget = 0.0f, driftTimer = 0.5f;
    float randomSource = 0.0f;
    float noteVelocity = 1.0f;
    double subPhase = 0.0;
};

// ---------------------------------------------------------------------------
// Synthesizer mit Spielweisen: Poly, Mono (jede Note startet neu), Legato (Noten verbinden sich)
// ---------------------------------------------------------------------------
class ADIOSynth : public juce::Synthesiser
{
public:
    void setModeSource (std::atomic<float>* modePtr) { mode = modePtr; }

    void noteOn (int midiChannel, int midiNoteNumber, float velocity) override
    {
        if (currentMode() == 0)
        {
            held.clear();
            juce::Synthesiser::noteOn (midiChannel, midiNoteNumber, velocity);
            return;
        }

        held.erase (std::remove_if (held.begin(), held.end(), [=] (const Held& h) { return h.note == midiNoteNumber; }), held.end());
        held.push_back ({ midiNoteNumber, velocity });

        // Legato: war schon eine andere Taste gedrückt, verbindet sich die neue Note mit der laufenden
        if (currentMode() == 2 && held.size() > 1)
        {
            if (auto* v = activeMonoVoice())
            {
                v->legatoTo (midiNoteNumber, velocity); // Hüllkurven laufen weiter
                return;
            }
        }

        stopAllVoices();
        juce::Synthesiser::noteOn (midiChannel, midiNoteNumber, velocity);
    }

    void noteOff (int midiChannel, int midiNoteNumber, float velocity, bool allowTailOff) override
    {
        if (currentMode() == 0)
        {
            juce::Synthesiser::noteOff (midiChannel, midiNoteNumber, velocity, allowTailOff);
            return;
        }

        held.erase (std::remove_if (held.begin(), held.end(), [=] (const Held& h) { return h.note == midiNoteNumber; }), held.end());

        if (held.empty())
        {
            stopAllVoices();
            return;
        }

        // Eine andere Taste ist noch gedrückt: zurück zu ihr (die zuletzt gedrückte)
        const auto back = held.back();
        if (auto* v = activeMonoVoice(); v != nullptr && v->getNoteNumber() == midiNoteNumber)
        {
            if (currentMode() == 2)
            {
                v->legatoTo (back.note, back.velocity);
            }
            else
            {
                stopAllVoices();
                juce::Synthesiser::noteOn (midiChannel, back.note, back.velocity);
            }
        }
    }

private:
    struct Held { int note; float velocity; };

    int currentMode() const { return mode != nullptr ? juce::roundToInt (mode->load()) : 0; }

    SynthVoice* activeMonoVoice() const
    {
        for (int i = 0; i < getNumVoices(); ++i)
            if (auto* v = dynamic_cast<SynthVoice*> (getVoice (i)))
                if (v->isVoiceActive())
                    return v;
        return nullptr;
    }

    void stopAllVoices()
    {
        for (int i = 0; i < getNumVoices(); ++i)
            if (auto* v = getVoice (i))
                if (v->isVoiceActive())
                    v->stopNote (0.0f, true);
    }

    std::atomic<float>* mode = nullptr;
    std::vector<Held> held;
};
} // namespace adio
