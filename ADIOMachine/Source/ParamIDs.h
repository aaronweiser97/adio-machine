#pragma once

#include <string>

// Parameter-IDs. Regeln: Eine ID wird nie umbenannt oder wiederverwendet.
// Neue Parameter kommen nur dazu. Presets speichern die IDs als Text.
namespace adio::id
{
// Ein Oszillator hat 14 Parameter. A und B teilen dieselbe Struktur.
struct OscIds
{
    const char* on;
    const char* wave;
    const char* pos;
    const char* unison;
    const char* uniDetune;
    const char* uniBlend;
    const char* uniStereo;
    const char* phase;
    const char* rand;
    const char* octave;
    const char* semi;
    const char* detune;
    const char* level;
    const char* pan;
    const char* route;
};

inline constexpr OscIds oscA {
    "oscA_on", "oscA_wave", "oscA_pos", "oscA_unison", "oscA_uni_detune", "oscA_uni_blend",
    "oscA_uni_stereo", "oscA_phase", "oscA_rand", "oscA_octave", "oscA_semi", "oscA_detune",
    "oscA_level", "oscA_pan", "oscA_route"
};

inline constexpr OscIds oscB {
    "oscB_on", "oscB_wave", "oscB_pos", "oscB_unison", "oscB_uni_detune", "oscB_uni_blend",
    "oscB_uni_stereo", "oscB_phase", "oscB_rand", "oscB_octave", "oscB_semi", "oscB_detune",
    "oscB_level", "oscB_pan", "oscB_route"
};

// Sub-Oszillator
inline constexpr const char* subOn     = "sub_on";
inline constexpr const char* subWave   = "sub_wave";
inline constexpr const char* subOctave = "sub_octave";
inline constexpr const char* subLevel  = "sub_level";
inline constexpr const char* subRoute  = "sub_route";

// Rauschen
inline constexpr const char* noiseOn    = "noise_on";
inline constexpr const char* noiseType  = "noise_type";
inline constexpr const char* noiseLevel = "noise_level";
inline constexpr const char* noisePan   = "noise_pan";
inline constexpr const char* noiseRoute = "noise_route";

// Filter: A und B teilen dieselbe Struktur. Die IDs von Filter 1 stammen aus Schritt 1.
struct FilterIds
{
    const char* on;
    const char* type;
    const char* cutoff;
    const char* res;
    const char* drive;
    const char* mix;
};

inline constexpr FilterIds filter1 { "filter_on",  "filter_type",  "filter_cutoff",  "filter_res",  "filter_drive",  "filter_mix" };
inline constexpr FilterIds filter2 { "filter2_on", "filter2_type", "filter2_cutoff", "filter2_res", "filter2_drive", "filter2_mix" };
inline constexpr const char* filterRouting = "filter_routing";

// Modulation. Hüllkurve 1 behält ihre IDs aus Schritt 1 (env_attack ...), die anderen heißen env2_ ...
inline std::string envId (int n, const char* suffix)
{
    return (n == 1 ? std::string ("env_") : "env" + std::to_string (n) + "_") + suffix;
}
inline std::string lfoId (int n, const char* suffix)   { return "lfo" + std::to_string (n) + "_" + suffix; }
inline std::string macroId (int n)                       { return "macro" + std::to_string (n); }
inline std::string modId (int slot, const char* suffix) { return "mod" + std::to_string (slot) + "_" + suffix; }

// Hüllkurve (aus Schritt 1, bleibt unverändert)
inline constexpr const char* attack    = "env_attack";
inline constexpr const char* decay     = "env_decay";
inline constexpr const char* sustain   = "env_sustain";
inline constexpr const char* release   = "env_release";

// Spielweise
inline constexpr const char* voiceMode   = "voice_mode";    // Poly, Mono, Legato
inline constexpr const char* voiceGlide  = "voice_glide";   // Sekunden
inline constexpr const char* voiceBendUp   = "voice_bend_up";
inline constexpr const char* voiceBendDown = "voice_bend_down";

// Arpeggiator
inline constexpr const char* arpOn      = "arp_on";
inline constexpr const char* arpPattern = "arp_pattern";
inline constexpr const char* arpRate    = "arp_rate";
inline constexpr const char* arpOctaves = "arp_octaves";
inline constexpr const char* arpGate    = "arp_gate";

// Effekte: 10 Slots, je Typ, An/Aus, Mix und vier Regler
inline std::string fxId (int slot, const char* suffix) { return "fx" + std::to_string (slot) + "_" + suffix; }

// Analog-Charakter
inline constexpr const char* analogDrift  = "analog_drift";   // langsame Tonhöhenschwankung je Stimme
inline constexpr const char* analogSpread = "analog_spread";  // feste Verstimmung von Stimme zu Stimme
inline constexpr const char* analogDrive  = "analog_drive";   // warme Sättigung am Ausgang

inline constexpr const char* master = "master_gain";
} // namespace adio::id
