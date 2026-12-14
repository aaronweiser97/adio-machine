#include "PromptEngine.h"

#include "Modulation.h"
#include "ParamIDs.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <random>
#include <sstream>

namespace adio
{
namespace
{
// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------
std::string normalise (const std::string& in)
{
    std::string s;
    for (size_t i = 0; i < in.size(); ++i)
    {
        const unsigned char c = (unsigned char) in[i];
        if (c == 0xC3 && i + 1 < in.size())
        {
            const unsigned char d = (unsigned char) in[i + 1];
            ++i;
            if (d == 0xA4 || d == 0x84) s += "ae";
            else if (d == 0xB6 || d == 0x96) s += "oe";
            else if (d == 0xBC || d == 0x9C) s += "ue";
            else if (d == 0x9F) s += "ss";
            continue;
        }
        s += (char) std::tolower (c);
    }
    return s;
}

bool isWordChar (char c) { return std::isalnum ((unsigned char) c) != 0; }

// Position des ersten Treffers an einem Wortanfang, oder -1
int findWord (const std::string& text, const std::string& kw)
{
    size_t pos = 0;
    while ((pos = text.find (kw, pos)) != std::string::npos)
    {
        if (pos == 0 || ! isWordChar (text[pos - 1]))
            return (int) pos;
        ++pos;
    }
    return -1;
}

uint32_t fnv1a (const std::string& s)
{
    uint32_t h = 2166136261u;
    for (unsigned char c : s) { h ^= c; h *= 16777619u; }
    return h;
}

struct Rng
{
    std::mt19937 gen;
    explicit Rng (uint32_t seed) : gen (seed) {}
    float next() { return (float) (gen() >> 8) / 16777216.0f; }          // 0..1
    float bi() { return next() * 2.0f - 1.0f; }                          // -1..1
    int pick (int n) { return (int) (next() * (float) n) % n; }
};

float clamp01 (float v) { return std::min (1.0f, std::max (0.0f, v)); }

// ---------------------------------------------------------------------------
// Klangprofil: abstrakte Eigenschaften, die am Ende auf Parameter abgebildet werden
// ---------------------------------------------------------------------------
struct Profile
{
    int waveA = 2, waveB = 3;     // Wavetable-Index
    float pos = 0.0f;             // Wavetable-Position
    bool oscB = false;
    int octaveA = 0;

    float bright = 0.5f;          // 0..1 -> Cutoff 120 Hz .. 16 kHz (exponentiell)
    float res = 0.2f;             // 0..1
    float filtDrive = 0.1f;
    float envAmt = 0.3f;          // Filter-Hüllkurve, 0..1 (x5 Oktaven)
    float envDecay = 0.4f;
    float wobble = 0.0f;          // LFO auf Cutoff
    float wobbleRate = 2.0f;
    float motion = 0.0f;          // LFO auf Wavetable-Position
    float motionRate = 0.3f;

    float unison = 1.0f;          // 1..16
    float detune = 0.25f;
    float blend = 0.75f;
    float stereo = 0.5f;
    float sub = 0.0f;
    float noise = 0.0f;
    float grit = 0.0f;            // Anteil digitaler/rauer Wellenformen

    float atk = 0.005f, dec = 0.3f, sus = 0.7f, rel = 0.25f;
    int mono = 0;                 // 0 Poly, 1 Mono, 2 Legato
    float glide = 0.0f;

