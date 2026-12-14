#include "PresetManager.h"

#include "FactoryPresets.h"

using namespace juce;

PresetManager::PresetManager (AudioProcessorValueTreeState& state) : apvts (state)
{
    scan();
}

File PresetManager::presetRoot()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
        .getChildFile ("ADIO Machine").getChildFile ("Presets");
}

const StringArray& PresetManager::categories()
{
    static const StringArray c { "Bass", "Lead", "Pad", "Pluck", "Keys", "Arp", "FX" };
    return c;
}

bool PresetManager::parse (const String& json, Info& out)
{
    const var v = JSON::parse (json);
    auto* obj = v.getDynamicObject();
    if (obj == nullptr || ! obj->hasProperty ("params"))
        return false;

    out.json = json;
    out.name = obj->getProperty ("name").toString();
    out.category = obj->getProperty ("category").toString();
    out.author = obj->getProperty ("author").toString();
    out.prompt = obj->getProperty ("prompt").toString();
    out.tags.clear();
    if (auto* arr = obj->getProperty ("tags").getArray())
        for (auto& t : *arr)
            out.tags.add (t.toString());
    if (out.name.isEmpty())
        out.name = "Unbenannt";
    return true;
}

void PresetManager::scan()
{
    presets.clear();

    for (auto& json : adio::factoryPresetJson())
    {
        Info info;
        if (parse (String::fromUTF8 (json.c_str()), info))
        {
            info.kind = Kind::factory;
            presets.push_back (std::move (info));
        }
    }

    auto addFolder = [this] (const File& dir, Kind kind)
    {
        if (! dir.isDirectory())
            return;
        for (auto& f : dir.findChildFiles (File::findFiles, false, "*.adiopreset"))
        {
            Info info;
            if (parse (f.loadFileAsString(), info))
            {
                info.kind = kind;
                info.file = f;
                presets.push_back (std::move (info));
            }
        }
    };
    addFolder (userFolder(), Kind::user);
    addFolder (generatedFolder(), Kind::generated);
}

void PresetManager::resetAll()
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            r->setValueNotifyingHost (r->getDefaultValue());
}

bool PresetManager::loadJson (const String& json)
{
    const var v = JSON::parse (json);
    auto* obj = v.getDynamicObject();
    if (obj == nullptr)
        return false;
    auto* params = obj->getProperty ("params").getDynamicObject();
    if (params == nullptr)
        return false;

    resetAll();

    for (auto& prop : params->getProperties())
    {
        // Unbekannte IDs werden übersprungen (Presets aus neueren Versionen bleiben ladbar)
        auto* p = apvts.getParameter (prop.name.toString());
        if (p == nullptr)
            continue;
        const float value = (float) (double) prop.value;
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
        {
            const auto& range = r->getNormalisableRange();
            r->setValueNotifyingHost (r->convertTo0to1 (jlimit (range.start, range.end, value)));
        }
    }

    current = obj->getProperty ("name").toString();
    return true;
}

bool PresetManager::load (const Info& info)
{
    return loadJson (info.json);
}

static String safeFileName (const String& name)
{
    String out;
    for (auto c : name)
        if (CharacterFunctions::isLetterOrDigit (c) || c == ' ' || c == '-' || c == '_')
            out << c;
    out = out.trim();
    return out.isEmpty() ? String ("Preset") : out;
}

bool PresetManager::saveUser (const String& nameIn, const String& category)
{
    const String name = nameIn.trim().isEmpty() ? String ("Mein Sound") : nameIn.trim();

    auto* root = new DynamicObject();
    root->setProperty ("format_version", 1);
    root->setProperty ("name", name);
    root->setProperty ("category", category);
    root->setProperty ("author", "User");
    root->setProperty ("tags", Array<var>());

    auto* params = new DynamicObject();
    for (auto* p : apvts.processor.getParameters())
    {
        auto* r = dynamic_cast<RangedAudioParameter*> (p);
        if (r == nullptr)
            continue;
        if (std::abs (r->getValue() - r->getDefaultValue()) < 1.0e-4f)
            continue;
        params->setProperty (r->getParameterID(), (double) r->convertFrom0to1 (r->getValue()));
    }
    root->setProperty ("params", var (params));

    const String json = JSON::toString (var (root));
    auto dir = userFolder();
    if (! dir.createDirectory().wasOk())
        return false;

    auto file = dir.getChildFile (safeFileName (name) + ".adiopreset");
    if (! file.replaceWithText (json))
        return false;

    current = name;
    scan();
    return true;
}

std::vector<PresetManager::Info> PresetManager::storeGenerated (const std::vector<adio::Patch>& patches)
{
    auto dir = generatedFolder();
    dir.createDirectory();

    for (auto& f : dir.findChildFiles (File::findFiles, false, "*.adiopreset"))
        f.deleteFile();

    std::vector<Info> result;
    int i = 1;
    for (auto& patch : patches)
    {
        const String json = String::fromUTF8 (adio::patchToJson (patch, "ADIO Machine KI").c_str());
        Info info;
        if (! parse (json, info))
            continue;
        info.kind = Kind::generated;
        info.file = dir.getChildFile (String (i).paddedLeft ('0', 2) + " " + safeFileName (info.name) + ".adiopreset");
        info.file.replaceWithText (json);
        result.push_back (info);
        ++i;
    }
    scan();
    return result;
}

std::vector<int> PresetManager::filter (const String& category, const String& search, int kindFilter) const
{
    std::vector<int> out;
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        auto& p = presets[(size_t) i];
        if (kindFilter >= 0 && (int) p.kind != kindFilter)
            continue;
        if (category.isNotEmpty() && p.category != category)
            continue;
        if (search.isNotEmpty())
        {
            const String hay = (p.name + " " + p.category + " " + p.tags.joinIntoString (" ") + " " + p.prompt).toLowerCase();
            bool ok = true;
            for (auto& w : StringArray::fromTokens (search.toLowerCase(), " ", ""))
                if (! hay.contains (w)) { ok = false; break; }
            if (! ok)
                continue;
        }
        out.push_back (i);
    }
    return out;
}
