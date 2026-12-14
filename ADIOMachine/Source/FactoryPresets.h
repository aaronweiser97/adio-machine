#pragma once

#include <string>
#include <vector>

namespace adio
{
// Eingebaute Starter-Bibliothek: jedes Element ist der JSON-Text eines Presets (.adiopreset)
const std::vector<std::string>& factoryPresetJson();
} // namespace adio
