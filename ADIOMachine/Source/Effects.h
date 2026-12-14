#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

// Effekt-Kette, bewusst ohne JUCE, damit sie sich getrennt testen lässt.
// Jeder der 10 Slots hat einen Typ, einen Mix-Regler und vier Parameter (0 bis 1).
namespace adio
{
inline constexpr int kNumFxSlots = 10;

// Neue Typen nur am Ende anhängen (die Reihenfolge steckt in Presets).
enum FxType
{
    fxNone = 0, fxDrive, fxChorus, fxPhaser, fxDelay, fxReverb, fxCompressor, fxEq,
    kNumFxTypes
};

inline constexpr std::array<const char*, kNumFxTypes> kFxTypeNames {
    "None", "Drive", "Chorus", "Phaser", "Delay", "Reverb", "Compressor", "EQ"
};

// Beschriftung der vier Regler je Typ (für die Oberfläche)
inline const char* fxParamName (int type, int index)
{
    static const char* const names[kNumFxTypes][4] = {
        { "-", "-", "-", "-" },
        { "Drive", "Tone", "Shape", "Output" },
        { "Rate", "Depth", "Delay", "Spread" },
        { "Rate", "Depth", "Feedback", "Center" },
        { "Time", "Feedback", "Tone", "Ping-Pong" },
        { "Size", "Damping", "Pre-Delay", "Width" },
        { "Threshold", "Ratio", "Attack", "Release" },
        { "Low", "Mid", "Mid Freq", "High" }
    };
    if (type < 0 || type >= kNumFxTypes || index < 0 || index > 3)
        return "-";
    return names[type][index];
}

namespace fxutil
{
inline float expMap (float v, float lo, float hi) { return lo * std::pow (hi / lo, std::clamp (v, 0.0f, 1.0f)); }
inline float linMap (float v, float lo, float hi) { return lo + (hi - lo) * std::clamp (v, 0.0f, 1.0f); }
inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
constexpr float kTwoPi = 6.283185307179586f;

// Einpoliger Tiefpass
struct OnePole
{
    float z = 0.0f;
    float process (float x, float a) { z += a * (x - z); return z; }
    static float coef (float freq, double sr) { return 1.0f - std::exp (-kTwoPi * freq / (float) sr); }
};

// Verzögerungsleitung mit linearer Interpolation
struct DelayLine
{
    std::vector<float> buf;
    int pos = 0;

    void resize (int n) { buf.assign ((size_t) std::max (4, n), 0.0f); pos = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    int size() const { return (int) buf.size(); }

    void push (float x)
    {
        buf[(size_t) pos] = x;
        if (++pos >= size())
            pos = 0;
    }

    // delay in Samples (>= 1), 1 = das zuletzt gespeicherte Sample
    float read (float delay) const
    {
        const int n = size();
        delay = std::clamp (delay, 1.0f, (float) (n - 2));
        float rp = (float) pos - delay;
        while (rp < 0.0f) rp += (float) n;
        const int i0 = (int) rp;
        const int i1 = (i0 + 1) % n;
        const float f = rp - (float) i0;
        return buf[(size_t) i0] * (1.0f - f) + buf[(size_t) i1] * f;
    }
};

// Biquad nach den RBJ-Formeln (Direktform 2, transponiert)
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void setPeak (double sr, float f, float q, float gainDb)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * f / (float) sr, c = std::cos (w), s = std::sin (w), al = s / (2.0f * q);
        norm (1.0f + al * A, -2.0f * c, 1.0f - al * A, 1.0f + al / A, -2.0f * c, 1.0f - al / A);
    }
    void setLowShelf (double sr, float f, float gainDb)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * f / (float) sr, c = std::cos (w), s = std::sin (w);
        const float al = s / 2.0f * std::sqrt (2.0f), t = 2.0f * std::sqrt (A) * al;
        norm (A * ((A + 1) - (A - 1) * c + t), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - t),
              (A + 1) + (A - 1) * c + t, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - t);
    }
    void setHighShelf (double sr, float f, float gainDb)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * f / (float) sr, c = std::cos (w), s = std::sin (w);
        const float al = s / 2.0f * std::sqrt (2.0f), t = 2.0f * std::sqrt (A) * al;
        norm (A * ((A + 1) + (A - 1) * c + t), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - t),
              (A + 1) - (A - 1) * c + t, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - t);
    }
    void reset() { z1 = z2 = 0.0f; }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    void norm (float B0, float B1, float B2, float A0, float A1, float A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
};
} // namespace fxutil

