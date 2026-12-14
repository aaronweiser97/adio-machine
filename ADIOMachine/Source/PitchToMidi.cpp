#include "PitchToMidi.h"

#include <algorithm>
#include <cmath>

namespace adio
{
namespace
{
float freqToMidi (float f) { return 69.0f + 12.0f * std::log2 (f / 440.0f); }

float median (std::vector<float> v)
{
    if (v.empty())
        return 0.0f;
    std::sort (v.begin(), v.end());
    return v[v.size() / 2];
}
} // namespace

std::vector<PitchFrame> detectPitch (const float* audio, size_t numSamples, double sr,
                                     const PitchToMidiSettings& s)
{
    std::vector<PitchFrame> frames;

    const int W = s.window;
    const int tauMax = (int) std::ceil (sr / s.minFreq);
    const int tauMin = std::max (2, (int) std::floor (sr / s.maxFreq));
    const size_t need = (size_t) (W + tauMax + 1);

    if (numSamples < need)
        return frames;

    std::vector<float> d ((size_t) tauMax + 1), dn ((size_t) tauMax + 1);

    for (size_t pos = 0; pos + need <= numSamples; pos += (size_t) s.hop)
    {
        const float* x = audio + pos;

        PitchFrame f;
        f.time = ((double) pos + 0.5 * W) / sr;

        double energy = 0.0;
        for (int j = 0; j < W; ++j)
            energy += (double) x[j] * x[j];
        f.rms = (float) std::sqrt (energy / W);

        // Differenzfunktion
        d[0] = 0.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double sum = 0.0;
            for (int j = 0; j < W; ++j)
            {
                const double diff = (double) x[j] - (double) x[j + tau];
                sum += diff * diff;
            }
            d[(size_t) tau] = (float) sum;
        }

        // Kumulativ gemittelt und normiert
        dn[0] = 1.0f;
        double running = 0.0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += d[(size_t) tau];
            dn[(size_t) tau] = running > 1.0e-12 ? (float) (d[(size_t) tau] * tau / running) : 1.0f;
        }

