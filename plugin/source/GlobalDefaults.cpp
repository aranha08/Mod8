#include "GlobalDefaults.h"

#include <cstdlib>

namespace mod8::plugin
{

namespace
{
// The preferences, by name (one place, so read / write / compare agree).
template <typename Fn>
void forEachPreference (PluginSettings& s, Fn&& fn)
{
    int quality = (int) s.quality;
    fn ("quality", quality);
    s.quality = quality == (int) QualityMode::Quality ? QualityMode::Quality : QualityMode::Live;
    fn ("zoom", s.zoom);
    fn ("resetKnobsOnLoad", s.resetKnobsOnLoad);
    fn ("stopWithHost", s.stopWithHost);
    fn ("ccRecallLock", s.ccRecallLock);
    fn ("routingLock", s.routingLock);
    fn ("tooltips", s.tooltips);
    fn ("softTakeover", s.softTakeover);
}
} // namespace

juce::File GlobalDefaults::file()
{
    if (const char* overrideFile = std::getenv ("MOD8_DEFAULTS_FILE"); overrideFile != nullptr && *overrideFile != 0)
        return juce::File (overrideFile);
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("AATM")
        .getChildFile ("Mod8")
        .getChildFile ("Defaults.json");
}

juce::var GlobalDefaults::read()
{
    // The GUI asks often (favourites, menus): parse only when the file changed.
    // Callers get their own copy.
    static juce::CriticalSection lock;
    static juce::String cachedPath;
    static juce::int64 cachedTime = 0, cachedSize = -1;
    static juce::var cached;

    const auto f = file();
    const juce::ScopedLock sl (lock);
    const auto time = f.getLastModificationTime().toMilliseconds(), size = f.existsAsFile() ? f.getSize() : (juce::int64) -1;
    // (A file changed within the last two seconds may change again unnoticed.)
    if (f.getFullPathName() != cachedPath || time != cachedTime || size != cachedSize
        || juce::Time::currentTimeMillis() - time < 2000)
    {
        const auto v = size >= 0 ? juce::JSON::parse (f) : juce::var();
        cached = v.isObject() ? v : juce::var();
        cachedPath = f.getFullPathName();
        cachedTime = time;
        cachedSize = size;
    }
    return cached.clone();
}

void GlobalDefaults::write (const juce::var& v)
{
    const auto f = file();
    f.getParentDirectory().createDirectory();
    f.replaceWithText (juce::JSON::toString (v));
}

void GlobalDefaults::set (const juce::Identifier& key, const juce::var& value)
{
    auto v = read();
    if (! v.isObject())
        v = juce::var (new juce::DynamicObject());
    v.getDynamicObject()->setProperty (key, value);
    write (v);
}

void GlobalDefaults::applyTo (PluginSettings& s)
{
    const auto v = read();
    if (! v.isObject())
        return;
    forEachPreference (s, [&v] (const char* key, auto& field) {
        using T = std::decay_t<decltype (field)>;
        if (v.hasProperty (key))
            field = (T) v[key];
    });
    s.zoom = juce::jlimit (0.75f, 2.0f, s.zoom);
}

void GlobalDefaults::storeChanged (const PluginSettings& now, const PluginSettings& before)
{
    PluginSettings a = now, b = before;
    std::vector<std::pair<juce::String, juce::var>> changed;
    std::vector<juce::var> beforeValues;
    forEachPreference (b, [&beforeValues] (const char*, auto& field) { beforeValues.push_back (field); });
    size_t i = 0;
    forEachPreference (a, [&] (const char* key, auto& field) {
        const juce::var value (field);
        if (value != beforeValues[i++])
            changed.emplace_back (key, value);
    });
    if (changed.empty())
        return;
    auto v = read();
    if (! v.isObject())
        v = juce::var (new juce::DynamicObject());
    for (const auto& [key, value] : changed)
        v.getDynamicObject()->setProperty (key, value);
    write (v);
}

bool GlobalDefaults::samePreferences (const PluginSettings& a, const PluginSettings& b)
{
    PluginSettings x = a, y = b;
    std::vector<juce::var> values;
    forEachPreference (x, [&values] (const char*, auto& field) { values.push_back (field); });
    size_t i = 0;
    bool same = true;
    forEachPreference (y, [&] (const char*, auto& field) { same = same && juce::var (field) == values[i++]; });
    return same;
}

juce::File GlobalDefaults::defaultPresetRoot()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Mod8").getChildFile ("Presets");
}

juce::File GlobalDefaults::presetRoot()
{
    const auto custom = read()["presetFolder"].toString();
    if (custom.isNotEmpty() && juce::File::isAbsolutePath (custom))
        return juce::File (custom);
    return defaultPresetRoot();
}

void GlobalDefaults::setPresetRoot (const juce::File& dir)
{
    set ("presetFolder", dir == juce::File() ? juce::String() : dir.getFullPathName());
}

juce::StringArray GlobalDefaults::favourites()
{
    juce::StringArray out;
    const auto v = read(); // keep the parsed file alive while reading from it
    if (auto* list = v["favourites"].getArray())
        for (const auto& k : *list)
            out.add (k.toString());
    return out;
}

void GlobalDefaults::setFavourites (const juce::StringArray& keys)
{
    juce::Array<juce::var> list;
    for (const auto& k : keys)
        list.add (k);
    set ("favourites", list);
}

bool GlobalDefaults::stepFavouritesOnly() { return (bool) read()["stepFavouritesOnly"]; }
void GlobalDefaults::setStepFavouritesOnly (bool on) { set ("stepFavouritesOnly", on); }

bool GlobalDefaults::useOpenGL()
{
    const auto v = read();
    return v.hasProperty ("openGL") ? (bool) v["openGL"] : true;
}

void GlobalDefaults::setUseOpenGL (bool on) { set ("openGL", on); }

} // namespace mod8::plugin