// ---------------------------------------------------------------------------
// Ein Effekt verarbeitet nur den Effektanteil. Der Mix-Regler sitzt in der Kette.
// ---------------------------------------------------------------------------
class FxUnit
{
public:
    virtual ~FxUnit() = default;
    virtual void prepare (double sampleRate) { sr = sampleRate; reset(); }
    virtual void reset() {}
    virtual void process (float* l, float* r, int n, const float* p) = 0;

protected:
    double sr = 44100.0;
};

class DriveFx : public FxUnit
{
public:
    void reset() override { lpL = {}; lpR = {}; }
    void process (float* l, float* r, int n, const float* p) override
    {
        using namespace fxutil;
        const float gain = expMap (p[0], 1.0f, 40.0f);
        const float a = OnePole::coef (expMap (p[1], 600.0f, 18000.0f), sr);
        const float shape = p[2];
        const float out = dbToGain (linMap (p[3], -12.0f, 6.0f)) / std::pow (gain, 0.25f);

        auto shapeFn = [&] (float x)
        {
            x *= gain;
            return (1.0f - shape) * std::tanh (x) + shape * std::clamp (x, -1.0f, 1.0f);
        };

        for (int i = 0; i < n; ++i)
        {
            l[i] = lpL.process (shapeFn (l[i]), a) * out;
            r[i] = lpR.process (shapeFn (r[i]), a) * out;
        }
    }

private:
    fxutil::OnePole lpL, lpR;
};

class ChorusFx : public FxUnit
{
public:
    void prepare (double s) override
    {
        sr = s;
        dl.resize ((int) (0.06 * sr));
        dr.resize ((int) (0.06 * sr));
        reset();
    }
    void reset() override { dl.clear(); dr.clear(); phase = 0.0f; }

    void process (float* l, float* r, int n, const float* p) override
    {
        using namespace fxutil;
        const float rate = expMap (p[0], 0.05f, 5.0f);
        const float depth = linMap (p[1], 0.0f, 0.006f) * (float) sr; // Samples
        const float base = linMap (p[2], 0.005f, 0.025f) * (float) sr;
        const float spread = p[3] * 0.25f; // Phasenversatz zwischen links und rechts (bis 90 Grad)
        const float inc = rate / (float) sr;

        for (int i = 0; i < n; ++i)
        {
            dl.push (l[i]);
            dr.push (r[i]);
            const float s1 = std::sin (kTwoPi * phase);
            const float s2 = std::sin (kTwoPi * (phase + 0.25f + spread));
            const float s3 = std::sin (kTwoPi * (phase + 0.5f));
            const float s4 = std::sin (kTwoPi * (phase + 0.75f + spread));
            l[i] = 0.5f * (dl.read (base + depth * s1) + dl.read (base * 1.3f + depth * s3));
            r[i] = 0.5f * (dr.read (base + depth * s2) + dr.read (base * 1.3f + depth * s4));
            phase += inc;
            if (phase >= 1.0f) phase -= 1.0f;
        }
    }

private:
    fxutil::DelayLine dl, dr;
    float phase = 0.0f;
};

class PhaserFx : public FxUnit
{
public:
    void reset() override { for (auto& c : st) for (auto& v : c) v = 0.0f; fbL = fbR = 0.0f; phase = 0.0f; }

    void process (float* l, float* r, int n, const float* p) override
    {
        using namespace fxutil;
        const float rate = expMap (p[0], 0.05f, 6.0f);
        const float depth = p[1];
        const float fb = linMap (p[2], 0.0f, 0.9f);
        const float center = expMap (p[3], 200.0f, 2500.0f);
        const float inc = rate / (float) sr;

        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const float ph = phase + (ch ? 0.25f : 0.0f);
                const float mod = std::sin (kTwoPi * ph);
                const float f = std::clamp (center * std::pow (2.0f, mod * depth * 2.0f), 30.0f, (float) sr * 0.45f);
                const float t = std::tan (3.14159265f * f / (float) sr);
                const float a = (t - 1.0f) / (t + 1.0f);

                float& fbState = ch ? fbR : fbL;
                float x = (ch ? r[i] : l[i]) + fb * fbState;
                for (int s = 0; s < 4; ++s)
                {
                    const float y = a * x + st[ch][s];
                    st[ch][s] = x - a * y;
                    x = y;
                }
                fbState = x;
                (ch ? r[i] : l[i]) = x;
            }
            phase += inc;
            if (phase >= 1.0f) phase -= 1.0f;
        }
    }

private:
    float st[2][4] {};
    float fbL = 0.0f, fbR = 0.0f, phase = 0.0f;
};

class DelayFx : public FxUnit
{
public:
    void prepare (double s) override
    {
        sr = s;
        dl.resize ((int) (2.1 * sr));
        dr.resize ((int) (2.1 * sr));
        reset();
    }
    void reset() override { dl.clear(); dr.clear(); lpL = {}; lpR = {}; smoothTime = -1.0f; }

