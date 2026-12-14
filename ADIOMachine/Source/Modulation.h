#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Bausteine der Modulation, bewusst ohne JUCE, damit sie sich getrennt testen lassen.
namespace adio
{
inline constexpr int kNumEnvs = 4;
inline constexpr int kNumLfos = 4;
inline constexpr int kNumMacros = 4;
inline constexpr int kNumModSlots = 32;

// Quellen der Mod-Matrix. Neue Quellen nur am Ende anhängen (Reihenfolge steckt in Presets).
enum Source
{
    srcNone = 0,
    srcEnv1, srcEnv2, srcEnv3, srcEnv4,
    srcLfo1, srcLfo2, srcLfo3, srcLfo4,
    srcVelocity, srcKey, srcModWheel, srcAftertouch,
    srcMacro1, srcMacro2, srcMacro3, srcMacro4,
    srcRandom,
    kNumSources
};

inline constexpr std::array<const char*, kNumSources> kSourceNames {
    "None", "Env 1", "Env 2", "Env 3", "Env 4",
    "LFO 1", "LFO 2", "LFO 3", "LFO 4",
    "Velocity", "Key", "Mod Wheel", "Aftertouch",
    "Macro 1", "Macro 2", "Macro 3", "Macro 4",
    "Random"
};

// Ziele der Mod-Matrix. Neue Ziele nur am Ende anhängen.
enum Dest
{
    dstNone = 0,
    dstOscALevel, dstOscAPos, dstOscAPitch, dstOscAPan, dstOscAUniDetune,
    dstOscBLevel, dstOscBPos, dstOscBPitch, dstOscBPan, dstOscBUniDetune,
    dstSubLevel, dstNoiseLevel,
    dstF1Cutoff, dstF1Res, dstF1Drive,
    dstF2Cutoff, dstF2Res, dstF2Drive,
    dstVoiceLevel, dstPitch,
    kNumDests
};

inline constexpr std::array<const char*, kNumDests> kDestNames {
    "None",
    "A Level", "A Position", "A Pitch", "A Pan", "A Uni Detune",
    "B Level", "B Position", "B Pitch", "B Pan", "B Uni Detune",
    "Sub Level", "Noise Level",
    "F1 Cutoff", "F1 Resonance", "F1 Drive",
    "F2 Cutoff", "F2 Resonance", "F2 Drive",
    "Voice Level", "Pitch (all)"
};

static_assert (kSourceNames[kNumSources - 1] != nullptr, "Quellen-Liste unvollständig");
static_assert (kDestNames[kNumDests - 1] != nullptr, "Ziel-Liste unvollständig");

// ---------------------------------------------------------------------------
// Analoge Hüllkurve: Verläufe wie bei einer RC-Schaltung (exponentiell).
// Der Anstieg zielt über 1,0 hinaus (1,2), dadurch beginnt er steil und endet
// weich, wie bei analogen Hüllkurven. Zeiten sind die Zeit bis ca. 99 %.
// ---------------------------------------------------------------------------
class AnalogEnv
{
public:
    void setSampleRate (double sr) { sampleRate = sr; update(); }

    void setParams (float a, float d, float s, float r)
    {
        if (a == attack && d == decay && s == sustain && r == release)
            return;
        attack = a; decay = d; sustain = s; release = r;
        update();
    }

    void noteOn()  { stage = Stage::attack; }
    void noteOff() { if (stage != Stage::idle) stage = Stage::release; }
    void reset()   { stage = Stage::idle; level = 0.0f; }

    bool isActive() const noexcept { return stage != Stage::idle; }
    float value() const noexcept { return level; }

    float next() noexcept
    {
        switch (stage)
        {
            case Stage::attack:
                level += (1.2f - level) * aCoef;
                if (level >= 1.0f)
                {
                    level = 1.0f;
                    stage = Stage::decay;
                }
                break;

            case Stage::decay:
                level += (sustain - level) * dCoef;
                if (std::abs (level - sustain) < 1.0e-4f)
                {
                    level = sustain;
                    stage = Stage::sustain;
                }
                break;

            case Stage::sustain:
                level += (sustain - level) * 0.01f; // folgt dem Regler weich
                break;

            case Stage::release:
                level += (0.0f - level) * rCoef;
                if (level < 1.0e-4f)
                {
                    level = 0.0f;
                    stage = Stage::idle;
                }
                break;

            case Stage::idle:
                break;
        }
        return level;
    }

private:
    enum class Stage { idle, attack, decay, sustain, release };

    void update()
    {
        auto coef = [this] (float seconds, float constants)
        {
            const double samples = std::max (1.0, (double) seconds * sampleRate);
            return (float) (1.0 - std::exp (-(double) constants / samples));
        };
        aCoef = coef (std::max (0.0005f, attack), 1.79f);  // 0 -> 1 beim Ziel 1,2
        dCoef = coef (std::max (0.0005f, decay), 4.6f);
        rCoef = coef (std::max (0.0005f, release), 4.6f);
    }

    double sampleRate = 44100.0;
    Stage stage = Stage::idle;
    float level = 0.0f;
    float attack = -1.0f, decay = -1.0f, sustain = -1.0f, release = -1.0f;
    float aCoef = 0.01f, dCoef = 0.001f, rCoef = 0.001f;
};

// ---------------------------------------------------------------------------
// LFO pro Stimme. Ausgabe von -1 bis +1.
// Formen: 0 Sine, 1 Triangle, 2 Saw, 3 Square, 4 Sample&Hold, 5 Smooth Random
// ---------------------------------------------------------------------------
class LfoGen
{
public:
    void start (bool retrigger, uint32_t seed)
    {
        rng = seed | 1u;
        phase = retrigger ? 0.0 : (double) randomUnit();
        fade = 0.0f;
        prevRand = randomBipolar();
        nextRand = randomBipolar();
    }

    // Läuft um dtSeconds weiter und liefert den neuen Wert
    float advance (float rateHz, int shape, float fadeSeconds, double dtSeconds)
    {
        phase += (double) rateHz * dtSeconds;
        while (phase >= 1.0)
        {
            phase -= 1.0;
            prevRand = nextRand;
            nextRand = randomBipolar();
        }

        fade = fadeSeconds <= 0.001f ? 1.0f : std::min (1.0f, fade + (float) dtSeconds / fadeSeconds);

        const float p = (float) phase;
        float v = 0.0f;
        switch (shape)
        {
            case 0: v = std::sin (6.2831853f * p); break;
            case 1: v = 4.0f * std::abs (p - 0.5f) - 1.0f; break;
            case 2: v = 2.0f * p - 1.0f; break;
            case 3: v = p < 0.5f ? 1.0f : -1.0f; break;
            case 4: v = prevRand; break;
            default:
            {
                const float t = p * p * (3.0f - 2.0f * p);
                v = prevRand + t * (nextRand - prevRand);
                break;
            }
        }
        return v * fade;
    }

private:
    float randomUnit()
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return (float) (rng >> 8) / 16777216.0f;
    }
    float randomBipolar() { return randomUnit() * 2.0f - 1.0f; }

    uint32_t rng = 1u;
    double phase = 0.0;
    float fade = 1.0f;
    float prevRand = 0.0f, nextRand = 0.0f;
};
} // namespace adio
