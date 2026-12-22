#include "Mappings.h"

namespace mod8::gui
{

using plugin::Mod8Processor;
using plugin::ParameterLayout;
using plugin::PluginState;

namespace
{
juce::String paramName (const Mod8Processor& proc, int slot, int param)
{
    const int e = proc.getState().slots[(size_t) slot].effect;
    if (e < 0)
        return "?";
    const auto descs = ParameterLayout::get().prototype (e).params();
    return param >= 0 && param < (int) descs.size() ? juce::String (descs[(size_t) param].name) : juce::String ("?");
}

juce::String percent (float amount)
{
    return (amount >= 0.0f ? "+" : "-") + juce::String (juce::roundToInt (std::abs (amount) * 100.0f)) + "%";
}
} // namespace

std::vector<Mappings::Entry> Mappings::forSlot (const Mod8Processor& proc, int slot)
{
    std::vector<Entry> out;
    const auto& st = proc.getState();
    const auto& s = st.slots[(size_t) slot];
    if (s.effect >= 0 && s.macrosInitialised[(size_t) s.effect])
    {
        const auto n = ParameterLayout::get().prototype (s.effect).params().size();
        for (size_t p = 0; p < n; ++p)
        {
            const auto& m = s.macros[(size_t) s.effect][p];
            if (m.amount != 0.0f)
                out.push_back ({ Entry::Kind::Macro, -1, -1, slot, (int) p, m.amount, true, m.curve, "Main knob",
                                 paramName (proc, slot, (int) p), theme::accent });
        }
    }
    for (int a = 0; a < st.modulation.numAssignments; ++a)
    {
        const auto& m = st.modulation.assignments[(size_t) a];
        if (m.slot != slot || (m.target != ModTarget::SlotParam && m.target != ModTarget::Knob))
            continue;
        if (m.target == ModTarget::SlotParam && m.effect >= 0 && m.effect != s.effect)
            continue; // made for another effect: rests until that one is back
        out.push_back ({ Entry::Kind::Matrix, a, m.source, slot, m.param, m.depth, m.unipolar, {}, sourceName (m.source),
                         m.target == ModTarget::Knob ? juce::String ("Main knob") : paramName (proc, slot, m.param),
                         sourceColour (m.source) });
    }
    return out;
}

std::vector<ParamKnob::Chip> Mappings::chipsFor (const Mod8Processor& proc, int slot, int param)
{
    std::vector<ParamKnob::Chip> chips;
    for (const auto& e : forSlot (proc, slot))
        if (e.param == param && e.targetName != "Main knob")
            chips.push_back ({ (e.kind == Entry::Kind::Macro ? juce::String ("Knob") : e.sourceName) + " " + percent (e.amount), e.colour });
    return chips;
}

std::vector<Mappings::Entry> Mappings::decorate (const Mod8Processor& proc, int slot, int param, float baseNorm, ParamKnob& knob)
{
    std::vector<ParamKnob::Ring> rings;
    std::vector<ParamKnob::Chip> chips;
    std::vector<Entry> used;
    for (const auto& e : forSlot (proc, slot))
    {
        if (e.param != param || e.targetName == "Main knob")
            continue;
        used.push_back (e);
        if (e.kind == Entry::Kind::Macro)
        {
            const float end = juce::jlimit (0.0f, 1.0f, baseNorm + e.amount);
            rings.push_back ({ baseNorm, end, e.colour, end });
            chips.push_back ({ "Knob " + percent (e.amount), e.colour });
        }
        else
        {
            const float lo = e.unipolar ? baseNorm : baseNorm - std::abs (e.amount);
            const float hi = baseNorm + std::abs (e.amount);
            // The handle sits at base + depth: past the base the depth is negative.
            rings.push_back ({ juce::jlimit (0.0f, 1.0f, lo), juce::jlimit (0.0f, 1.0f, hi), e.colour,
                               juce::jlimit (0.0f, 1.0f, baseNorm + e.amount) });
            chips.push_back ({ e.sourceName + " " + percent (e.amount), e.colour });
        }
    }
    knob.setRings (std::move (rings));
    knob.setChips (std::move (chips));
    return used;
}

bool Mappings::dropOnParam (Mod8Processor& proc, const DragSource& src, int slot, int param)
{
    if (src.kind == DragSource::Kind::Macro)
    {
        if (src.index != slot)
            return false; // a main knob only drives its own slot
        proc.modifyState ("Map main knob", [slot, param] (PluginState& s) {
            auto& m = s.currentMacros (slot)[(size_t) param];
            if (m.amount == 0.0f)
                m.amount = 0.5f;
        });
        return true;
    }
    if (src.kind == DragSource::Kind::Lfo)
    {
        proc.modifyState ("Map modulation", [&] (PluginState& s) {
            auto& mod = s.modulation;
            for (int a = 0; a < mod.numAssignments; ++a)
            {
                const auto& m = mod.assignments[(size_t) a];
                if (m.source == src.index && m.target == ModTarget::SlotParam && m.slot == slot && m.param == param
                    && (m.effect < 0 || m.effect == s.slots[(size_t) slot].effect))
                    return; // already mapped
            }
            if (mod.numAssignments < kMaxModAssignments)
                mod.assignments[(size_t) mod.numAssignments++] = { src.index, ModTarget::SlotParam, slot, param, 0.3f, false,
                                                                    s.slots[(size_t) slot].effect };
        });
        return true;
    }
    return false;
}

bool Mappings::dropOnTarget (Mod8Processor& proc, const DragSource& src, ModTarget target, int slot)
{
    if (src.kind != DragSource::Kind::Lfo)
        return false;
    if ((target == ModTarget::LfoRate || target == ModTarget::LfoAmount) && src.index == slot)
        return false; // an LFO does not modulate itself
    proc.modifyState ("Map modulation", [&] (PluginState& s) {
        auto& mod = s.modulation;
        for (int a = 0; a < mod.numAssignments; ++a)
        {
            const auto& m = mod.assignments[(size_t) a];
            if (m.source == src.index && m.target == target && m.slot == slot)
                return; // already mapped
        }
        if (mod.numAssignments < kMaxModAssignments)
            mod.assignments[(size_t) mod.numAssignments++] = { src.index, target, slot, 0, target == ModTarget::Knob ? 0.5f : 0.3f,
                                                                target == ModTarget::Knob };
    });
    return true;
}

void Mappings::setAmount (Mod8Processor& proc, const Entry& e, float amount)
{
    proc.modifyState ("Mapping depth", [&] (PluginState& s) {
        if (e.kind == Entry::Kind::Macro)
            s.currentMacros (e.slot)[(size_t) e.param].amount = amount;
        else if (e.matrixIndex >= 0 && e.matrixIndex < s.modulation.numAssignments)
            s.modulation.assignments[(size_t) e.matrixIndex].depth = amount;
    });
}

void Mappings::setUnipolar (Mod8Processor& proc, const Entry& e, bool unipolar)
{
    if (e.kind != Entry::Kind::Matrix)
        return;
    proc.modifyState (unipolar ? "Unipolar mapping" : "Bipolar mapping", [&] (PluginState& s) {
        if (e.matrixIndex >= 0 && e.matrixIndex < s.modulation.numAssignments)
            s.modulation.assignments[(size_t) e.matrixIndex].unipolar = unipolar;
    });
}

void Mappings::setCurve (Mod8Processor& proc, const Entry& e, CurveType type, float shape)
{
    if (e.kind != Entry::Kind::Macro)
        return;
    proc.modifyState ("Knob curve", [&] (PluginState& s) {
        auto& c = s.currentMacros (e.slot)[(size_t) e.param].curve;
        c.type = type;
        c.shape = juce::jlimit (0.0f, 1.0f, shape);
    });
}

const char* Mappings::curveName (CurveType t)
{
    switch (t)
    {
        case CurveType::Linear: return "Linear";
        case CurveType::Exponential: return "Exponential";
        case CurveType::Logarithmic: return "Logarithmic";
        case CurveType::SCurve: return "S-curve";
        case CurveType::Steps: return "Steps";
        case CurveType::DelayedStart: return "Delayed start";
        case CurveType::EarlyFinish: return "Early finish";
        case CurveType::Custom: return "Custom";
    }
    return "Linear";
}

void Mappings::remove (Mod8Processor& proc, const Entry& e)
{
    proc.modifyState ("Remove mapping", [&] (PluginState& s) {
        if (e.kind == Entry::Kind::Macro)
        {
            s.currentMacros (e.slot)[(size_t) e.param].amount = 0.0f;
            return;
        }
        auto& mod = s.modulation;
        if (e.matrixIndex < 0 || e.matrixIndex >= mod.numAssignments)
            return;
        for (int a = e.matrixIndex; a + 1 < mod.numAssignments; ++a)
            mod.assignments[(size_t) a] = mod.assignments[(size_t) a + 1];
        --mod.numAssignments;
    });
}

} // namespace mod8::gui