    void process (float* l, float* r, int n, const float* p) override
    {
        using namespace fxutil;
        const float target = expMap (p[0], 0.02f, 1.0f) * (float) sr;
        const float fb = linMap (p[1], 0.0f, 0.95f);
        const float a = OnePole::coef (expMap (p[2], 800.0f, 16000.0f), sr);
        const float pp = p[3];
        if (smoothTime < 0.0f)
            smoothTime = target;
        const float glide = 1.0f - std::exp (-1.0f / (0.05f * (float) sr)); // 50 ms Glättung gegen Knacken

        for (int i = 0; i < n; ++i)
        {
            smoothTime += glide * (target - smoothTime);
            const float outL = dl.read (smoothTime);
            const float outR = dr.read (smoothTime);

            const float fbL = lpL.process ((outL * (1.0f - pp) + outR * pp) * fb, a);
            const float fbR = lpR.process ((outR * (1.0f - pp) + outL * pp) * fb, a);
            dl.push (l[i] + fbL);
            dr.push (r[i] + fbR);

            l[i] = outL;
            r[i] = outR;
        }
    }

private:
    fxutil::DelayLine dl, dr;
    fxutil::OnePole lpL, lpR;
    float smoothTime = -1.0f;
};

// Hall nach dem Freeverb-Prinzip (acht Kammfilter, vier Allpässe je Kanal)
class ReverbFx : public FxUnit
{
public:
    void prepare (double s) override
    {
        sr = s;
        const float k = (float) (sr / 44100.0);
        static const int combT[8] { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        static const int apT[4] { 556, 441, 341, 225 };
        for (int ch = 0; ch < 2; ++ch)
        {
            const int spread = ch ? 23 : 0;
            for (int i = 0; i < 8; ++i) comb[ch][i].init ((int) ((combT[i] + spread) * k));
            for (int i = 0; i < 4; ++i) ap[ch][i].init ((int) ((apT[i] + spread) * k));
        }
        pre.resize ((int) (0.12 * sr));
        reset();
    }

    void reset() override
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            for (auto& c : comb[ch]) c.clear();
            for (auto& a : ap[ch]) a.clear();
        }
        pre.clear();
    }

    void process (float* l, float* r, int n, const float* p) override
    {
        using namespace fxutil;
        const float room = 0.70f + 0.28f * p[0];
        const float damp = 0.5f * p[1];
        const float preSamples = linMap (p[2], 0.0f, 0.1f) * (float) sr;
        const float wet1 = 0.5f * p[3] + 0.5f, wet2 = 0.5f * (1.0f - p[3]);

        for (int i = 0; i < n; ++i)
        {
            pre.push ((l[i] + r[i]) * 0.015f);
            const float in = preSamples < 1.0f ? (l[i] + r[i]) * 0.015f : pre.read (preSamples);

            float oL = 0.0f, oR = 0.0f;
            for (int c = 0; c < 8; ++c)
            {
                oL += comb[0][c].process (in, room, damp);
                oR += comb[1][c].process (in, room, damp);
            }
            for (int a = 0; a < 4; ++a)
            {
                oL = ap[0][a].process (oL);
                oR = ap[1][a].process (oR);
            }
            l[i] = (oL * wet1 + oR * wet2) * 3.0f;
            r[i] = (oR * wet1 + oL * wet2) * 3.0f;
        }
    }

private:
    struct Comb
    {
        std::vector<float> b; int pos = 0; float store = 0.0f;
        void init (int n) { b.assign ((size_t) std::max (8, n), 0.0f); pos = 0; store = 0.0f; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); pos = 0; store = 0.0f; }
        float process (float x, float feedback, float damp)
        {
            const float y = b[(size_t) pos];
            store = y * (1.0f - damp) + store * damp;
            b[(size_t) pos] = x + store * feedback;
            if (++pos >= (int) b.size()) pos = 0;
            return y;
        }
    };
    struct Allpass
    {
        std::vector<float> b; int pos = 0;
        void init (int n) { b.assign ((size_t) std::max (8, n), 0.0f); pos = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); pos = 0; }
        float process (float x)
        {
            const float y = b[(size_t) pos];
            const float out = -x + y;
            b[(size_t) pos] = x + y * 0.5f;
            if (++pos >= (int) b.size()) pos = 0;
            return out;
        }
    };

    Comb comb[2][8];
    Allpass ap[2][4];
    fxutil::DelayLine pre;
};

class CompressorFx : public FxUnit
{
public:
    void reset() override { env = 0.0f; }

