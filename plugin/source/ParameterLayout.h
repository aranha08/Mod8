#pragma once

#include "mod8/core/Effect.h"
#include "mod8/effects/EffectFactory.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

namespace mod8::plugin
{

// What a host parameter controls.
enum class ParamKind
{
    Knob,             // slot main knob
    Morph,
    SlotMix,
    SlotBypass,
    InputGain,
    GlobalMix,
    OutputGain,
    AgcAmount,
    LimiterOn,
    LimiterThreshold,
    LfoRateHz,
    LfoRateSync,
    LfoAmount,
    EffectParam       // slot x effect type x effect parameter
};

struct ParamInfo
{
    juce::String id, name;
    ParamKind kind = ParamKind::Knob;
    int slot = -1, effect = -1, param = -1, lfo = -1;
};

// The complete, fixed list of host parameters (round 13, option B):
// every parameter of every effect for every slot, plus the globals.
// Built once; parameter IDs never change between versions.
class ParameterLayout
{
public:
    static const ParameterLayout& get();

    juce::AudioProcessorValueTreeState::ParameterLayout create() const;

    const std::vector<ParamInfo>& all() const noexcept { return params; }
    int indexOf (const juce::String& id) const noexcept;

    int numEffects() const noexcept { return (int) effects.size(); }
    const fx::EffectInfo& effectInfo (int e) const noexcept { return effects[(size_t) e]; }
    const Effect& prototype (int e) const noexcept { return *prototypes[(size_t) e]; }
    int effectIndex (const juce::String& typeId) const noexcept;

    // Index (in all()) of slot s, effect e, parameter p.
    int effectParamIndex (int slot, int effect, int p) const noexcept
    {
        return effectBase[(size_t) slot][(size_t) effect] + p;
    }

    static juce::String knobId (int slot) { return "knob" + juce::String (slot + 1); }
    static juce::String slotMixId (int slot) { return "s" + juce::String (slot + 1) + "_mix"; }
    static juce::String slotBypassId (int slot) { return "s" + juce::String (slot + 1) + "_bypass"; }
    static juce::String lfoId (int lfo, const char* what) { return "lfo" + juce::String (lfo + 1) + "_" + what; }
    static juce::String shortType (const juce::String& typeId);
    juce::String effectParamId (int slot, int effect, int p) const;

private:
    ParameterLayout();

    std::vector<ParamInfo> params;
    std::vector<fx::EffectInfo> effects;
    std::vector<std::unique_ptr<Effect>> prototypes;
    std::vector<std::vector<int>> effectBase; // [slot][effect] -> first index
    std::unordered_map<juce::String, int> lookup;
};

} // namespace mod8::plugin