    float drive = 0.0f, chorus = 0.0f, delay = 0.0f, reverb = 0.0f, comp = 0.0f;
    float drift = 0.25f, analogDrive = 0.15f;
    bool arp = false;
    int arpRate = 3, arpOctaves = 2;
    std::vector<std::string> tags;
};

struct Category
{
    const char* name;
    std::vector<const char*> keywords;
};

const Category kCategories[] = {
    { "Bass",  { "bass", "bassline", "subbass", "808", "reese" } },
    { "Lead",  { "lead", "solo", "melody", "melodie", "hook", "riff" } },
    { "Pad",   { "pad", "flaeche", "strings", "streicher", "choir", "chor", "atmosphere", "atmosphaere" } },
    { "Pluck", { "pluck", "zupf", "stab", "bell", "glocke", "marimba", "mallet" } },
    { "Keys",  { "keys", "piano", "klavier", "organ", "orgel", "rhodes", "tasten" } },
    { "Arp",   { "arp", "arpeggio", "arpeggiator", "sequence", "sequenz" } },
    { "FX",    { "fx", "effekt", "riser", "sweep", "texture", "textur", "drone", "soundscape", "impact" } }
};

Profile baseFor (const std::string& cat)
{
    Profile p;
    if (cat == "Bass")
    {
        p.waveA = 2; p.octaveA = -1; p.bright = 0.32f; p.res = 0.25f; p.filtDrive = 0.25f;
        p.envAmt = 0.35f; p.envDecay = 0.25f; p.sub = 0.5f; p.mono = 1;
        p.atk = 0.003f; p.dec = 0.3f; p.sus = 0.8f; p.rel = 0.12f; p.drive = 0.3f; p.comp = 0.4f;
    }
    else if (cat == "Lead")
    {
        p.waveA = 2; p.bright = 0.65f; p.res = 0.2f; p.envAmt = 0.25f; p.envDecay = 0.4f;
        p.unison = 5; p.detune = 0.3f; p.stereo = 0.7f; p.mono = 2; p.glide = 0.05f;
        p.atk = 0.01f; p.dec = 0.3f; p.sus = 0.8f; p.rel = 0.3f; p.chorus = 0.2f; p.delay = 0.3f; p.reverb = 0.25f;
    }
    else if (cat == "Pad")
    {
        p.waveA = 4; p.oscB = true; p.waveB = 2; p.bright = 0.45f; p.res = 0.1f; p.envAmt = 0.15f; p.envDecay = 1.2f;
        p.unison = 6; p.detune = 0.35f; p.stereo = 0.95f; p.motion = 0.4f; p.motionRate = 0.15f;
        p.atk = 1.2f; p.dec = 1.0f; p.sus = 0.8f; p.rel = 1.8f; p.chorus = 0.4f; p.reverb = 0.5f; p.drift = 0.4f;
    }
    else if (cat == "Pluck")
    {
        p.waveA = 2; p.bright = 0.6f; p.res = 0.2f; p.envAmt = 0.5f; p.envDecay = 0.2f;
        p.unison = 3; p.detune = 0.2f;
        p.atk = 0.002f; p.dec = 0.25f; p.sus = 0.0f; p.rel = 0.2f; p.delay = 0.3f; p.reverb = 0.2f;
    }
    else if (cat == "Keys")
    {
        p.waveA = 1; p.oscB = true; p.waveB = 4; p.bright = 0.5f; p.envAmt = 0.2f; p.envDecay = 0.5f;
        p.unison = 2; p.detune = 0.15f; p.atk = 0.005f; p.dec = 0.8f; p.sus = 0.4f; p.rel = 0.5f;
        p.chorus = 0.35f; p.reverb = 0.25f;
    }
    else if (cat == "Arp")
    {
        p.waveA = 2; p.bright = 0.6f; p.res = 0.25f; p.envAmt = 0.45f; p.envDecay = 0.18f;
        p.unison = 3; p.detune = 0.2f; p.atk = 0.002f; p.dec = 0.2f; p.sus = 0.1f; p.rel = 0.15f;
        p.delay = 0.35f; p.reverb = 0.25f; p.arp = true;
    }
    else // FX
    {
        p.waveA = 7; p.oscB = true; p.waveB = 5; p.bright = 0.55f; p.res = 0.3f; p.envAmt = 0.4f; p.envDecay = 3.0f;
        p.noise = 0.3f; p.unison = 4; p.detune = 0.5f; p.stereo = 1.0f; p.motion = 0.7f; p.motionRate = 0.5f;
        p.atk = 2.0f; p.dec = 2.0f; p.sus = 0.7f; p.rel = 3.0f; p.reverb = 0.6f; p.delay = 0.4f;
    }
    return p;
}

struct Rule
{
    const char* label;
    std::vector<const char*> keywords;
    std::function<void (Profile&)> apply;
};

// Klangeigenschaften
const std::vector<Rule>& descriptorRules()
{
    static const std::vector<Rule> rules = {
        { "warm", { "warm", "warmth", "analog", "analogue", "diva" },
          [] (Profile& p) { p.bright -= 0.1f; p.drift += 0.25f; p.analogDrive += 0.2f; p.chorus += 0.1f; p.grit -= 0.1f; } },
        { "dunkel", { "dark", "dunkel", "duester", "deep", "tief", "dumpf" },
          [] (Profile& p) { p.bright -= 0.22f; p.sub += 0.15f; } },
        { "hell", { "bright", "hell", "crisp", "airy", "klar", "shiny" },
          [] (Profile& p) { p.bright += 0.22f; } },
        { "aggressiv", { "aggressive", "aggressiv", "hard", "hart", "harsh", "brutal", "angry", "heavy" },
          [] (Profile& p) { p.grit += 0.35f; p.drive += 0.3f; p.res += 0.15f; p.bright += 0.08f; p.filtDrive += 0.3f; } },
        { "schmutzig", { "dirty", "schmutzig", "gritty", "distorted", "verzerrt", "crunchy", "raw", "rau" },
          [] (Profile& p) { p.grit += 0.4f; p.drive += 0.35f; p.noise += 0.04f; p.filtDrive += 0.2f; } },
        { "breit", { "wide", "breit", "weit", "huge", "riesig", "stereo" },
          [] (Profile& p) { p.unison += 4; p.stereo = 1.0f; p.detune += 0.1f; p.chorus += 0.15f; } },
        { "mono", { "mono", "monophon" },
          [] (Profile& p) { p.mono = 1; } },
        { "fett", { "fat", "fett", "dick", "thick", "massive", "phat" },
          [] (Profile& p) { p.unison += 2; p.sub += 0.2f; p.oscB = true; p.drive += 0.1f; } },
        { "kurz", { "short", "kurz", "staccato", "tight", "snappy" },
          [] (Profile& p) { p.dec *= 0.5f; p.rel *= 0.5f; p.sus *= 0.4f; p.envDecay *= 0.6f; } },
        { "lang", { "long", "lang", "sustained", "sustain", "endless" },
          [] (Profile& p) { p.rel *= 2.0f; p.dec *= 1.5f; p.sus = std::max (p.sus, 0.6f); } },
        { "sich entwickelnd", { "evolving", "moving", "lebendig", "animated", "morphing", "entwickelnd" },
          [] (Profile& p) { p.motion += 0.5f; p.motionRate = 0.25f; p.drift += 0.1f; } },
        { "wobble", { "wobble", "wub", "wobbling" },
          [] (Profile& p) { p.wobble = 0.7f; p.wobbleRate = 3.0f; p.res += 0.15f; } },
        { "rollend", { "rolling", "rollend", "driving", "treibend", "groovy", "groove", "pumping" },
          [] (Profile& p) { p.mono = 1; p.sus = 0.9f; p.dec *= 0.7f; p.wobble = std::max (p.wobble, 0.25f); p.wobbleRate = 1.8f; p.comp += 0.2f; } },
        { "acid", { "acid", "303", "squelchy", "squelch" },
          [] (Profile& p) { p.mono = 2; p.glide = 0.06f; p.res = 0.7f; p.envAmt = 0.6f; p.envDecay = 0.2f; p.dec = 0.2f;
                            p.sus = 0.5f; p.bright = 0.4f; p.unison = 1; p.waveA = 2; p.oscB = false; } },
        { "sub", { "sub", "subby", "subbass" },
          [] (Profile& p) { p.sub += 0.4f; p.bright -= 0.08f; } },
        { "weich", { "soft", "weich", "smooth", "sanft", "mellow", "gentle" },
          [] (Profile& p) { p.bright -= 0.1f; p.atk = p.atk * 2.0f + 0.01f; p.grit -= 0.2f; p.res -= 0.1f; } },
        { "knackig", { "punchy", "punch", "knackig", "snappy", "kickend" },
          [] (Profile& p) { p.envAmt += 0.2f; p.envDecay = 0.15f; p.comp += 0.3f; p.atk = 0.001f; } },
        { "metallisch", { "metallic", "metallisch", "fm", "glassy", "glasig", "bell-like" },
          [] (Profile& p) { p.waveA = 7; p.grit += 0.2f; p.bright += 0.1f; } },
        { "vokal", { "vowel", "vocal", "formant", "vokal", "hollow", "hohl" },
          [] (Profile& p) { p.waveA = 6; p.res += 0.1f; } },
        { "retro", { "80s", "80er", "retro", "synthwave", "vintage", "oldschool", "70s", "70er" },
          [] (Profile& p) { p.chorus += 0.35f; p.drift += 0.3f; p.analogDrive += 0.15f; p.oscB = true; p.waveB = 2; p.waveA = 2; p.reverb += 0.1f; } },
        { "lush", { "lush", "ambient", "atmospheric", "atmosphaerisch", "cinematic", "dreamy", "traeumerisch", "ethereal" },
          [] (Profile& p) { p.reverb += 0.3f; p.rel *= 1.5f; p.atk = std::max (p.atk, 0.3f); p.motion += 0.2f; p.stereo = 1.0f; } },
        { "echo", { "space", "spacey", "echo", "dub", "delay" },
          [] (Profile& p) { p.delay += 0.35f; p.reverb += 0.2f; } },
        { "gleitend", { "glide", "portamento", "slide", "gleitend" },
          [] (Profile& p) { p.glide = 0.12f; if (p.mono == 0) p.mono = 2; } },
        { "supersaw", { "supersaw", "super-saw" },
          [] (Profile& p) { p.waveA = 2; p.unison = 9; p.detune = 0.55f; p.stereo = 1.0f; p.blend = 0.9f; } },
        { "lo-fi", { "lofi", "lo-fi", "tape", "kassette" },
          [] (Profile& p) { p.bright -= 0.2f; p.drift += 0.4f; p.noise += 0.05f; p.chorus += 0.25f; } }
    };
    return rules;
}

// Genres und Künstler: grobe Stiltendenzen, keine Analyse echter Aufnahmen
const std::vector<Rule>& styleRules()
{
    static const std::vector<Rule> rules = {
        { "Dark Minimal Techno", { "brejcha", "high-tech minimal", "high tech minimal", "hightech", "minimal techno", "minimal" },
          [] (Profile& p) { p.bright -= 0.12f; p.mono = 1; p.grit += 0.3f; p.drive += 0.25f; p.sub += 0.2f;
                            p.wobble = std::max (p.wobble, 0.25f); p.wobbleRate = 2.2f; p.sus = std::max (p.sus, 0.85f); p.dec *= 0.7f;
                            p.res += 0.1f; p.comp += 0.2f; } },
        { "Techno", { "techno", "adam beyer", "charlotte de witte", "amelie lens", "tech house", "berghain" },
          [] (Profile& p) { p.mono = 1; p.grit += 0.2f; p.drive += 0.2f; p.sus = std::max (p.sus, 0.7f); p.delay += 0.1f; } },
        { "Melodic Techno", { "melodic techno", "bodzin", "anyma", "afterlife" },
          [] (Profile& p) { p.unison += 2; p.reverb += 0.25f; p.delay += 0.2f; p.bright += 0.05f; p.stereo = 0.9f; } },
        { "Trance", { "trance", "uplifting" },
          [] (Profile& p) { p.unison += 5; p.detune = 0.5f; p.stereo = 1.0f; p.bright += 0.12f; p.reverb += 0.2f; p.delay += 0.2f; p.waveA = 2; } },
        { "House", { "house", "deep house", "daft punk" },
          [] (Profile& p) { p.drift += 0.2f; p.chorus += 0.2f; p.bright -= 0.03f; p.analogDrive += 0.1f; } },
        { "Dubstep", { "dubstep", "riddim", "brostep", "skrillex" },
          [] (Profile& p) { p.wobble = 0.85f; p.wobbleRate = 2.5f; p.grit += 0.5f; p.drive += 0.4f; p.mono = 1; p.res += 0.2f; p.oscB = true; p.waveB = 5; } },
        { "Drum and Bass", { "dnb", "drum and bass", "drum & bass", "drum n bass", "reese", "neurofunk" },
          [] (Profile& p) { p.oscB = true; p.waveB = 2; p.unison += 1; p.detune += 0.2f; p.grit += 0.25f; p.mono = 1;
                            p.wobble = std::max (p.wobble, 0.3f); p.wobbleRate = 0.6f; } },
        { "EDM", { "edm", "big room", "festival", "progressive house", "deadmau5" },
          [] (Profile& p) { p.unison += 3; p.stereo = 1.0f; p.bright += 0.1f; p.reverb += 0.1f; p.comp += 0.2f; } },
        { "Synthwave", { "kavinsky", "retrowave", "outrun", "vangelis", "jarre", "jean michel jarre" },
          [] (Profile& p) { p.chorus += 0.4f; p.drift += 0.3f; p.oscB = true; p.waveB = 2; p.reverb += 0.25f; p.bright += 0.05f; } },
        { "Hardstyle", { "hardstyle", "hardcore", "gabber" },
          [] (Profile& p) { p.drive += 0.5f; p.grit += 0.4f; p.comp += 0.3f; p.mono = 1; } },
        { "Cinematic", { "film", "soundtrack", "hans zimmer", "zimmer", "trailer" },
          [] (Profile& p) { p.reverb += 0.3f; p.rel *= 1.5f; p.sub += 0.2f; p.bright -= 0.05f; p.stereo = 1.0f; } }
    };
    return rules;
}

// Instrumentenwörter, die die Kategorie nicht entscheiden, aber den Klang prägen
const std::vector<Rule>& instrumentRules()
{
    static const std::vector<Rule> rules = {
        { "Streicher", { "strings", "streicher" },
          [] (Profile& p) { p.waveA = 2; p.unison = std::max (p.unison, 7.0f); p.atk = std::max (p.atk, 0.5f); p.bright -= 0.05f; } },
        { "Blech", { "brass", "blech", "trumpet", "trompete" },
          [] (Profile& p) { p.waveA = 2; p.atk = 0.06f; p.envAmt = 0.45f; p.envDecay = 0.3f; p.bright = 0.5f; p.unison = std::max (p.unison, 3.0f); } },
        { "Orgel", { "organ", "orgel" },
          [] (Profile& p) { p.waveA = 0; p.oscB = true; p.waveB = 3; p.envAmt = 0.0f; p.sus = 1.0f; p.dec = 0.1f; p.unison = 1; } },
        { "Glocke", { "bell", "glocke", "marimba", "mallet" },
          [] (Profile& p) { p.waveA = 7; p.sus = 0.0f; p.dec = 0.9f; p.rel = 0.9f; p.envAmt = 0.15f; p.unison = 2; p.reverb += 0.2f; } },
        { "808", { "808" },
          [] (Profile& p) { p.waveA = 0; p.sub += 0.5f; p.dec = 1.0f; p.sus = 0.2f; p.rel = 0.4f; p.bright -= 0.1f; p.drive += 0.2f; p.mono = 1; } }
    };
    return rules;
}

// ---------------------------------------------------------------------------
// Variation
// ---------------------------------------------------------------------------
void jitter (Profile& p, Rng& r, float amount)
{
    if (amount <= 0.0f)
        return;
    auto j = [&] (float v, float range) { return v + r.bi() * range * amount; };
    auto jm = [&] (float v, float range) { return v * (1.0f + r.bi() * range * amount); };

    p.bright = j (p.bright, 0.2f);
    p.res = j (p.res, 0.2f);
    p.filtDrive = j (p.filtDrive, 0.15f);
    p.envAmt = j (p.envAmt, 0.25f);
    p.envDecay = jm (p.envDecay, 0.5f);
    p.wobble = p.wobble > 0.0f ? j (p.wobble, 0.2f) : p.wobble;
    p.wobbleRate = jm (p.wobbleRate, 0.5f);
    p.motion = p.motion > 0.0f ? j (p.motion, 0.25f) : p.motion;
    p.pos = clamp01 (j (p.pos, 0.5f) + 0.25f * r.next() * amount);
    p.unison = std::max (1.0f, std::round (j (p.unison, 2.0f)));
    p.detune = j (p.detune, 0.2f);
    p.stereo = j (p.stereo, 0.2f);
    p.sub = j (p.sub, 0.2f);
    p.grit = j (p.grit, 0.2f);
    p.atk = jm (p.atk, 0.6f);
    p.dec = jm (p.dec, 0.4f);
    p.rel = jm (p.rel, 0.4f);
    p.sus = j (p.sus, 0.15f);
    p.drive = j (p.drive, 0.15f);
    p.chorus = j (p.chorus, 0.15f);
    p.delay = j (p.delay, 0.15f);
    p.reverb = j (p.reverb, 0.15f);
    p.drift = j (p.drift, 0.15f);

    // Wellenform-Alternativen mit kleiner Wahrscheinlichkeit
    if (r.next() < 0.35f * amount * 2.0f)
    {
        static const int alts[] = { 2, 2, 3, 4, 5 };
        p.waveA = alts[r.pick (5)];
    }
    if (r.next() < 0.3f * amount * 2.0f)
        p.oscB = ! p.oscB;
}

// ---------------------------------------------------------------------------
// Profil -> Parameter
// ---------------------------------------------------------------------------
using Params = std::map<std::string, float>;

void setOsc (Params& m, const id::OscIds& o, bool on, int wave, float pos, int unison, float detune, float blend,
             float stereo, int octave, float detuneCents, float level)
{
    m[o.on] = on ? 1.0f : 0.0f;
    m[o.wave] = (float) wave;
    m[o.pos] = clamp01 (pos);
    m[o.unison] = (float) std::clamp (unison, 1, 16);
    m[o.uniDetune] = clamp01 (detune);
    m[o.uniBlend] = clamp01 (blend);
    m[o.uniStereo] = clamp01 (stereo);
    m[o.octave] = (float) std::clamp (octave, -4, 4);
    m[o.detune] = std::clamp (detuneCents, -50.0f, 50.0f);
    m[o.level] = clamp01 (level);
}

void setFx (Params& m, int slot, int type, float mix, float p1, float p2, float p3, float p4)
{
    m[id::fxId (slot, "type")] = (float) type;
    m[id::fxId (slot, "on")] = 1.0f;
    m[id::fxId (slot, "mix")] = clamp01 (mix);
    m[id::fxId (slot, "p1")] = clamp01 (p1);
    m[id::fxId (slot, "p2")] = clamp01 (p2);
    m[id::fxId (slot, "p3")] = clamp01 (p3);
    m[id::fxId (slot, "p4")] = clamp01 (p4);
}

void setMod (Params& m, int slot, int src, int dst, float amt)
{
    m[id::modId (slot, "src")] = (float) src;
    m[id::modId (slot, "dst")] = (float) dst;
    m[id::modId (slot, "amt")] = std::clamp (amt, -1.0f, 1.0f);
}

Params toParams (Profile p)
{
    // Wertebereiche absichern
    p.bright = clamp01 (p.bright); p.res = clamp01 (p.res); p.filtDrive = clamp01 (p.filtDrive);
    p.envAmt = clamp01 (p.envAmt); p.wobble = clamp01 (p.wobble); p.motion = clamp01 (p.motion);
    p.detune = clamp01 (p.detune); p.stereo = clamp01 (p.stereo); p.sub = clamp01 (p.sub); p.noise = clamp01 (p.noise);
    p.grit = clamp01 (p.grit); p.sus = clamp01 (p.sus); p.drive = clamp01 (p.drive); p.chorus = clamp01 (p.chorus);
    p.delay = clamp01 (p.delay); p.reverb = clamp01 (p.reverb); p.comp = clamp01 (p.comp);
    p.drift = clamp01 (p.drift); p.analogDrive = clamp01 (p.analogDrive);
    p.atk = std::clamp (p.atk, 0.001f, 6.0f); p.dec = std::clamp (p.dec, 0.01f, 6.0f); p.rel = std::clamp (p.rel, 0.01f, 8.0f);
    p.envDecay = std::clamp (p.envDecay, 0.02f, 6.0f);
    p.wobbleRate = std::clamp (p.wobbleRate, 0.05f, 20.0f);
    p.motionRate = std::clamp (p.motionRate, 0.05f, 5.0f);
    p.unison = std::clamp (p.unison, 1.0f, 16.0f);
    p.glide = std::clamp (p.glide, 0.0f, 1.0f);

    Params m;

    // Rauheit wählt die Wellenform von Oszillator A bzw. B
    int waveA = p.waveA;
    if (p.grit > 0.6f && waveA == 2) waveA = 5;     // Digital Grit statt Saw
    const int waveB = p.waveB;

    const int uni = (int) std::lround (p.unison);
    setOsc (m, id::oscA, true, waveA, p.pos, uni, 0.1f + p.detune * 0.8f, p.blend, p.stereo, p.octaveA, 0.0f, 0.8f);
    setOsc (m, id::oscB, p.oscB, waveB, p.pos, std::max (1, uni / 2), 0.1f + p.detune * 0.6f, p.blend, p.stereo,
            p.octaveA, p.oscB ? 7.0f * (0.5f + p.detune) : 0.0f, 0.5f);

    // Sub und Rauschen
    m[id::subOn] = p.sub > 0.05f ? 1.0f : 0.0f;
    m[id::subWave] = p.sub > 0.6f ? 1.0f : 0.0f;                  // Dreieck bei viel Sub, sonst Sinus
    m[id::subOctave] = -1.0f;
    m[id::subLevel] = clamp01 (p.sub);
    m[id::noiseOn] = p.noise > 0.02f ? 1.0f : 0.0f;
    m[id::noiseType] = p.bright > 0.55f ? 0.0f : 1.0f;            // hell: weiß, sonst rosa
    m[id::noiseLevel] = clamp01 (p.noise);

    // Filter 1: Ladder 24 (warm). Bei viel Rauheit stärker angetrieben.
    m[id::filter1.on] = 1.0f;
    m[id::filter1.type] = 4.0f;
    m[id::filter1.cutoff] = 120.0f * std::pow (16000.0f / 120.0f, p.bright);
    m[id::filter1.res] = 0.7f + p.res * 4.3f;
    m[id::filter1.drive] = clamp01 (p.filtDrive);
    // Filter 2: bei Bässen ein sanfter Hochpass, damit der Sub sauber bleibt (hier aus, einfach)
    m[id::filter2.on] = 0.0f;

    // Analog-Charakter
    m[id::analogDrift] = p.drift;
    m[id::analogSpread] = clamp01 (0.15f + p.drift * 0.5f);
    m[id::analogDrive] = p.analogDrive;

    // Hüllkurve 1 (Lautstärke)
    m[id::envId (1, "attack")] = p.atk;
    m[id::envId (1, "decay")] = p.dec;
    m[id::envId (1, "sustain")] = p.sus;
    m[id::envId (1, "release")] = p.rel;

    // Hüllkurve 2 (Filter)
    m[id::envId (2, "attack")] = 0.002f;
    m[id::envId (2, "decay")] = p.envDecay;
    m[id::envId (2, "sustain")] = 0.0f;
    m[id::envId (2, "release")] = std::min (p.envDecay, 1.0f);

    // LFO 1: Cutoff-Bewegung, LFO 2: Wavetable-Position
    m[id::lfoId (1, "rate")] = p.wobbleRate;
    m[id::lfoId (1, "shape")] = p.grit > 0.5f ? 3.0f : (p.wobbleRate > 2.0f ? 1.0f : 0.0f);
    m[id::lfoId (1, "retrig")] = 1.0f;
    m[id::lfoId (2, "rate")] = p.motionRate;
    m[id::lfoId (2, "shape")] = 5.0f;
    m[id::lfoId (2, "retrig")] = 0.0f;

    int slot = 1;
    if (p.envAmt > 0.01f)
        setMod (m, slot++, srcEnv2, dstF1Cutoff, p.envAmt);
    if (p.wobble > 0.01f)
        setMod (m, slot++, srcLfo1, dstF1Cutoff, p.wobble * 0.5f);
    if (p.motion > 0.01f)
        setMod (m, slot++, srcLfo2, dstOscAPos, p.motion * 0.5f);
    setMod (m, slot++, srcVelocity, dstF1Cutoff, 0.15f);

    // Spielweise
    m[id::voiceMode] = (float) p.mono;
    m[id::voiceGlide] = p.glide;

    // Arpeggiator
    if (p.arp)
    {
        m[id::arpOn] = 1.0f;
        m[id::arpPattern] = 0.0f;
        m[id::arpRate] = (float) p.arpRate;
        m[id::arpOctaves] = (float) p.arpOctaves;
        m[id::arpGate] = 0.6f;
    }

    // Effekte (Typen: 1 Drive, 2 Chorus, 3 Phaser, 4 Delay, 5 Reverb, 6 Compressor, 7 EQ)
    int fx = 1;
    if (p.drive > 0.05f)   setFx (m, fx++, 1, 1.0f, 0.15f + p.drive * 0.7f, 0.5f, 0.5f, 0.5f);
    if (p.comp > 0.05f)    setFx (m, fx++, 6, 1.0f, 0.55f - p.comp * 0.2f, 0.4f + p.comp * 0.3f, 0.3f, 0.4f);
    if (p.chorus > 0.05f)  setFx (m, fx++, 2, p.chorus, 0.3f, 0.5f, 0.5f, 0.85f);
    if (p.delay > 0.05f)   setFx (m, fx++, 4, p.delay * 0.6f, 0.45f, 0.35f, 0.55f, 0.6f);
    if (p.reverb > 0.05f)  setFx (m, fx++, 5, p.reverb * 0.7f, 0.4f + p.reverb * 0.5f, 0.5f, 0.15f, 1.0f);
    return m;
}

std::string makeName (const Profile& p, const std::string& cat, Rng& r, bool firstVariant)
{
    std::string adj;
    if (p.grit > 0.55f) adj = "Gritty";
    else if (p.wobble > 0.5f) adj = "Wobbly";
    else if (p.bright < 0.3f) adj = "Dark";
    else if (p.bright > 0.7f) adj = "Bright";
    else if (p.drift > 0.5f) adj = "Warm";
    else if (p.unison >= 7) adj = "Wide";
    else adj = "Clean";

    static const char* nouns[] = { "Engine", "Pulse", "Drift", "Haze", "Signal", "Orbit", "Ember", "Prism",
                                   "Tide", "Neon", "Current", "Echo", "Shift", "Glow" };
    std::string name = adj + " " + cat;
    if (! firstVariant)
        name += std::string (" ") + nouns[r.pick (14)];
    return name;
}

std::string escapeJson (const std::string& s)
{
    std::string o;
    for (char c : s)
    {
        switch (c)
        {
            case '"':  o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if ((unsigned char) c < 0x20) { /* Steuerzeichen weglassen */ }
                else o += c;
        }
    }
    return o;
}
} // namespace

// ---------------------------------------------------------------------------
GenerateResult generateFromPrompt (const std::string& promptIn, int numVariants)
{
    GenerateResult result;
    const std::string text = normalise (promptIn);
    const uint32_t seed = fnv1a (text);

    // Kategorie: der früheste Treffer im Text gewinnt
    std::string category;
    int bestPos = 1 << 30;
    bool wantArp = false;
    for (const auto& c : kCategories)
    {
        for (auto* kw : c.keywords)
        {
            const int pos = findWord (text, kw);
            if (pos >= 0 && std::string (c.name) == "Arp")
                wantArp = true;
            if (pos >= 0 && pos < bestPos)
            {
                bestPos = pos;
                category = c.name;
            }
        }
    }

    // Arp als Zusatzwunsch (z. B. "Arp Bass"): Kategorie aus dem restlichen Text bestimmen
    if (category == "Arp")
    {
        int pos2 = 1 << 30;
        std::string other;
        for (const auto& c : kCategories)
        {
            if (std::string (c.name) == "Arp") continue;
            for (auto* kw : c.keywords)
            {
                const int pos = findWord (text, kw);
                if (pos >= 0 && pos < pos2) { pos2 = pos; other = c.name; }
            }
        }
        if (! other.empty())
            category = other;
    }

    result.categoryFound = ! category.empty();
    if (category.empty())
    {
        category = "Lead";
        result.understood.push_back ("Keine Klangart erkannt, Ausgangspunkt: Lead");
    }
    else
        result.understood.push_back ("Klangart: " + category + (wantArp && category != "Arp" ? " mit Arpeggiator" : ""));

    Profile base = baseFor (category);
    if (wantArp)
        base.arp = true;

    // Instrumentenwörter, Eigenschaften, Stile (in dieser Reihenfolge)
    auto applyRules = [&] (const std::vector<Rule>& rules, const char* prefix)
    {
        for (const auto& rule : rules)
        {
            for (auto* kw : rule.keywords)
            {
                if (findWord (text, kw) >= 0)
                {
                    rule.apply (base);
                    result.understood.push_back (std::string (prefix) + rule.label);
                    base.tags.push_back (rule.label);
                    break;
                }
            }
        }
    };
    applyRules (instrumentRules(), "Instrument: ");
    applyRules (descriptorRules(), "Eigenschaft: ");
    applyRules (styleRules(), "Stiltendenz: ");

    for (int i = 0; i < std::max (1, numVariants); ++i)
    {
        Rng rng (seed + 7919u * (uint32_t) (i + 1));
        Profile p = base;
        const float amount = i == 0 ? 0.0f : 0.45f + 0.15f * (float) std::min (i, 4);
        jitter (p, rng, amount);

        Patch patch;
        patch.category = category;
        patch.prompt = promptIn;
        patch.params = toParams (p);
        patch.name = makeName (p, category, rng, i == 0);
        patch.tags = base.tags;
        patch.tags.push_back (category);
        result.variants.push_back (std::move (patch));
    }
    return result;
}

std::string patchToJson (const Patch& patch, const std::string& author)
{
    std::ostringstream o;
    o << std::setprecision (7);
    o << "{\n";
    o << "  \"format_version\": 1,\n";
    o << "  \"name\": \"" << escapeJson (patch.name) << "\",\n";
    o << "  \"category\": \"" << escapeJson (patch.category) << "\",\n";
    o << "  \"author\": \"" << escapeJson (author) << "\",\n";
    o << "  \"prompt\": \"" << escapeJson (patch.prompt) << "\",\n";
    o << "  \"tags\": [";
    for (size_t i = 0; i < patch.tags.size(); ++i)
        o << (i ? ", " : "") << "\"" << escapeJson (patch.tags[i]) << "\"";
    o << "],\n  \"params\": {\n";
    size_t n = 0;
    for (const auto& kv : patch.params)
    {
        o << "    \"" << escapeJson (kv.first) << "\": " << kv.second;
        o << (++n < patch.params.size() ? ",\n" : "\n");
    }
    o << "  }\n}\n";
    return o.str();
}
} // namespace adio
