#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Arpeggiator ohne JUCE, damit er sich getrennt testen lässt.
// Er läuft auf dem Raster des Hosts (Beat-Position), damit die Noten im Takt liegen.
namespace adio
{
enum ArpPattern { arpUp = 0, arpDown, arpUpDown, arpRandom, arpAsPlayed, kNumArpPatterns };

inline constexpr std::array<const char*, kNumArpPatterns> kArpPatternNames { "Up", "Down", "Up/Down", "Random", "As Played" };

// Schrittlänge in Vierteln
inline constexpr std::array<double, 6> kArpRateBeats { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
inline constexpr std::array<const char*, 6> kArpRateNames { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };

struct ArpSettings
{
    int pattern = arpUp;
    int rate = 3;        // Index in kArpRateBeats
    int octaves = 1;     // 1 bis 4
    float gate = 0.6f;   // Anteil der Schrittlänge, in dem die Note klingt
};

struct ArpEvent
{
    int sample = 0;
    int note = 0;
    float velocity = 0.8f;
    bool on = true;
};

class Arpeggiator
{
public:
    void noteOn (int note, float velocity)
    {
        for (auto& h : held)
            if (h.note == note) { h.velocity = velocity; return; }
        held.push_back ({ note, velocity });
    }

    void noteOff (int note)
    {
        held.erase (std::remove_if (held.begin(), held.end(), [note] (const Held& h) { return h.note == note; }), held.end());
    }

    // Alles stoppen (Arpeggiator aus, Transport-Stopp). Gibt das Ende der klingenden Note zurück.
    void reset (std::vector<ArpEvent>& out, int sample = 0)
    {
        held.clear();
        if (sounding >= 0)
            out.push_back ({ sample, sounding, 0.0f, false });
        sounding = -1;
        stepIndex = 0;
    }

    bool hasNotes() const { return ! held.empty(); }

    // Block verarbeiten. beatStart = Position des Blockanfangs in Vierteln.
    void process (int numSamples, double bpm, double beatStart, double sampleRate,
                  const ArpSettings& s, std::vector<ArpEvent>& out)
    {
        const double beatsPerSample = bpm / (60.0 * sampleRate);
        const double stepBeats = kArpRateBeats[(size_t) std::clamp (s.rate, 0, (int) kArpRateBeats.size() - 1)];
        const double beatEnd = beatStart + numSamples * beatsPerSample;

        std::vector<ArpEvent> events;

        // Alle Tasten losgelassen: laufende Note beenden
        if (held.empty() && sounding >= 0)
        {
            events.push_back ({ 0, sounding, 0.0f, false });
            sounding = -1;
            stepIndex = 0;
        }

        // Ende der laufenden Note (Gate)
        if (sounding >= 0 && offBeat >= beatStart && offBeat < beatEnd)
        {
            events.push_back ({ toSample (offBeat, beatStart, beatsPerSample, numSamples), sounding, 0.0f, false });
            sounding = -1;
        }

        // Schritte, die in diesen Block fallen
        if (! held.empty())
        {
            long long k = (long long) std::ceil (beatStart / stepBeats - 1.0e-9);
            for (; (double) k * stepBeats < beatEnd - 1.0e-12; ++k)
            {
                const double stepBeat = (double) k * stepBeats;
                const int pos = toSample (stepBeat, beatStart, beatsPerSample, numSamples);

                if (sounding >= 0)
                {
                    events.push_back ({ pos, sounding, 0.0f, false });
                    sounding = -1;
                }

                const auto seq = buildSequence (s);
                if (seq.empty())
                    break;

                const auto pick = pickStep (seq, s.pattern);
                sounding = pick.note;
                offBeat = stepBeat + stepBeats * std::clamp (s.gate, 0.05f, 1.0f);
                events.push_back ({ pos, pick.note, pick.velocity, true });

                // Gate kürzer als der Rest des Blocks: Ende gleich einplanen
                if (offBeat < beatEnd)
                {
                    events.push_back ({ toSample (offBeat, beatStart, beatsPerSample, numSamples), pick.note, 0.0f, false });
                    sounding = -1;
                }
                ++stepIndex;
            }
        }

        // Note-offs vor Note-ons bei gleicher Position
        std::stable_sort (events.begin(), events.end(), [] (const ArpEvent& a, const ArpEvent& b)
        {
            if (a.sample != b.sample) return a.sample < b.sample;
            return a.on < b.on;
        });
        out.insert (out.end(), events.begin(), events.end());
    }

private:
    struct Held { int note; float velocity; };
    struct Pick { int note; float velocity; };

    static int toSample (double beat, double beatStart, double beatsPerSample, int numSamples)
    {
        return std::clamp ((int) std::lround ((beat - beatStart) / beatsPerSample), 0, std::max (0, numSamples - 1));
    }

    std::vector<Held> buildSequence (const ArpSettings& s) const
    {
        std::vector<Held> base (held);
        if (s.pattern != arpAsPlayed)
            std::sort (base.begin(), base.end(), [] (const Held& a, const Held& b) { return a.note < b.note; });

        std::vector<Held> seq;
        for (int o = 0; o < std::clamp (s.octaves, 1, 4); ++o)
            for (auto h : base)
                if (h.note + 12 * o <= 127)
                    seq.push_back ({ h.note + 12 * o, h.velocity });
        return seq;
    }

    Pick pickStep (const std::vector<Held>& seq, int pattern)
    {
        const int n = (int) seq.size();
        int idx = 0;

        switch (pattern)
        {
            case arpDown:
                idx = n - 1 - (int) (stepIndex % n);
                break;
            case arpUpDown:
            {
                if (n == 1) { idx = 0; break; }
                const int period = 2 * n - 2;
                const int i = (int) (stepIndex % period);
                idx = i < n ? i : period - i;
                break;
            }
            case arpRandom:
                rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                idx = (int) (rng % (uint32_t) n);
                break;
            default:
                idx = (int) (stepIndex % n);
                break;
        }
        return { seq[(size_t) idx].note, seq[(size_t) idx].velocity };
    }

    std::vector<Held> held;
    int sounding = -1;
    double offBeat = 0.0;
    long long stepIndex = 0;
    uint32_t rng = 2463534242u;
};
} // namespace adio
