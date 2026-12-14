#include "Wavetables.h"

#include <algorithm>

namespace adio
{
namespace
{
constexpr double kTwoPi = 6.283185307179586476925286766559;
constexpr float kPi = 3.14159265358979323846f;

const std::vector<float>& sineTable()
{
    static const std::vector<float> table = []
    {
        std::vector<float> t ((size_t) Wavetable::kSize);
        for (int i = 0; i < Wavetable::kSize; ++i)
            t[(size_t) i] = (float) std::sin (kTwoPi * i / Wavetable::kSize);
        return t;
    }();
    return table;
}

// Vorzeichenbehaftete Amplitude des k-ten Obertons der Grundformen
float shapeAmp (int shape, int k)
{
    switch (shape)
    {
        case 0: return k == 1 ? 1.0f : 0.0f;                                    // Sine
        case 1: return (k & 1) ? ((((k - 1) / 2) & 1) ? -1.0f : 1.0f) / (float) (k * k) : 0.0f; // Triangle
        case 2: return 1.0f / (float) k;                                        // Saw
        default: return (k & 1) ? 1.0f / (float) k : 0.0f;                      // Square
    }
}
} // namespace

void Wavetable::build (int numFrames, const Recipe& recipe)
{
    frames = std::max (1, numFrames);
    data.assign ((size_t) frames * kMips * (kSize + 1), 0.0f);

    const auto& sine = sineTable();
    std::vector<float> amp ((size_t) kMaxHarmonics + 1);

    for (int f = 0; f < frames; ++f)
    {
        std::fill (amp.begin(), amp.end(), 0.0f);
        recipe (f, frames, amp.data());

        float* frameBase = data.data() + (size_t) f * kMips * (kSize + 1);

        // Additive Synthese: Jede Mip-Stufe summiert nur die erlaubten Obertöne
        for (int m = 0; m < kMips; ++m)
        {
            float* out = frameBase + (size_t) m * (kSize + 1);
            const int maxH = kMaxHarmonics >> m;

            for (int k = 1; k <= maxH; ++k)
            {
                const float a = amp[(size_t) k];
                if (a == 0.0f)
                    continue;

                int idx = 0;
                for (int n = 0; n < kSize; ++n)
                {
                    out[n] += a * sine[(size_t) idx];
                    idx = (idx + k) & (kSize - 1);
                }
            }
        }

        // Jeden Frame anhand der vollen Stufe 0 auf Spitze 0,9 normieren,
        // dieselbe Verstärkung gilt für alle Stufen. So bleibt die Lautstärke
        // beim Überblenden zwischen den Frames gleichmäßig.
        float peak = 0.0f;
        for (int n = 0; n < kSize; ++n)
            peak = std::max (peak, std::abs (frameBase[n]));

        const float gain = peak > 1.0e-6f ? 0.9f / peak : 1.0f;

        for (int m = 0; m < kMips; ++m)
        {
            float* out = frameBase + (size_t) m * (kSize + 1);
            for (int n = 0; n < kSize; ++n)
                out[n] *= gain;
            out[kSize] = out[0]; // Schutz-Sample für die lineare Interpolation
        }
    }
}

int Wavetable::mipFor (double freq, double sampleRate) noexcept
{
    if (freq <= 0.0)
        return 0;

    const double allowed = 0.5 * sampleRate / freq; // Obertöne unterhalb der halben Abtastrate
    if (allowed >= kMaxHarmonics)
        return 0;
    if (allowed < 1.0)
        return kMips - 1;

    const int m = (int) std::ceil (std::log2 ((double) kMaxHarmonics / allowed));
    return std::min (kMips - 1, std::max (0, m));
}

WavetableBank::WavetableBank()
{
    // 0 bis 3: Grundwellenformen mit je einem Frame
    for (int s = 0; s < 4; ++s)
    {
        tables[(size_t) s].build (1, [s] (int, int, float* a)
        {
            for (int k = 1; k <= Wavetable::kMaxHarmonics; ++k)
                a[k] = shapeAmp (s, k);
        });
    }

    // 4: Basic Morph, überblendet Sine > Triangle > Saw > Square
    tables[4].build (32, [] (int f, int n, float* a)
    {
        const float t = 3.0f * (float) f / (float) (n - 1);
        const int i = std::min (2, (int) t);
        const float fr = t - (float) i;
        for (int k = 1; k <= Wavetable::kMaxHarmonics; ++k)
            a[k] = (1.0f - fr) * shapeAmp (i, k) + fr * shapeAmp (i + 1, k);
    });

    // 5: Digital Grit, kammartige Obertonmuster mit zufälligen Vorzeichen
    tables[5].build (32, [] (int f, int n, float* a)
    {
        const int step = 1 + (f * 7) / (n - 1); // 1 bis 8
        for (int k = 1; k <= Wavetable::kMaxHarmonics; ++k)
        {
            const unsigned h = (unsigned) k * 2654435761u;
            const float sign = ((h >> 16) & 1u) ? -1.0f : 1.0f;
            const float weight = (k % step) == 0 ? 1.0f : 0.25f;
            a[k] = sign * weight / std::pow ((float) k, 0.7f);
        }
    });

    // 6: Hollow Vowel, wandernde Formantbereiche wie ein Vokal
    tables[6].build (32, [] (int f, int n, float* a)
    {
        const float c = 2.0f + 22.0f * (float) f / (float) (n - 1);
        for (int k = 1; k <= Wavetable::kMaxHarmonics; ++k)
        {
            const float x1 = ((float) k - c) / (0.6f + 0.15f * c);
            const float x2 = ((float) k - 2.2f * c) / (1.0f + 0.2f * c);
            a[k] = (std::exp (-x1 * x1) + 0.4f * std::exp (-x2 * x2)) / std::sqrt ((float) k);
        }
        a[1] += 0.3f;
    });

    // 7: Glass, glockenartige Obertonwellen
    tables[7].build (32, [] (int f, int n, float* a)
    {
        const float w = kPi * (float) f / (float) (n - 1);
        for (int k = 1; k <= Wavetable::kMaxHarmonics; ++k)
            a[k] = (0.5f + 0.5f * std::cos ((float) k * w)) / std::pow ((float) k, 0.9f);
    });
}

const WavetableBank& WavetableBank::get()
{
    static const WavetableBank bank;
    return bank;
}
} // namespace adio
