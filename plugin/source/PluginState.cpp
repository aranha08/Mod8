#include "PluginState.h"

#include "ParameterLayout.h"

#include "mod8/core/Scale.h"
namespace mod8::plugin
{

using juce::var;

namespace
{
var obj() { return var (new juce::DynamicObject()); }
void set (var& o, const char* key, const var& value) { o.getDynamicObject()->setProperty (key, value); }
var get (const var& o, const char* key, const var& fallback = {})
{
    return o.hasProperty (key) ? o[key] : fallback;
}

// Files can be damaged, edited by hand or made by a newer version: numbers
// that select something are always brought back into range.
template <typename Enum>
Enum enumFrom (const var& v, Enum last)
{
    const int i = (int) v;
    return i >= 0 && i <= (int) last ? (Enum) i : (Enum) 0;
}

float unit (const var& v) { return juce::jlimit (0.0f, 1.0f, (float) v); }

var curveToVar (const TransformCurve& c)
{
    var o = obj();
    set (o, "type", (int) c.type);
    set (o, "shape", c.shape);
    juce::Array<var> pts;
    for (int i = 0; i < c.numPoints; ++i)
        pts.add (juce::Array<var> { c.points[(size_t) i].x, c.points[(size_t) i].y });
    set (o, "points", pts);
    return o;
}

TransformCurve curveFromVar (const var& v)
{
    TransformCurve c;
    c.type = enumFrom (get (v, "type", 0), CurveType::Custom);
    c.shape = unit (get (v, "shape", 0.5f));
    if (auto* pts = get (v, "points").getArray())
    {
        c.numPoints = std::min (pts->size(), TransformCurve::kMaxPoints);
        for (int i = 0; i < c.numPoints; ++i)
            c.points[(size_t) i] = { std::max (i > 0 ? c.points[(size_t) i - 1].x : 0.0f, unit ((*pts)[i][0])), unit ((*pts)[i][1]) };
    }
    return c;
}

var lfoToVar (const LfoSettings& l)
{
    var o = obj();
    set (o, "wave", (int) l.wave);
    set (o, "sync", l.sync);
    set (o, "phase", l.phase);
    set (o, "trigger", (int) l.trigger);
    set (o, "retriggerSlot", l.retriggerSlot);
    set (o, "oneShot", l.oneShot);
    set (o, "smooth", l.smooth);
    juce::Array<var> pts;
    for (int i = 0; i < l.numPoints; ++i)
        pts.add (juce::Array<var> { l.points[(size_t) i].x, l.points[(size_t) i].y });
    set (o, "points", pts);
    return o;
}

LfoSettings lfoFromVar (const var& v)
{
    LfoSettings l;
    l.wave = enumFrom (get (v, "wave", 0), LfoWave::Custom);
    l.sync = (bool) get (v, "sync", true);
    l.phase = unit (get (v, "phase", 0.0f));
    l.trigger = enumFrom (get (v, "trigger", 1), LfoTrigger::Retrigger);
    l.retriggerSlot = juce::jlimit (0, kNumSlots - 1, (int) get (v, "retriggerSlot", 0));
    l.oneShot = (bool) get (v, "oneShot", false);
    l.smooth = unit (get (v, "smooth", 0.0f));
    if (auto* pts = get (v, "points").getArray())
    {
        l.numPoints = std::min (pts->size(), kMaxLfoPoints);
        for (int i = 0; i < l.numPoints; ++i)
            l.points[(size_t) i] = { std::max (i > 0 ? l.points[(size_t) i - 1].x : 0.0f, unit ((*pts)[i][0])),
                                     juce::jlimit (-1.0f, 1.0f, (float) (*pts)[i][1]) };
    }
    return l;
}
} // namespace

// ============================================================ JSON helpers

namespace json
{
var macroToVar (const MacroAssignment& m)
{
    var o = obj();
    set (o, "amount", m.amount);
    set (o, "curve", curveToVar (m.curve));
    return o;
}

MacroAssignment macroFromVar (const var& v)
{
    MacroAssignment m;
    m.amount = juce::jlimit (-1.0f, 1.0f, (float) get (v, "amount", 0.0f));
    m.curve = curveFromVar (get (v, "curve"));
    return m;
}

var rhythmBankToVar (const fx::RhythmBank& b)
{
    var o = obj();
    juce::Array<var> pats;
    for (const auto& p : b.patterns)
    {
        var pv = obj();
        set (pv, "name", juce::String (p.name));
        juce::Array<var> vals;
        for (int i = 0; i < p.numSteps; ++i)
            vals.add (p.values[(size_t) i]);
        set (pv, "values", vals);
        pats.add (pv);
    }
    set (o, "patterns", pats);
    juce::Array<var> order;
    for (int i = 0; i < b.orderLength; ++i)
        order.add ((int) b.order[(size_t) i]);
    set (o, "order", order);
    return o;
}

std::shared_ptr<const fx::RhythmBank> rhythmBankFromVar (const var& v)
{
    auto b = std::make_shared<fx::RhythmBank>();
    if (auto* pats = get (v, "patterns").getArray())
        for (int k = 0; k < std::min (pats->size(), fx::RhythmBank::kNumPatterns); ++k)
        {
            auto& p = b->patterns[(size_t) k];
            std::snprintf (p.name, sizeof (p.name), "%s", (*pats)[k]["name"].toString().toRawUTF8());
            if (auto* vals = (*pats)[k]["values"].getArray())
            {
                p.numSteps = juce::jlimit (1, fx::RhythmPattern::kMaxSteps, vals->size());
                for (int i = 0; i < p.numSteps; ++i)
                    p.values[(size_t) i] = (float) (*vals)[i];
            }
        }
    if (auto* order = get (v, "order").getArray())
    {
        b->orderLength = juce::jlimit (1, fx::RhythmBank::kNumPatterns, order->size());
        for (int i = 0; i < b->orderLength; ++i)
            b->order[(size_t) i] = (uint8_t) juce::jlimit (0, fx::RhythmBank::kNumPatterns - 1, (int) (*order)[i]);
    }
    return b;
}

var sliceBankToVar (const fx::SliceBank& b)
{
    juce::Array<var> pats;
    for (const auto& p : b.patterns)
    {
        var pv = obj();
        set (pv, "name", juce::String (p.name));
        juce::Array<var> src;
        for (auto s : p.source)
            src.add ((int) s);
        set (pv, "source", src);
        set (pv, "fillA", (int) p.fillA);
        set (pv, "fillB", (int) p.fillB);
        pats.add (pv);
    }
    var o = obj();
    set (o, "patterns", pats);
    return o;
}

std::shared_ptr<const fx::SliceBank> sliceBankFromVar (const var& v)
{
    auto b = std::make_shared<fx::SliceBank> (*fx::makeFactorySliceBank());
    if (auto* pats = get (v, "patterns").getArray())
        for (int k = 0; k < std::min (pats->size(), (int) b->patterns.size()); ++k)
        {
            auto& p = b->patterns[(size_t) k];
            std::snprintf (p.name, sizeof (p.name), "%s", (*pats)[k]["name"].toString().toRawUTF8());
            if (auto* src = (*pats)[k]["source"].getArray())
                for (int i = 0; i < std::min (src->size(), 16); ++i)
                    p.source[(size_t) i] = (uint8_t) juce::jlimit (0, 15, (int) (*src)[i]);
            p.fillA = (uint16_t) (int) (*pats)[k]["fillA"];
            p.fillB = (uint16_t) (int) (*pats)[k]["fillB"];
        }
    return b;
}
} // namespace json

// ============================================================ PluginState

PluginState::PluginState()
{
    const int n = ParameterLayout::get().numEffects();
    for (auto& s : slots)
    {
        s.macros.assign ((size_t) n, {});
        s.macrosInitialised.assign ((size_t) n, false);
    }
    // Morph snapshots start at "all knobs off".
}

std::array<MacroAssignment, kMaxParamsPerEffect>& PluginState::currentMacros (int slot)
{
    SlotState& s = slots[(size_t) slot];
    const int e = std::max (0, s.effect);
    auto& m = s.macros[(size_t) e];
    if (! s.macrosInitialised[(size_t) e])
    {
        const auto& proto = ParameterLayout::get().prototype (e);
        for (size_t p = 0; p < proto.params().size(); ++p)
            m[p].amount = proto.defaultMacroAmount (p);
        s.macrosInitialised[(size_t) e] = true;
    }
    return m;
}

var PluginState::toVar() const
{
    const auto& layout = ParameterLayout::get();
    var root = obj();

    juce::Array<var> slotArr;
    for (const auto& s : slots)
    {
        var sv = obj();
        set (sv, "effect", s.effect >= 0 ? juce::String (layout.effectInfo (s.effect).typeId) : juce::String());
        set (sv, "keySync", s.keySync.toIndex());
        set (sv, "threshold", s.activationThreshold);
        set (sv, "tail", (int) s.tailMode);
        if (s.presetName.isNotEmpty())
            set (sv, "presetName", s.presetName);

        var macros = obj();
        for (int e = 0; e < layout.numEffects(); ++e)
        {
            if (! s.macrosInitialised[(size_t) e])
                continue;
            juce::Array<var> list;
            for (size_t p = 0; p < layout.prototype (e).params().size(); ++p)
                list.add (json::macroToVar (s.macros[(size_t) e][p]));
            set (macros, layout.effectInfo (e).typeId, list);
        }
        set (sv, "macros", macros);

        const char* rhythmKeys[] = { "rhythmVolume", "rhythmFilter", "rhythmTime" };
        for (int k = 0; k < 3; ++k)
            if (s.rhythmBanks[(size_t) k])
                set (sv, rhythmKeys[k], json::rhythmBankToVar (*s.rhythmBanks[(size_t) k]));
        if (s.sliceBank)
            set (sv, "sliceBank", json::sliceBankToVar (*s.sliceBank));
        slotArr.add (sv);
    }
    set (root, "slots", slotArr);

    var morphV = obj();
    juce::Array<var> snaps;
    for (const auto& snap : morph.snapshots)
    {
        juce::Array<var> k;
        for (float v : snap)
            k.add (v);
        snaps.add (k);
    }
    set (morphV, "snapshots", snaps);
    juce::Array<var> stored, names;
    for (int i = 0; i < kNumMorphSnapshots; ++i)
    {
        stored.add (morph.stored[(size_t) i]);
        names.add (morphNames[(size_t) i]);
    }
    set (morphV, "stored", stored);
    set (morphV, "names", names);
    set (morphV, "glide", morph.glide);
    set (morphV, "jumpSync", morph.jumpSync.toIndex());
    set (root, "morph", morphV);

    var routingV = obj();
    juce::Array<var> order, parallel;
    for (int i = 0; i < kNumSlots; ++i)
    {
        order.add (routing.order[(size_t) i]);
        parallel.add (routing.parallelWithPrevious[(size_t) i]);
    }
    set (routingV, "order", order);
    set (routingV, "parallel", parallel);
    set (root, "routing", routingV);

    var modV = obj();
    juce::Array<var> lfos;
    for (const auto& l : modulation.lfos)
        lfos.add (lfoToVar (l));
    set (modV, "lfos", lfos);
    var env = obj();
    set (env, "attack", modulation.envelope.attackMs);
    set (env, "release", modulation.envelope.releaseMs);
    set (env, "gain", modulation.envelope.gainDb);
    set (env, "amount", modulation.envelope.amount);
    set (env, "sidechain", modulation.envelope.useSidechain);
    set (modV, "envelope", env);
    juce::Array<var> assigns;
    for (int a = 0; a < modulation.numAssignments; ++a)
    {
        const auto& m = modulation.assignments[(size_t) a];
        juce::Array<var> entry { m.source, (int) m.target, m.slot, m.param, m.depth, m.unipolar };
        if (m.target == ModTarget::SlotParam && m.effect >= 0 && m.effect < layout.numEffects())
            entry.add (juce::String (layout.effectInfo (m.effect).typeId));
        assigns.add (entry);
    }
    set (modV, "matrix", assigns);
    set (root, "modulation", modV);

    var presetV = obj();
    set (presetV, "key", presetKey);
    set (presetV, "name", presetName);
    set (root, "preset", presetV);

    var st = obj();
    set (st, "quality", (int) settings.quality);
    set (st, "resetKnobsOnLoad", settings.resetKnobsOnLoad);
    set (st, "ccRecallLock", settings.ccRecallLock);
    set (st, "routingLock", settings.routingLock);
    set (st, "tooltips", settings.tooltips);
    set (st, "softTakeover", settings.softTakeover);
    set (st, "agcEnabled", settings.agcEnabled);
    set (st, "limiterRelease", settings.limiterReleaseMs);
    set (st, "stopWithHost", settings.stopWithHost);
    set (st, "bufferBars", settings.bufferBars);
    set (st, "keyRoot", settings.keyRoot);
    set (st, "keyScale", settings.keyScale);
    set (st, "zoom", settings.zoom);
    set (root, "settings", st);
    return root;
}

void PluginState::fromVar (const var& root)
{
    const auto& layout = ParameterLayout::get();
    *this = PluginState();

    if (auto* slotArr = get (root, "slots").getArray())
        for (int i = 0; i < std::min (slotArr->size(), kNumSlots); ++i)
        {
            const var& sv = (*slotArr)[i];
            SlotState& s = slots[(size_t) i];
            s.effect = layout.effectIndex (get (sv, "effect").toString());
            s.keySync = NoteValue::fromIndex (juce::jlimit (0, NoteValue::kNumChoices - 1, (int) get (sv, "keySync", 0)));
            s.activationThreshold = unit (get (sv, "threshold", 0.0f));
            s.tailMode = enumFrom (get (sv, "tail", 0), TailMode::RingOut);
            s.presetName = get (sv, "presetName").toString();

            if (auto* macros = get (sv, "macros").getDynamicObject())
                for (const auto& prop : macros->getProperties())
                {
                    const int e = layout.effectIndex (prop.name.toString());
                    if (e < 0)
                        continue;
                    if (auto* list = prop.value.getArray())
                        for (int p = 0; p < std::min (list->size(), kMaxParamsPerEffect); ++p)
                            s.macros[(size_t) e][(size_t) p] = json::macroFromVar ((*list)[p]);
                    s.macrosInitialised[(size_t) e] = true;
                }

            const char* rhythmKeys[] = { "rhythmVolume", "rhythmFilter", "rhythmTime" };
            for (int k = 0; k < 3; ++k)
                if (sv.hasProperty (rhythmKeys[k]))
                    s.rhythmBanks[(size_t) k] = json::rhythmBankFromVar (sv[rhythmKeys[k]]);
            if (sv.hasProperty ("sliceBank"))
                s.sliceBank = json::sliceBankFromVar (sv["sliceBank"]);
        }

    const var morphV = get (root, "morph");
    if (auto* snaps = get (morphV, "snapshots").getArray())
        for (int i = 0; i < std::min (snaps->size(), kNumMorphSnapshots); ++i)
            if (auto* k = (*snaps)[i].getArray())
                for (int j = 0; j < std::min (k->size(), kNumSlots); ++j)
                    morph.snapshots[(size_t) i][(size_t) j] = unit ((*k)[j]);
    if (auto* stored = get (morphV, "stored").getArray())
    {
        for (int i = 0; i < std::min (stored->size(), kNumMorphSnapshots); ++i)
            morph.stored[(size_t) i] = (bool) (*stored)[i];
    }
    else
    {
        // Older states: a snapshot with any knob above 0 counts as stored.
        for (int i = 0; i < kNumMorphSnapshots; ++i)
            for (float v : morph.snapshots[(size_t) i])
                morph.stored[(size_t) i] = morph.stored[(size_t) i] || v > 0.0f;
    }
    if (auto* names = get (morphV, "names").getArray())
        for (int i = 0; i < std::min (names->size(), kNumMorphSnapshots); ++i)
            morphNames[(size_t) i] = (*names)[i].toString();
    morph.glide = (bool) get (morphV, "glide", true);
    morph.jumpSync = NoteValue::fromIndex (juce::jlimit (0, NoteValue::kNumChoices - 1, (int) get (morphV, "jumpSync", 0)));

    const var routingV = get (root, "routing");
    if (auto* order = get (routingV, "order").getArray())
    {
        // Every slot exactly once: skip repeats, then add what is missing.
        std::vector<int> slotsInOrder;
        auto add = [&slotsInOrder] (int s) {
            if (s >= 0 && s < kNumSlots && std::find (slotsInOrder.begin(), slotsInOrder.end(), s) == slotsInOrder.end())
                slotsInOrder.push_back (s);
        };
        for (const auto& s : *order)
            add ((int) s);
        for (int s = 0; s < kNumSlots; ++s)
            add (s);
        std::copy (slotsInOrder.begin(), slotsInOrder.end(), routing.order.begin());
    }
    if (auto* par = get (routingV, "parallel").getArray())
        for (int i = 0; i < std::min (par->size(), kNumSlots); ++i)
            routing.parallelWithPrevious[(size_t) i] = (bool) (*par)[i];

    const var modV = get (root, "modulation");
    if (auto* lfos = get (modV, "lfos").getArray())
        for (int i = 0; i < std::min (lfos->size(), kNumLfos); ++i)
            modulation.lfos[(size_t) i] = lfoFromVar ((*lfos)[i]);
    const var env = get (modV, "envelope");
    modulation.envelope.attackMs = juce::jlimit (0.1f, 200.0f, (float) get (env, "attack", 10.0f));
    modulation.envelope.releaseMs = juce::jlimit (5.0f, 2000.0f, (float) get (env, "release", 150.0f));
    modulation.envelope.gainDb = juce::jlimit (-12.0f, 24.0f, (float) get (env, "gain", 0.0f));
    modulation.envelope.amount = unit (get (env, "amount", 1.0f));
    modulation.envelope.useSidechain = (bool) get (env, "sidechain", false);
    if (auto* assigns = get (modV, "matrix").getArray())
    {
        for (const auto& m : *assigns)
        {
            const int source = (int) m[0], target = (int) m[1], slot = (int) m[2], param = (int) m[3];
            if (modulation.numAssignments >= kMaxModAssignments || source < 0 || source >= kNumModSources || target < 0
                || target > (int) ModTarget::LfoAmount || slot < 0 || slot >= kNumSlots || param < 0 || param >= kMaxParamsPerEffect)
                continue;
            // Made for the effect in the slot, unless it says otherwise.
            const auto* fields = m.getArray();
            const int effect = fields != nullptr && fields->size() > 6 ? layout.effectIndex ((*fields)[6].toString())
                                                                       : slots[(size_t) slot].effect;
            if ((ModTarget) target == ModTarget::SlotParam && fields != nullptr && fields->size() > 6 && effect < 0)
                continue; // an effect this version does not have
            modulation.assignments[(size_t) modulation.numAssignments++] = {
                source, (ModTarget) target, slot, param, juce::jlimit (-1.0f, 1.0f, (float) m[4]), (bool) m[5],
                (ModTarget) target == ModTarget::SlotParam ? effect : -1
            };
        }
    }

    presetKey = get (get (root, "preset"), "key").toString();
    presetName = get (get (root, "preset"), "name").toString();

    const var st = get (root, "settings");
    settings.quality = enumFrom (get (st, "quality", 0), QualityMode::Quality);
    settings.resetKnobsOnLoad = (bool) get (st, "resetKnobsOnLoad", true);
    settings.ccRecallLock = (bool) get (st, "ccRecallLock", false);
    settings.routingLock = (bool) get (st, "routingLock", false);
    settings.tooltips = (bool) get (st, "tooltips", true);
    settings.softTakeover = (bool) get (st, "softTakeover", false);
    settings.agcEnabled = (bool) get (st, "agcEnabled", false);
    settings.limiterReleaseMs = juce::jlimit (10.0f, 500.0f, (float) get (st, "limiterRelease", 50.0f));
    settings.stopWithHost = (bool) get (st, "stopWithHost", true);
    const int bars = (int) get (st, "bufferBars", 2);
    settings.bufferBars = bars >= 8 ? 8 : (bars >= 4 ? 4 : (bars >= 2 ? 2 : 1));
    settings.keyRoot = juce::jlimit (0, 11, (int) get (st, "keyRoot", 0));
    settings.keyScale = juce::jlimit (0, kNumScales - 1, (int) get (st, "keyScale", 1));
    settings.zoom = juce::jlimit (0.75f, 2.0f, (float) get (st, "zoom", 1.0f));
}

} // namespace mod8::plugin
