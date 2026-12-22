#include "ParameterLayout.h"

#include "mod8/engine/Modulation.h"

namespace mod8::plugin
{

namespace
{
constexpr int kParamVersion = 1;

juce::ParameterID pid (const juce::String& id) { return { id, kParamVersion }; }

juce::String slotName (int s) { return "S" + juce::String (s + 1); }
} // namespace

const ParameterLayout& ParameterLayout::get()
{
    static const ParameterLayout layout;
    return layout;
}

juce::String ParameterLayout::shortType (const juce::String& typeId)
{
    auto s = typeId.startsWith ("mod8.") ? typeId.substring (5) : typeId;
    return s.replaceCharacter ('.', '-');
}

juce::String ParameterLayout::effectParamId (int slot, int effect, int p) const
{
    return "s" + juce::String (slot + 1) + "_" + shortType (effects[(size_t) effect].typeId) + "_"
           + prototypes[(size_t) effect]->params()[(size_t) p].id;
}

ParameterLayout::ParameterLayout()
{
    for (const auto& e : fx::availableEffects())
    {
        effects.push_back (e);
        prototypes.push_back (fx::createEffect (e.typeId));
    }

    auto add = [this] (ParamInfo info) {
        lookup[info.id] = (int) params.size();
        params.push_back (std::move (info));
    };

    for (int s = 0; s < kNumSlots; ++s)
        add ({ knobId (s), "Knob " + juce::String (s + 1), ParamKind::Knob, s });
    add ({ "morph", "Morph", ParamKind::Morph });
    for (int s = 0; s < kNumSlots; ++s)
    {
        add ({ slotMixId (s), slotName (s) + " Mix", ParamKind::SlotMix, s });
        add ({ slotBypassId (s), slotName (s) + " Bypass", ParamKind::SlotBypass, s });
    }
    add ({ "inputGain", "Input Gain", ParamKind::InputGain });
    add ({ "mix", "Global Mix", ParamKind::GlobalMix });
    add ({ "output", "Output Gain", ParamKind::OutputGain });
    add ({ "agcAmount", "Auto Gain Amount", ParamKind::AgcAmount });
    add ({ "limiter", "Limiter", ParamKind::LimiterOn });
    add ({ "limiterThreshold", "Limiter Threshold", ParamKind::LimiterThreshold });
    for (int l = 0; l < kNumLfos; ++l)
    {
        const auto n = "LFO " + juce::String (l + 1);
        add ({ lfoId (l, "rateHz"), n + " Rate Hz", ParamKind::LfoRateHz, -1, -1, -1, l });
        add ({ lfoId (l, "rateSync"), n + " Rate Sync", ParamKind::LfoRateSync, -1, -1, -1, l });
        add ({ lfoId (l, "amount"), n + " Amount", ParamKind::LfoAmount, -1, -1, -1, l });
    }

    effectBase.assign (kNumSlots, std::vector<int> (effects.size(), 0));
    for (int s = 0; s < kNumSlots; ++s)
        for (int e = 0; e < (int) effects.size(); ++e)
        {
            effectBase[(size_t) s][(size_t) e] = (int) params.size();
            const auto descs = prototypes[(size_t) e]->params();
            for (int p = 0; p < (int) descs.size(); ++p)
                add ({ effectParamId (s, e, p),
                       slotName (s) + " " + effects[(size_t) e].displayName + " " + descs[(size_t) p].name,
                       ParamKind::EffectParam, s, e, p });
        }
}

int ParameterLayout::indexOf (const juce::String& id) const noexcept
{
    const auto it = lookup.find (id);
    return it == lookup.end() ? -1 : it->second;
}

int ParameterLayout::effectIndex (const juce::String& typeId) const noexcept
{
    for (int e = 0; e < (int) effects.size(); ++e)
        if (typeId == effects[(size_t) e].typeId)
            return e;
    return -1;
}

juce::AudioProcessorValueTreeState::ParameterLayout ParameterLayout::create() const
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    // Percent for 0..1 controls, one decimal for dB.
    auto floatParam = [] (const ParamInfo& p, float lo, float hi, float def, const String& unit = {}) {
        auto attributes = AudioParameterFloatAttributes().withLabel (unit);
        if (unit == "dB")
            attributes = attributes.withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });
        else
            attributes = attributes.withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; });
        return std::make_unique<AudioParameterFloat> (pid (p.id), p.name, NormalisableRange<float> (lo, hi), def, attributes);
    };

    // ---- globals
    auto global = std::make_unique<AudioProcessorParameterGroup> ("global", "Global", " | ");
    StringArray syncNames;
    for (const auto& r : kLfoSyncRates)
        syncNames.add (r.name);

    for (const auto& p : params)
    {
        switch (p.kind)
        {
            case ParamKind::Knob:
            case ParamKind::Morph:
            case ParamKind::GlobalMix:
                global->addChild (floatParam (p, 0.0f, 1.0f, p.kind == ParamKind::GlobalMix ? 1.0f : 0.0f));
                break;
            case ParamKind::SlotMix:     global->addChild (floatParam (p, 0.0f, 1.0f, 1.0f)); break;
            case ParamKind::SlotBypass:  global->addChild (std::make_unique<AudioParameterBool> (pid (p.id), p.name, false)); break;
            case ParamKind::InputGain:   global->addChild (floatParam (p, -24.0f, 24.0f, 0.0f, "dB")); break;
            case ParamKind::OutputGain:  global->addChild (floatParam (p, -24.0f, 12.0f, 0.0f, "dB")); break;
            case ParamKind::AgcAmount:   global->addChild (floatParam (p, 0.0f, 1.0f, 1.0f)); break;
            case ParamKind::LimiterOn:   global->addChild (std::make_unique<AudioParameterBool> (pid (p.id), p.name, true)); break;
            case ParamKind::LimiterThreshold: global->addChild (floatParam (p, -24.0f, 0.0f, -0.3f, "dB")); break;
            case ParamKind::LfoRateHz:
                global->addChild (std::make_unique<AudioParameterFloat> (
                    pid (p.id), p.name, NormalisableRange<float> (0.01f, 40.0f, 0.0f, 0.3f), 1.0f,
                    AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (
                        [] (float v, int) { return String (v, v < 1.0f ? 2 : 1) + " Hz"; })));
                break;
            case ParamKind::LfoRateSync:
                global->addChild (std::make_unique<AudioParameterChoice> (pid (p.id), p.name, syncNames, 8));
                break;
            case ParamKind::LfoAmount:   global->addChild (floatParam (p, 0.0f, 1.0f, 1.0f)); break;
            case ParamKind::EffectParam: break;
        }
    }
    layout.add (std::move (global));

    // ---- effect parameters, grouped per slot and effect
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto slotGroup = std::make_unique<AudioProcessorParameterGroup> ("slot" + String (s + 1), "Slot " + String (s + 1), " | ");
        for (int e = 0; e < numEffects(); ++e)
        {
            auto fxGroup = std::make_unique<AudioProcessorParameterGroup> (
                "slot" + String (s + 1) + "_" + shortType (effects[(size_t) e].typeId), effects[(size_t) e].displayName, " | ");
            const Effect* proto = prototypes[(size_t) e].get();
            const auto descs = proto->params();
            for (int p = 0; p < (int) descs.size(); ++p)
            {
                const ParamDesc* d = &descs[(size_t) p];
                const ParamInfo& info = params[(size_t) effectParamIndex (s, e, p)];

                // Host-normalised value == the effect's own normalised value.
                NormalisableRange<float> range (
                    d->minValue, d->maxValue,
                    [d] (float, float, float n) { return d->fromNormalised (n); },
                    [d] (float, float, float v) { return d->toNormalised (v); },
                    [d] (float, float, float v) { return d->isDiscrete() ? d->fromNormalised (d->toNormalised (v))
                                                                          : jlimit (d->minValue, d->maxValue, v); });

                auto attributes = AudioParameterFloatAttributes()
                    .withLabel (d->unit)
                    .withStringFromValueFunction ([proto, p, d] (float v, int) {
                        char buf[64] = {};
                        proto->valueText ((size_t) p, d->toNormalised (v), buf, sizeof (buf));
                        return String (buf);
                    })
                    .withValueFromStringFunction ([d] (const String& text) {
                        if (d->choiceNames != nullptr)
                            for (int c = 0; c < d->numSteps; ++c)
                                if (text.trim().equalsIgnoreCase (d->choiceNames[c]))
                                    return d->minValue + (float) c;
                        return text.getFloatValue();
                    });

                fxGroup->addChild (std::make_unique<AudioParameterFloat> (pid (info.id), info.name, range,
                                                                          d->defaultValue, attributes));
            }
            slotGroup->addChild (std::move (fxGroup));
        }
        layout.add (std::move (slotGroup));
    }
    return layout;
}

} // namespace mod8::plugin
