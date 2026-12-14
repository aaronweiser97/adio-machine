// Erzeugt die Starter-Bibliothek: Source/FactoryPresets.cpp
// Aufruf: g++ -std=c++17 -I Source Tools/GenerateFactoryPresets.cpp Source/PromptEngine.cpp -o gen && ./gen Source/FactoryPresets.cpp
#include "PromptEngine.h"
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>

struct Entry { const char* prompt; int variants; };

static const Entry kEntries[] = {
    // Bass
    { "dark rolling techno bass", 4 }, { "warm analog sub bass", 3 }, { "acid bass resonant", 3 },
    { "dubstep wobble bass", 3 }, { "reese drum and bass bass", 3 }, { "808 bass deep", 2 },
    { "dirty aggressive bass", 3 }, { "deep house warm bass", 2 }, { "boris brejcha high-tech minimal bass", 3 },
    { "fat mono bass punchy", 2 },
    // Lead
    { "bright supersaw trance lead", 3 }, { "warm analog mono lead glide", 3 }, { "dirty aggressive lead", 2 },
    { "melodic techno lead wide", 3 }, { "80s retro synthwave lead", 3 }, { "soft vocal lead", 2 },
    { "brass lead", 2 }, { "acid lead", 2 },
    // Pad
    { "warm analog pad", 3 }, { "lush ambient pad long", 3 }, { "dark cinematic pad", 3 },
    { "strings pad wide", 3 }, { "retro 80s pad", 2 }, { "evolving glassy pad", 3 }, { "vocal choir pad", 2 },
    // Pluck
    { "bright pluck short", 3 }, { "warm analog pluck", 2 }, { "bell pluck glassy", 3 }, { "techno stab", 3 },
    { "deep house stab", 2 }, { "marimba mallet", 2 },
    // Keys
    { "electric piano keys warm", 3 }, { "organ keys", 2 }, { "soft keys lofi", 2 }, { "retro keys chorus", 2 },
    // Arp
    { "arp pluck bright", 3 }, { "dark techno arp", 3 }, { "retro synthwave arp", 2 }, { "melodic techno arp wide", 2 },
    // FX
    { "cinematic fx drone", 3 }, { "evolving texture fx", 3 }, { "riser sweep fx", 2 }, { "glassy soundscape fx", 2 },
};

int main (int argc, char** argv)
{
    const char* out = argc > 1 ? argv[1] : "FactoryPresets.cpp";
    std::ostringstream body;
    std::set<std::string> used;
    int count = 0;
    body << "// Automatisch erzeugt von Tools/GenerateFactoryPresets.cpp. Nicht von Hand ändern.\n";
    body << "#include \"FactoryPresets.h\"\n\nnamespace adio\n{\n";
    body << "const std::vector<std::string>& factoryPresetJson()\n{\n    static const std::vector<std::string> presets = {\n";

    for (const auto& e : kEntries)
    {
        auto r = adio::generateFromPrompt (e.prompt, e.variants);
        for (auto& v : r.variants)
        {
            std::string base = v.name, name = base;
            for (int n = 2; used.count (name); ++n)
                name = base + " " + std::to_string (n);
            used.insert (name);
            v.name = name;
            v.prompt = e.prompt;
            std::string json = adio::patchToJson (v, "ADIO Machine Factory");
            body << "        R\"ADIOJSON(" << json << ")ADIOJSON\",\n";
            ++count;
        }
    }
    body << "    };\n    return presets;\n}\n} // namespace adio\n";
    std::ofstream (out) << body.str();
    std::printf ("%d Presets nach %s geschrieben\n", count, out);
}
