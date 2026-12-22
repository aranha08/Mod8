#pragma once

#include "mod8/effects/RhythmEffects.h"
#include "mod8/effects/SliceArrangerEffect.h"
#include "mod8/engine/Engine.h"

#include <juce_core/juce_core.h>

#include <array>
#include <memory>
#include <vector>

namespace mod8::plugin
{

// Everything about a slot that is not a host parameter.
struct SlotState
{
    int effect = -1; // ParameterLayout effect index, -1 = empty
    // Macro mappings are kept per effect type, so switching effects and
    // back restores them (like the parameter values do).
    std::vector<std::array<MacroAssignment, kMaxParamsPerEffect>> macros;
    std::vector<bool> macrosInitialised;
    NoteValue keySync;
    float activationThreshold = 0.0f;
    TailMode tailMode = TailMode::Cut;
    juce::String presetName; // the effect preset last loaded or saved

    // Pattern banks (immutable; edits replace them).
    std::array<std::shared_ptr<const fx::RhythmBank>, 3> rhythmBanks; // Volume, Filter, Time
    std::shared_ptr<const fx::SliceBank> sliceBank;
};

struct PluginSettings
{
    QualityMode quality = QualityMode::Live;
    bool resetKnobsOnLoad = true; // round 13: presets load with knobs at 0
    bool ccRecallLock = false;    // keep MIDI mappings when loading presets
    bool routingLock = false;     // keep the routing when loading presets (round 18)
    bool agcEnabled = false;
    float limiterReleaseMs = 50.0f;
    bool stopWithHost = true;
    int bufferBars = 2;
    int keyRoot = 0, keyScale = 1;
    float zoom = 1.0f; // GUI zoom (75 .. 200 %)
    bool tooltips = true;      // hover help (round 19)
    bool softTakeover = false; // MIDI CC only takes over once it passes the value (round 19)
};

// The non-parameter part of the plugin state (message thread only).
struct PluginState
{
    PluginState();

    std::array<SlotState, kNumSlots> slots;
    MorphSettings morph;
    std::array<juce::String, kNumMorphSnapshots> morphNames; // round 19: snapshot names
    juce::String presetKey, presetName; // the global preset last loaded (round 20)
    RoutingSettings routing;
    ModulationSettings modulation; // LFO rate/amount come from host parameters
    PluginSettings settings;

    // Macro mapping of slot s for its current effect (initialised from the
    // effect's defaults the first time).
    std::array<MacroAssignment, kMaxParamsPerEffect>& currentMacros (int slot);

    juce::var toVar() const;
    void fromVar (const juce::var& v);
};

// JSON helpers shared by state, presets and banks.
namespace json
{
juce::var macroToVar (const MacroAssignment& m);
MacroAssignment macroFromVar (const juce::var& v);
juce::var rhythmBankToVar (const fx::RhythmBank& b);
std::shared_ptr<const fx::RhythmBank> rhythmBankFromVar (const juce::var& v);
juce::var sliceBankToVar (const fx::SliceBank& b);
std::shared_ptr<const fx::SliceBank> sliceBankFromVar (const juce::var& v);
} // namespace json

} // namespace mod8::plugin
