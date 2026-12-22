#include "FactoryLibrary.h"

#include "GlobalDefaults.h"
#include "PluginProcessor.h"

#include <Mod8Factory.h>

namespace mod8::plugin
{

namespace
{
juce::var parseResource (const char* data, int size)
{
    return juce::JSON::parse (juce::String::fromUTF8 (data, size));
}
} // namespace

juce::var PresetItem::load() const
{
    return factory ? data : Mod8Processor::loadJson (file);
}

const FactoryLibrary& FactoryLibrary::get()
{
    static const FactoryLibrary library;
    return library;
}

FactoryLibrary::FactoryLibrary()
{
    const auto globalsJson = parseResource (Mod8Factory::global_json, Mod8Factory::global_jsonSize);
    if (auto* cats = globalsJson["categories"].getArray())
        for (const auto& c : *cats)
            categoryOrder.add (c.toString());
    if (auto* list = globalsJson["presets"].getArray())
        for (const auto& p : *list)
        {
            PresetItem item;
            item.factory = true;
            item.name = p["name"].toString();
            item.category = p["category"].toString();
            item.description = p["description"].toString();
            item.key = "factory:global/" + item.category + "/" + item.name;
            item.data = p;
            categoryOrder.addIfNotAlreadyThere (item.category);
            globalPresets.push_back (item);
        }
    std::stable_sort (globalPresets.begin(), globalPresets.end(), [this] (const PresetItem& a, const PresetItem& b) {
        return categoryOrder.indexOf (a.category) < categoryOrder.indexOf (b.category);
    });

    const auto effectsJson = parseResource (Mod8Factory::effect_json, Mod8Factory::effect_jsonSize);
    if (auto* list = effectsJson["presets"].getArray())
        for (const auto& p : *list)
        {
            PresetItem item;
            item.factory = true;
            item.name = p["name"].toString();
            item.category = p["effect"].toString(); // the effect type id
            item.description = p["description"].toString();
            item.key = "factory:effect/" + item.category + "/" + item.name;
            item.data = p;
            effectItems.push_back (item);
        }

    const auto banksJson = parseResource (Mod8Factory::banks_json, Mod8Factory::banks_jsonSize);
    if (auto* list = banksJson["presets"].getArray())
        for (const auto& p : *list)
        {
            PresetItem item;
            item.factory = true;
            item.name = p["name"].toString();
            item.category = p["kind"].toString() == "slice" ? juce::String ("slice") : "rhythm" + juce::String ((int) p["type"]);
            item.description = p["description"].toString();
            item.key = "factory:bank/" + item.category + "/" + item.name;
            item.data = p;
            bankItems.push_back (item);
        }
}

std::vector<const PresetItem*> FactoryLibrary::effectPresets (const juce::String& typeId) const
{
    std::vector<const PresetItem*> out;
    for (const auto& item : effectItems)
        if (item.category == typeId)
            out.push_back (&item);
    return out;
}

std::vector<const PresetItem*> FactoryLibrary::rhythmBanks (int type) const
{
    std::vector<const PresetItem*> out;
    for (const auto& item : bankItems)
        if (item.category == "rhythm" + juce::String (type))
            out.push_back (&item);
    return out;
}

std::vector<const PresetItem*> FactoryLibrary::sliceBanks() const
{
    std::vector<const PresetItem*> out;
    for (const auto& item : bankItems)
        if (item.category == "slice")
            out.push_back (&item);
    return out;
}

namespace
{
template <typename Accept>
void addUserFiles (std::vector<PresetItem>& out, const juce::String& kind, Accept&& accept)
{
    const auto root = Mod8Processor::presetFolder (kind);
    for (const auto& f : Mod8Processor::listPresets (kind))
    {
        const auto v = Mod8Processor::loadJson (f);
        if (! accept (v))
            continue;
        PresetItem item;
        item.factory = false;
        item.file = f;
        item.name = f.getFileNameWithoutExtension();
        const auto parent = f.getParentDirectory();
        item.category = parent == root ? juce::String ("User") : "User / " + parent.getRelativePathFrom (root);
        item.description = v["description"].toString();
        item.key = "user:" + f.getFullPathName();
        out.push_back (item);
    }
}
} // namespace

std::vector<PresetItem> listGlobalPresets()
{
    std::vector<PresetItem> out (FactoryLibrary::get().globals());
    addUserFiles (out, "Global", [] (const juce::var& v) { return v["format"].toString() == "mod8-global"; });
    return out;
}

std::vector<PresetItem> listEffectPresets (const juce::String& typeId)
{
    std::vector<PresetItem> out;
    for (const auto* item : FactoryLibrary::get().effectPresets (typeId))
        out.push_back (*item);
    addUserFiles (out, "Effect", [&typeId] (const juce::var& v) { return v["effect"].toString() == typeId; });
    return out;
}

std::vector<PresetItem> listRhythmBanks (int type)
{
    std::vector<PresetItem> out;
    for (const auto* item : FactoryLibrary::get().rhythmBanks (type))
        out.push_back (*item);
    addUserFiles (out, "Rhythm", [type] (const juce::var& v) { return v["kind"].toString() == "rhythm" && (int) v["type"] == type; });
    return out;
}

std::vector<PresetItem> listSliceBanks()
{
    std::vector<PresetItem> out;
    for (const auto* item : FactoryLibrary::get().sliceBanks())
        out.push_back (*item);
    addUserFiles (out, "Slice", [] (const juce::var& v) { return v["kind"].toString() == "slice"; });
    return out;
}

juce::StringArray favourites() { return GlobalDefaults::favourites(); }
bool isFavourite (const juce::String& key) { return GlobalDefaults::favourites().contains (key); }

void setFavourite (const juce::String& key, bool on)
{
    auto list = GlobalDefaults::favourites();
    if (on)
        list.addIfNotAlreadyThere (key);
    else
        list.removeString (key);
    GlobalDefaults::setFavourites (list);
}

} // namespace mod8::plugin
