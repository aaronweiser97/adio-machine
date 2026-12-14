#pragma once

#include <array>
#include <cmath>
#include <functional>
#include <vector>

// Bewusst ohne JUCE-Abhängigkeit, damit sich die Erzeugung separat testen lässt.
namespace adio
{
// Eine Wavetable besteht aus mehreren Frames (Wellenformen), zwischen denen
// per Position überblendet wird. Jeder Frame existiert in mehreren Mip-Stufen:
// höhere Stufen enthalten weniger Obertöne und werden für hohe Töne genutzt,
// damit nichts über die halbe Abtastrate hinausreicht (kein Aliasing).
class Wavetable
{
public:
    static constexpr int kSize = 2048;       // Samples pro Zyklus
    static constexpr int kMaxHarmonics = 512; // Obertöne in Mip-Stufe 0
    static constexpr int kMips = 10;         // Stufe m hat kMaxHarmonics >> m Obertöne

    // Das Rezept füllt amp[1..kMaxHarmonics] mit vorzeichenbehafteten Sinus-Amplituden.
    using Recipe = std::function<void (int frame, int numFrames, float* amp)>;

    void build (int numFrames, const Recipe& recipe);

    int numFrames() const noexcept { return frames; }

    // Zeigt auf kSize + 1 Samples (das letzte entspricht dem ersten, für die Interpolation)
    const float* cycle (int frame, int mip) const noexcept
    {
        return data.data() + ((size_t) frame * kMips + (size_t) mip) * (kSize + 1);
    }

    // Welche Mip-Stufe passt zu dieser Frequenz bei dieser Abtastrate?
    static int mipFor (double freq, double sampleRate) noexcept;

private:
    int frames = 1;
    std::vector<float> data;
};

inline constexpr std::array<const char*, 8> kTableNames {
    "Sine", "Triangle", "Saw", "Square",
    "Basic Morph", "Digital Grit", "Hollow Vowel", "Glass"
};

// Alle eingebauten Wavetables. Wird beim ersten Zugriff erzeugt (thread-sicher).
class WavetableBank
{
public:
    static const WavetableBank& get();

    int size() const noexcept { return (int) tables.size(); }
    const Wavetable& at (int index) const noexcept { return tables[(size_t) index]; }

private:
    WavetableBank();
    std::array<Wavetable, 8> tables;
};
} // namespace adio
