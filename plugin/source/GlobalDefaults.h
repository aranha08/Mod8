#pragma once

#include "PluginState.h"

#include <juce_core/juce_core.h>

namespace mod8::plugin
{

// Settings remembered for new Mod8 instances (round 19), in a small JSON file
// in the user's application data folder (AATM/Mod8/Defaults.json; the
// MOD8_DEFAULTS_FILE environment variable overrides it, e.g. for tests).
//
//  - Preferences (Live/Quality, window size, knob reset, stop with host, CC
//    and routing locks, tooltips, soft takeover): a new instance starts from
//    them; a project still recalls its own. Written only when the user
//    changes one, and only the fields that changed.
//  - Machine settings (preset folder, OpenGL): only here, never in projects.
// Message thread only.
struct GlobalDefaults
{
    static juce::File file();

    static void applyTo (PluginSettings& s);
    static void storeChanged (const PluginSettings& now, const PluginSettings& before);
    static bool samePreferences (const PluginSettings& a, const PluginSettings& b);

    static juce::File defaultPresetRoot();
    static juce::File presetRoot();                // the custom folder, or the default
    static void setPresetRoot (const juce::File& dir); // File() = back to the default

    static juce::StringArray favourites();
    static void setFavourites (const juce::StringArray& keys);

    // < > in the header steps through favourites only.
    static bool stepFavouritesOnly();
    static void setStepFavouritesOnly (bool on);

    static bool useOpenGL();
    static void setUseOpenGL (bool on);

private:
    static juce::var read();
    static void write (const juce::var& v);
    static void set (const juce::Identifier& key, const juce::var& value);
};

} // namespace mod8::plugin