    void process (float* l, float* r, int n, const float* p) override
    {
        using namespace fxutil;
        const float thresholdDb = linMap (p[0], -40.0f, 0.0f);
        const float ratio = expMap (p[1], 1.0f, 20.0f);
        const float atk = 1.0f - std::exp (-1.0f / (expMap (p[2], 0.1f, 50.0f) * 0.001f * (float) sr));
        const float rel = 1.0f - std::exp (-1.0f / (expMap (p[3], 20.0f, 1000.0f) * 0.001f * (float) sr));
        const float makeupDb = -thresholdDb * (1.0f - 1.0f / ratio) * 0.5f; // grobe automatische Anhebung
        const float makeup = dbToGain (makeupDb);

        for (int i = 0; i < n; ++i)
        {
            const float level = std::max (std::abs (l[i]), std::abs (r[i]));
            env += (level > env ? atk : rel) * (level - env);
            const float envDb = 20.0f * std::log10 (std::max (env, 1.0e-6f));
            const float over = envDb - thresholdDb;
            const float reductionDb = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
            const float g = dbToGain (-reductionDb) * makeup;
            l[i] *= g;
            r[i] *= g;
        }
    }

private:
    float env = 0.0f;
};

class EqFx : public FxUnit
{
public:
    void reset() override { for (auto& c : bq) for (auto& b : c) b.reset(); }

    void process (float* l, float* r, int n, const float* p) override
    {
        using namespace fxutil;
        for (int ch = 0; ch < 2; ++ch)
        {
            bq[ch][0].setLowShelf (sr, 120.0f, linMap (p[0], -12.0f, 12.0f));
            bq[ch][1].setPeak (sr, expMap (p[2], 200.0f, 5000.0f), 1.0f, linMap (p[1], -12.0f, 12.0f));
            bq[ch][2].setHighShelf (sr, 6000.0f, linMap (p[3], -12.0f, 12.0f));
        }
        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = r[i];
            for (int s = 0; s < 3; ++s)
            {
                a = bq[0][s].process (a);
                b = bq[1][s].process (b);
            }
            l[i] = a;
            r[i] = b;
        }
    }

private:
    fxutil::Biquad bq[2][3];
};

// ---------------------------------------------------------------------------
// Die Kette: 10 Slots hintereinander
// ---------------------------------------------------------------------------
struct FxSlotSettings
{
    int type = fxNone;
    bool on = false;
    float mix = 0.5f;
    float p[4] { 0.5f, 0.5f, 0.5f, 0.5f };
};

class FxChain
{
public:
    static constexpr int kBlock = 512;

    FxChain()
    {
        for (auto& slot : slots)
        {
            slot.units[fxDrive] = std::make_unique<DriveFx>();
            slot.units[fxChorus] = std::make_unique<ChorusFx>();
            slot.units[fxPhaser] = std::make_unique<PhaserFx>();
            slot.units[fxDelay] = std::make_unique<DelayFx>();
            slot.units[fxReverb] = std::make_unique<ReverbFx>();
            slot.units[fxCompressor] = std::make_unique<CompressorFx>();
            slot.units[fxEq] = std::make_unique<EqFx>();
        }
    }

    void prepare (double sampleRate)
    {
        for (auto& slot : slots)
            for (auto& u : slot.units)
                if (u)
                    u->prepare (sampleRate);
        wetL.assign (kBlock, 0.0f);
        wetR.assign (kBlock, 0.0f);
    }

    void reset()
    {
        for (auto& slot : slots)
            for (auto& u : slot.units)
                if (u)
                    u->reset();
    }

    void set (int index, const FxSlotSettings& s) { slots[(size_t) index].settings = s; }

    void process (float* l, float* r, int numSamples)
    {
        for (int start = 0; start < numSamples; start += kBlock)
        {
            const int n = std::min (kBlock, numSamples - start);
            for (auto& slot : slots)
            {
                const auto& s = slot.settings;
                if (! s.on || s.type <= fxNone || s.type >= kNumFxTypes || ! slot.units[(size_t) s.type])
                    continue;

                float* dl = l + start;
                float* dr = r + start;
                std::copy (dl, dl + n, wetL.begin());
                std::copy (dr, dr + n, wetR.begin());
                slot.units[(size_t) s.type]->process (wetL.data(), wetR.data(), n, s.p);

                const float m = std::clamp (s.mix, 0.0f, 1.0f);
                for (int i = 0; i < n; ++i)
                {
                    dl[i] += m * (wetL[(size_t) i] - dl[i]);
                    dr[i] += m * (wetR[(size_t) i] - dr[i]);
                }
            }
        }
    }

private:
    struct Slot
    {
        FxSlotSettings settings;
        std::array<std::unique_ptr<FxUnit>, kNumFxTypes> units;
    };
    std::array<Slot, kNumFxSlots> slots;
    std::vector<float> wetL, wetR;
};
} // namespace adio
