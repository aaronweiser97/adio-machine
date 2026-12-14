#pragma once

#include <map>
#include <string>
#include <vector>

// Prompt zu Preset, regelbasiert und komplett lokal (ohne JUCE).
// Die Engine erkennt Stichwörter (Kategorie, Klangeigenschaften, Genres, einige Künstlernamen als
// grobe Stiltendenzen) und baut daraus Klangeinstellungen. Sie kopiert keine bestimmten Sounds.
//
// Diese Schnittstelle ist bewusst klein: Später kann ein echtes Sprachmodell dieselbe Aufgabe
// übernehmen und dieselben Patch-Daten liefern.
namespace adio
{
struct Patch
{
    std::string name;
    std::string category;
    std::string prompt;
    std::vector<std::string> tags;
    std::map<std::string, float> params; // Parameter-ID -> Wert in echten Einheiten
};

struct GenerateResult
{
    std::vector<Patch> variants;
    std::vector<std::string> understood; // was erkannt wurde, für die Anzeige
    bool categoryFound = false;
};

GenerateResult generateFromPrompt (const std::string& prompt, int numVariants = 5);

// Ein Patch als JSON-Text (Format .adiopreset, format_version 1)
std::string patchToJson (const Patch& patch, const std::string& author = "ADIO Machine");
} // namespace adio
