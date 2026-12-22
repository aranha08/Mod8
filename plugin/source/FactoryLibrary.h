#pragma once

#include <juce_core/juce_core.h>

#include <vector>

namespace mod8::plugin
{

// One preset or bank in the catalogue: factory (built into the plugin,
// read-only) or user (a JSON file in the preset folder).
struct PresetItem
{
    juce::String key;          // "factory:global/<category>/<name>" or "user:<full path>"
    juce::String name, category, description;
    bool factory = false;
    juce::File file;           // user presets
    juce::var data;            // factory presets (parsed once)

    juce::var load() const;    // the preset JSON (reads the file for user presets)
};

// The factory content (round 20), parsed once from the JSON built into the
// plugin (plugin/resources/factory, made by tools/factory/make_factory.py).
// Message thread only.
class FactoryLibrary
{
public:
    static const FactoryLibrary& get();

    // Global presets in category order (categories in their factory order).
    const std::vector<PresetItem>& globals() const noexcept { return globalPresets; }
    const juce::StringArray& categories() const noexcept { return categoryOrder; }
    // Effect presets for one effect type.
    std::vector<const PresetItem*> effectPresets (const juce::String& typeId) const;
    // Rhythm banks for type 0 volume, 1 filter, 2 time; slice banks.
    std::vector<const PresetItem*> rhythmBanks (int type) const;
    std::vector<const PresetItem*> sliceBanks() const;
    int numEffectPresets() const noexcept { return (int) effectItems.size(); }
    int numBanks() const noexcept { return (int) bankItems.size(); }

private:
    FactoryLibrary();
    std::vector<PresetItem> globalPresets, effectItems, bankItems;
    juce::StringArray categoryOrder;
};

// Global presets: factory first (by category), then the user's files
// (category "User", or "User / <subfolder>").
std::vector<PresetItem> listGlobalPresets();
// Effect presets for one effect: factory, then user files for that effect.
std::vector<PresetItem> listEffectPresets (const juce::String& typeId);
// Rhythm (type 0-2) / slice banks: factory, then user files.
std::vector<PresetItem> listRhythmBanks (int type);
std::vector<PresetItem> listSliceBanks();

// Favourites (stored in the global defaults file, by key).
bool isFavourite (const juce::String& key);
void setFavourite (const juce::String& key, bool on);
juce::StringArray favourites();

} // namespace mod8::plugin