        // Erstes Minimum unter der Schwelle suchen
        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (dn[(size_t) tau] < s.yinThreshold)
            {
                while (tau + 1 < tauMax && dn[(size_t) tau + 1] < dn[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        }

        if (best < 0)
        {
            // Kein klares Minimum: das tiefste nehmen, aber mit niedriger Sicherheit
            float lowest = 2.0f;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (dn[(size_t) tau] < lowest)
                {
                    lowest = dn[(size_t) tau];
                    best = tau;
                }
        }

        if (best >= tauMin && best < tauMax)
        {
            // Parabel durch drei Punkte für Werte zwischen den Samples
            const float a = dn[(size_t) best - 1], b = dn[(size_t) best], c = dn[(size_t) best + 1];
            const float denom = a - 2.0f * b + c;
            const float shift = std::abs (denom) > 1.0e-9f ? 0.5f * (a - c) / denom : 0.0f;
            const float tauF = (float) best + std::max (-1.0f, std::min (1.0f, shift));

            f.freq = (float) (sr / tauF);
            f.confidence = std::max (0.0f, std::min (1.0f, 1.0f - b));
        }

        frames.push_back (f);
    }

    return frames;
}

std::vector<DetectedNote> segmentNotes (const std::vector<PitchFrame>& frames,
                                        const PitchToMidiSettings& s, double)
{
    std::vector<DetectedNote> notes;
    const size_t n = frames.size();
    if (n == 0)
        return notes;

    // Lautstärkeschwelle relativ zur lautesten Stelle (95. Perzentil)
    std::vector<float> rmsSorted;
    for (auto& f : frames)
        rmsSorted.push_back (f.rms);
    std::sort (rmsSorted.begin(), rmsSorted.end());
    const float p95 = rmsSorted[std::min (n - 1, (size_t) ((double) n * 0.95))];
    const float rmsThresh = std::max (0.003f, 0.12f * p95);

    const double hopSec = n > 1 ? frames[1].time - frames[0].time : 0.01;

    std::vector<char> voiced (n, 0);
    std::vector<float> midi (n, 0.0f);

    for (size_t i = 0; i < n; ++i)
    {
        voiced[i] = frames[i].freq > 0.0f && frames[i].confidence >= s.minConfidence && frames[i].rms >= rmsThresh;
        if (voiced[i])
            midi[i] = freqToMidi (frames[i].freq);
    }

    // Einzelne Ausreißer glätten: Median über 5 Fenster, nur aus gültigen Nachbarn
    std::vector<float> smooth (midi);
    for (size_t i = 0; i < n; ++i)
    {
        if (! voiced[i])
            continue;
        std::vector<float> w;
        for (size_t k = (i >= 2 ? i - 2 : 0); k <= std::min (n - 1, i + 2); ++k)
            if (voiced[k])
                w.push_back (midi[k]);
        smooth[i] = median (w);
    }

    // Kurze Lücken (1 bis 2 Fenster) überbrücken
    for (size_t i = 1; i + 1 < n; ++i)
    {
        if (voiced[i])
            continue;
        size_t j = i;
        while (j < n && ! voiced[j])
            ++j;
        if (j < n && j - i <= 2 && voiced[i - 1] && std::abs (smooth[i - 1] - smooth[j]) < s.splitSemitones)
        {
            for (size_t k = i; k < j; ++k)
            {
                voiced[k] = 1;
                smooth[k] = smooth[i - 1];
                midi[k] = smooth[k];
            }
        }
        i = j;
    }

    struct Open
    {
        bool active = false;
        size_t first = 0, last = 0;
        float ref = 0.0f;
    } cur;

    auto closeNote = [&] ()
    {
        if (! cur.active)
            return;
        std::vector<float> pitches;
        double rmsSum = 0.0;
        for (size_t k = cur.first; k <= cur.last; ++k)
        {
            if (voiced[k])
            {
                pitches.push_back (smooth[k]);
                rmsSum += frames[k].rms;
            }
        }

        DetectedNote note;
        note.start = std::max (0.0, frames[cur.first].time - 0.5 * hopSec);
        note.end = frames[cur.last].time + 0.5 * hopSec;
        note.pitch = (int) std::lround (median (pitches));
        const float meanRms = pitches.empty() ? 0.0f : (float) (rmsSum / (double) pitches.size());
        note.velocity = std::max (30, std::min (127, (int) std::lround (40.0f + 87.0f * meanRms / std::max (p95, 1.0e-6f))));

        if (note.end - note.start >= s.minNoteSeconds)
            notes.push_back (note);

        cur.active = false;
    };

    size_t i = 0;
    while (i < n)
    {
        if (! voiced[i])
        {
            closeNote();
            ++i;
            continue;
        }

        if (! cur.active)
        {
            cur = { true, i, i, smooth[i] };
            ++i;
            continue;
        }

        if (std::abs (smooth[i] - cur.ref) > s.splitSemitones)
        {
            // Neue Tonhöhe: erst nach 3 Fenstern in Folge gilt sie als neue Note
            size_t run = 0;
            while (i + run < n && run < 3 && voiced[i + run] && std::abs (smooth[i + run] - smooth[i]) < s.splitSemitones)
                ++run;

            if (run >= 3)
            {
                closeNote();
                cur = { true, i, i, smooth[i] };
                ++i;
                continue;
            }

            // Übergang (Gleiten): diese Fenster noch zur laufenden Note rechnen
            cur.last = i;
            ++i;
            continue;
        }

        cur.last = i;
        cur.ref = 0.85f * cur.ref + 0.15f * smooth[i];
        ++i;
    }
    closeNote();

    // Gleiche Töne mit winziger Lücke verbinden
    std::vector<DetectedNote> merged;
    for (auto& nt : notes)
    {
        if (! merged.empty() && merged.back().pitch == nt.pitch && nt.start - merged.back().end < 0.05)
            merged.back().end = nt.end;
        else
            merged.push_back (nt);
    }

    return merged;
}

std::vector<DetectedNote> audioToNotes (const float* audio, size_t numSamples, double sr,
                                        const PitchToMidiSettings& s)
{
    return segmentNotes (detectPitch (audio, numSamples, sr, s), s, sr);
}
} // namespace adio
