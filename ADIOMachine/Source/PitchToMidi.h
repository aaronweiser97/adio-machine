#pragma once

#include <vector>

// Stimme zu MIDI. Bewusst ohne JUCE, damit sich alles getrennt testen lässt.
// Ablauf: Aufnahme -> Tonhöhe pro Zeitfenster (YIN) -> Noten (Segmentierung).
namespace adio
{
struct PitchFrame
{
    double time = 0.0;      // Mitte des Fensters in Sekunden
    float freq = 0.0f;      // Hz, 0 = keine Tonhöhe gefunden
    float confidence = 0.0f; // 0..1
    float rms = 0.0f;       // Lautstärke des Fensters
};

struct DetectedNote
{
    double start = 0.0;   // Sekunden ab Aufnahmebeginn
    double end = 0.0;
    int pitch = 60;       // MIDI-Note
    int velocity = 90;    // 1..127
};

struct PitchToMidiSettings
{
    float minFreq = 70.0f;       // tiefster erwarteter Ton (Summen: ca. 80 Hz)
    float maxFreq = 1000.0f;
    int window = 1024;           // Fenstergröße in Samples
    int hop = 512;               // Schrittweite in Samples
    float yinThreshold = 0.15f;
    float minConfidence = 0.70f;
    double minNoteSeconds = 0.06;
    float splitSemitones = 0.7f; // so weit muss die Tonhöhe abweichen, damit eine neue Note beginnt
};

// Tonhöhe über die ganze Aufnahme bestimmen
std::vector<PitchFrame> detectPitch (const float* audio, size_t numSamples, double sampleRate,
                                     const PitchToMidiSettings& s = {});

// Aus den Tonhöhen-Fenstern Noten machen
std::vector<DetectedNote> segmentNotes (const std::vector<PitchFrame>& frames,
                                        const PitchToMidiSettings& s = {}, double sampleRate = 48000.0);

// Beides in einem Schritt
std::vector<DetectedNote> audioToNotes (const float* audio, size_t numSamples, double sampleRate,
                                        const PitchToMidiSettings& s = {});
} // namespace adio
