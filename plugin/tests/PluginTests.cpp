// Offline tests of the plugin layer: drives Mod8Processor like a host would.

#include "TestFramework.h"

#include "ParameterLayout.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "gui/Pages.h"
#include "RoutingEdit.h"
#include "GlobalDefaults.h"
#include "FactoryLibrary.h"

#include <optional>
#include <random>
#include <set>

using namespace mod8;
using namespace mod8::plugin;

namespace
{
// A host transport that is playing at 120 BPM.
// setenv is POSIX; Windows has _putenv_s.
static void setEnv (const char* name, const char* value)
{
#if defined(_WIN32)
    _putenv_s (name, value);
#else
    setenv (name, value, 1);
#endif
}

struct FakePlayHead final : juce::AudioPlayHead
{
    double ppq = 0.0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing);
        p.setBpm (120.0);
        p.setPpqPosition (ppq);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

struct Rig
{
    Mod8Processor proc;
    FakePlayHead head;

    Rig()
    {
        proc.setPlayHead (&head);
        proc.prepareToPlay (48000.0, 512);
    }

    int effect (const char* typeId) const { return ParameterLayout::get().effectIndex (typeId); }

    juce::RangedAudioParameter* param (const juce::String& id) const
    {
        return proc.hostParameter (ParameterLayout::get().indexOf (id));
    }

    // Processes `blocks` blocks of noise (or the given value); returns the output.
    std::vector<float> run (int blocks, float constant = -1.0f, juce::MidiBuffer* midi = nullptr, float scLevel = 0.0f)
    {
        std::vector<float> out;
        std::mt19937 rng (1);
        std::uniform_real_distribution<float> d (-0.3f, 0.3f);
        const int channels = proc.getTotalNumInputChannels() > 2 ? 4 : 2;
        juce::AudioBuffer<float> buf (channels, 512);
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float v = constant >= 0.0f ? constant : d (rng);
                buf.setSample (0, i, v);
                buf.setSample (1, i, v);
                if (channels == 4)
                {
                    buf.setSample (2, i, scLevel);
                    buf.setSample (3, i, scLevel);
                }
            }
            juce::MidiBuffer empty;
            proc.processBlock (buf, midi != nullptr && b == 0 ? *midi : empty);
            for (int i = 0; i < 512; ++i)
                out.push_back (buf.getSample (0, i));
            head.ppq += 512.0 * 120.0 / 60.0 / 48000.0;
        }
        return out;
    }

    // Processes `blocks` blocks of a signal given per sample index.
    void runSignal (int blocks, const std::function<float (int64_t)>& signal)
    {
        juce::AudioBuffer<float> buf (2, 512);
        int64_t n = 0;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i, ++n)
            {
                buf.setSample (0, i, signal (n));
                buf.setSample (1, i, signal (n));
            }
            juce::MidiBuffer empty;
            proc.processBlock (buf, empty);
            head.ppq += 512.0 * 120.0 / 60.0 / 48000.0;
        }
    }

    juce::String stateString()
    {
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        return mb.toString();
    }
};
} // namespace

TEST_CASE ("Plugin: parameter layout covers every effect parameter of every slot")
{
    const auto& layout = ParameterLayout::get();
    size_t effectParams = 0;
    for (int e = 0; e < layout.numEffects(); ++e)
        effectParams += layout.prototype (e).params().size();
    const size_t globals = 8 + 1 + 16 + 6 + 24;
    CHECK (layout.all().size() == effectParams * 8 + globals);
    std::printf ("    %zu host parameters (%zu per slot)\n", layout.all().size(), effectParams);

    std::set<juce::String> ids;
    for (const auto& p : layout.all())
        ids.insert (p.id);
    CHECK (ids.size() == layout.all().size()); // all unique

    const int filter = layout.effectIndex ("mod8.filter");
    const auto& cutoff = layout.all()[(size_t) layout.effectParamIndex (2, filter, 1)];
    CHECK (cutoff.id == "s3_filter_cutoff");
    CHECK (cutoff.name == "S3 Filter Cutoff");

    Rig rig;
    CHECK (rig.proc.getParameters().size() == (int) layout.all().size());
    // Host text uses the effect's own formatting.
    CHECK (rig.param ("s1_filter_type")->getCurrentValueAsText() == "LP 12");
}

TEST_CASE ("Plugin: a knob drives the slot, knob at 0 is transparent")
{
    Rig rig;
    rig.proc.setEffect (0, rig.effect ("mod8.filter"));
    const auto dry = rig.run (40);
    {
        Rig ref; // same noise through an untouched processor
        const auto in = ref.run (40);
        double diff = 0.0;
        for (size_t i = 0; i < in.size(); ++i)
            diff = std::max (diff, (double) std::abs (in[i] - dry[i]));
        CHECK (diff < 1e-6); // knob 0: bypassed
    }
    rig.param ("knob1")->setValueNotifyingHost (1.0f); // macro closes the low-pass
    const auto wet = rig.run (40);
    double hf = 0.0, hfDry = 0.0;
    for (size_t i = 10000; i < wet.size(); ++i)
    {
        hf += std::abs (wet[i] - wet[i - 1]);
        hfDry += std::abs (dry[i] - dry[i - 1]);
    }
    CHECK (hf < 0.2 * hfDry);
}

TEST_CASE ("Plugin: session state round-trips exactly")
{
    Rig a;
    a.proc.setEffect (0, a.effect ("mod8.stutter.q"));
    a.proc.setEffect (3, a.effect ("mod8.reverb"));
    a.proc.setEffect (7, a.effect ("mod8.rhythm.time"));
    a.param ("s4_reverb_decay")->setValueNotifyingHost (0.8f);
    a.param ("knob2")->setValueNotifyingHost (0.4f);
    a.param ("lfo3_rateHz")->setValueNotifyingHost (0.7f);
    a.proc.modifyState ("edit", [] (PluginState& s) {
        s.modulation.lfos[2].wave = LfoWave::SmoothRandom;
        s.modulation.assignments[0] = { 2, ModTarget::SlotParam, 3, 1, 0.5f, true };
        s.modulation.numAssignments = 1;
        s.morph.snapshots[3][5] = 0.75f;
        s.routing.parallelWithPrevious[4] = true;
        s.settings.keyRoot = 7;
        s.slots[0].keySync = NoteValue { NoteBase::N1_8, NoteModifier::Triplet };
        s.currentMacros (3)[2].amount = -0.6f;
        s.currentMacros (3)[2].curve.type = CurveType::Steps;
    });
    auto bank = std::make_shared<fx::RhythmBank> (*fx::makeFactoryBank (fx::RhythmType::Time));
    bank->orderLength = 5;
    a.proc.setRhythmBank (7, 2, bank);
    a.proc.setMidiMapping (20, ParameterLayout::get().indexOf ("s4_reverb_size"));

    const auto saved = a.stateString();
    Rig b;
    juce::MemoryBlock mb (saved.toRawUTF8(), saved.getNumBytesAsUTF8());
    b.proc.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (b.stateString() == saved);
    CHECK (b.proc.getState().slots[3].effect == b.effect ("mod8.reverb"));
    CHECK (b.proc.getMidiMapping (20) == ParameterLayout::get().indexOf ("s4_reverb_size"));
    CHECK (b.proc.getState().slots[7].rhythmBanks[2]->orderLength == 5);
    CHECK_NEAR (b.param ("knob2")->getValue(), 0.4, 1e-6); // a session keeps the knobs
}

TEST_CASE ("Plugin: global presets reset knobs, keep preferences, CC Recall Lock")
{
    Rig a;
    a.proc.setEffect (1, a.effect ("mod8.comb"));
    a.param ("knob2")->setValueNotifyingHost (0.9f);
    a.proc.setMidiMapping (30, ParameterLayout::get().indexOf ("morph"));
    const auto preset = a.proc.createGlobalPreset();

    Rig b;
    b.proc.setQualityMode (QualityMode::Quality);
    b.proc.setMidiMapping (40, ParameterLayout::get().indexOf ("mix"));
    b.proc.modifyState ("lock", [] (PluginState& s) { s.settings.ccRecallLock = true; });
    b.proc.loadGlobalPreset (preset);
    CHECK (b.proc.getState().slots[1].effect == b.effect ("mod8.comb"));
    CHECK (b.param ("knob2")->getValue() == 0.0f);                  // knobs reset to 0
    CHECK (b.proc.getState().settings.quality == QualityMode::Quality); // preference kept
    CHECK (b.proc.getMidiMapping (40) >= 0);                          // lock: mapping kept
    CHECK (b.proc.getMidiMapping (30) < 0);

    Rig c;
    c.proc.loadGlobalPreset (preset); // no lock: the preset's mapping comes along
    CHECK (c.proc.getMidiMapping (30) == ParameterLayout::get().indexOf ("morph"));
}

TEST_CASE ("Plugin: effect presets move between slots")
{
    Rig r;
    r.proc.setEffect (0, r.effect ("mod8.delay.pattern"));
    r.param ("s1_delay-pattern_pattern")->setValueNotifyingHost (r.param ("s1_delay-pattern_pattern")->convertTo0to1 (7.0f));
    r.proc.modifyState ("macro", [] (PluginState& s) { s.currentMacros (0)[4].amount = 0.25f; });
    const auto preset = r.proc.createEffectPreset (0);
    r.proc.loadEffectPreset (5, preset);
    CHECK (r.proc.getState().slots[5].effect == r.effect ("mod8.delay.pattern"));
    CHECK_NEAR (r.param ("s6_delay-pattern_pattern")->convertFrom0to1 (r.param ("s6_delay-pattern_pattern")->getValue()), 7.0, 1e-4);
    CHECK_NEAR (r.proc.getState().slots[5].macros[(size_t) r.effect ("mod8.delay.pattern")][4].amount, 0.25, 1e-6);
}

TEST_CASE ("Plugin: undo / redo of effect swaps and parameter drags")
{
    Rig r;
    r.proc.setEffect (2, r.effect ("mod8.phaser"));
    r.proc.setEffect (2, r.effect ("mod8.flanger"));
    CHECK (r.proc.undo());
    CHECK (r.proc.getState().slots[2].effect == r.effect ("mod8.phaser"));
    CHECK (r.proc.redo());
    CHECK (r.proc.getState().slots[2].effect == r.effect ("mod8.flanger"));

    auto* p = r.param ("s3_flanger_depth");
    p->beginChangeGesture(); // a GUI drag
    p->setValueNotifyingHost (0.9f);
    p->setValueNotifyingHost (0.95f);
    p->endChangeGesture();
    CHECK (r.proc.undo());
    CHECK_NEAR (p->getValue(), 0.5, 1e-6); // back to the default, in one step
    CHECK (r.proc.undo());
    CHECK (r.proc.getState().slots[2].effect == r.effect ("mod8.phaser"));
    r.run (4); // the audio thread follows
    CHECK (std::string (r.proc.getEngine().getSlot (2).getEffect()->typeId()) == "mod8.phaser");
}

TEST_CASE ("Plugin: random - parameters only by default, effect types with the modifier")
{
    Rig r;
    r.proc.setEffect (0, r.effect ("mod8.filter"));
    const auto before = r.proc.getState().slots[0].effect;
    auto* cutoff = r.param ("s1_filter_cutoff");
    const float c0 = cutoff->getValue();

    r.proc.randomizeSlot (0, true, false); // subtle
    CHECK (r.proc.getState().slots[0].effect == before);
    CHECK (std::abs (cutoff->getValue() - c0) <= 0.12f + 1e-6f);

    r.proc.randomizeAll (false, false);
    CHECK (r.proc.getState().slots[0].effect == before);
    CHECK (r.proc.getState().slots[1].effect == -1); // empty slots stay empty

    std::set<int> types;
    for (int k = 0; k < 10; ++k)
    {
        r.proc.randomizeAll (false, true); // modifier: effect types too
        for (int s = 0; s < kNumSlots; ++s)
            types.insert (r.proc.getState().slots[(size_t) s].effect);
    }
    CHECK (types.size() > 10);
    CHECK (r.proc.undo()); // one undo step per random click
}

TEST_CASE ("Plugin: MIDI CC 1-8 drive the knobs, MIDI Learn maps any parameter")
{
    Rig r;
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::controllerEvent (1, 3, 127), 0); // CC3 -> knob 3
    r.run (1, -1.0f, &midi);
    CHECK_NEAR (r.param ("knob3")->getValue(), 1.0, 1e-6);

    const int target = ParameterLayout::get().indexOf ("s2_reverb_size");
    r.proc.startMidiLearn (target);
    CHECK (r.proc.isLearning());
    juce::MidiBuffer learn;
    learn.addEvent (juce::MidiMessage::controllerEvent (1, 74, 64), 0);
    r.run (1, -1.0f, &learn);
    CHECK (! r.proc.isLearning());
    CHECK (r.proc.getMidiMapping (74) == target);
    CHECK_NEAR (r.param ("s2_reverb_size")->getValue(), 64.0 / 127.0, 1e-6);
}

TEST_CASE ("Plugin: sidechain feeds the envelope follower")
{
    Rig r;
    auto layouts = r.proc.getBusesLayout();
    layouts.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
    CHECK (r.proc.setBusesLayout (layouts));
    r.proc.prepareToPlay (48000.0, 512);
    r.proc.modifyState ("sc", [] (PluginState& s) { s.modulation.envelope.useSidechain = true; });

    r.run (40, 0.0f, nullptr, 0.0f); // silent main input, silent sidechain
    CHECK (r.proc.getEngine().getModulation().sourceValue (kEnvelopeSource) < -0.99f);
    r.run (40, 0.0f, nullptr, 0.5f); // silent main input, loud sidechain
    CHECK (r.proc.getEngine().getModulation().sourceValue (kEnvelopeSource) > -0.1f);
}

TEST_CASE ("Plugin: Quality mode reports its latency to the host")
{
    Rig r;
    CHECK (r.proc.getLatencySamples() == 0);
    r.proc.setQualityMode (QualityMode::Quality);
    CHECK (r.proc.getLatencySamples() == 328);
    r.proc.setQualityMode (QualityMode::Live);
    CHECK (r.proc.getLatencySamples() == 0);
}

// --- GUI interaction (round 15): pattern editors, dropdowns, ring drags ---

template <typename T>
static std::vector<T*> findAll (juce::Component& root)
{
    std::vector<T*> found;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
        if (auto* t = dynamic_cast<T*> (&c))
            found.push_back (t);
        for (auto* child : c.getChildren())
            walk (*child);
    };
    walk (root);
    return found;
}

static bool visibleIn (const juce::Component& c, const juce::Component& root)
{
    for (auto* p = &c; p != nullptr && p != &root; p = p->getParentComponent())
        if (! p->isVisible())
            return false;
    return true;
}

static juce::MouseEvent mouseAt (juce::Component& c, juce::Point<int> p, juce::ModifierKeys mods,
                                 std::optional<juce::Point<int>> pressedAt = std::nullopt)
{
    const auto now = juce::Time::getCurrentTime();
    const auto down = pressedAt.value_or (p);
    return { juce::Desktop::getInstance().getMainMouseSource(), p.toFloat(), mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
             &c, &c, now, down.toFloat(), now, 1, pressedAt.has_value() };
}

TEST_CASE ("Plugin GUI: pattern editors, dropdowns and ring drags edit the state")
{
    Rig r;
    r.proc.setEffect (0, r.effect ("mod8.rhythm.volume"));
    r.proc.setEffect (1, r.effect ("mod8.tonaldelay"));
    r.proc.setEffect (2, r.effect ("mod8.slicearranger"));
    r.proc.setEffect (3, r.effect ("mod8.filter"));
    r.proc.modifyState ("map", [] (PluginState& st) {
        st.modulation.assignments[0] = { 0, ModTarget::SlotParam, 3, 1, 0.2f, true }; // LFO 1 -> S4 cutoff
        st.modulation.numAssignments = 1;
    });
    setEnv ("MOD8_NO_OPENGL", "1");
    std::unique_ptr<juce::AudioProcessorEditor> base (r.proc.createEditor());
    auto* editor = dynamic_cast<Mod8Editor*> (base.get());
    CHECK (editor != nullptr);

    // Rhythm: drawing at the bottom of step 1 sets it to ~0, right-click resets it to 1.
    editor->openEdit (0);
    auto rhythm = findAll<gui::RhythmEditor> (*editor);
    CHECK (rhythm.size() == 1 && rhythm[0]->isVisible());
    auto& re = *rhythm[0];
    const juce::Point<int> step1 { 20, re.getHeight() - 28 };
    re.mouseDown (mouseAt (re, step1, {}));
    re.mouseUp (mouseAt (re, step1, {}));
    const auto& banks = r.proc.getState().slots[0].rhythmBanks;
    CHECK (banks[0] != nullptr);
    CHECK (banks[0]->patterns[0].values[0] < 0.15f);
    CHECK (banks[0]->patterns[0].values[1] == 1.0f); // its neighbour is untouched
    re.mouseDown (mouseAt (re, step1, juce::ModifierKeys::rightButtonModifier));
    re.mouseUp (mouseAt (re, step1, juce::ModifierKeys::rightButtonModifier));
    CHECK (r.proc.getState().slots[0].rhythmBanks[0]->patterns[0].values[0] == 1.0f);
    r.proc.undo(); // undo goes back one stroke
    CHECK (r.proc.getState().slots[0].rhythmBanks[0]->patterns[0].values[0] < 0.15f);

    // Dropdowns follow and set choice parameters, also with a non-zero minimum (Octave 1..5).
    editor->openEdit (1);
    bool sawOctave = false;
    for (auto* choice : findAll<gui::ParamChoice> (*editor))
    {
        auto* combo = dynamic_cast<juce::ComboBox*> (choice->getChildComponent (0));
        if (combo == nullptr || ! visibleIn (*choice, *editor) || combo->getNumItems() != 5 || combo->getItemText (0) != "1")
            continue;
        sawOctave = true;
        auto* p = r.param ("s2_tonaldelay_octave");
        CHECK (combo->getSelectedId() == 3); // default octave 3
        combo->setSelectedId (5, juce::sendNotificationSync);
        CHECK_NEAR (p->convertFrom0to1 (p->getValue()), 5.0, 1e-4);
        p->setValueNotifyingHost (p->convertTo0to1 (2.0f));
        CHECK (combo->getSelectedId() == 2);
    }
    CHECK (sawOctave);

    // Ring drag: dragging the LFO ring's handle on Cutoff sets the mapping depth.
    editor->openEdit (3);
    bool dragged = false;
    for (auto* knob : findAll<gui::ParamKnob> (*editor))
    {
        if (! visibleIn (*knob, *editor) || ! knob->onRingDrag)
            continue;
        const auto& rings = knob->getRings();
        for (int i = 0; i < (int) rings.size(); ++i)
            if (rings[(size_t) i].colour == gui::theme::lfoColour (0))
            {
                const float base = r.param ("s4_filter_cutoff")->getValue();
                const float to = base > 0.5f ? base - 0.35f : base + 0.35f;
                knob->onRingDragStart (i);
                knob->onRingDrag (i, to);
                knob->onRingDragEnd (i);
                CHECK_NEAR (r.proc.getState().modulation.assignments[0].depth, to - base, 1e-4);
                dragged = true;
            }
    }
    CHECK (dragged);

    // Slice: shift-click cycles Fill none -> A -> B -> none on that cell.
    editor->openEdit (2);
    auto slices = findAll<gui::SliceEditor> (*editor);
    CHECK (slices.size() == 1 && slices[0]->isVisible());
    auto& se = *slices[0];
    const auto factory = fx::makeFactorySliceBank();
    int cell = 0;
    while (((factory->patterns[0].fillA | factory->patterns[0].fillB) >> cell) & 1)
        ++cell; // a cell with no fill
    const juce::Point<int> at { 12 + (se.getWidth() - 24) / 16 * cell + 10, se.getHeight() / 2 };
    se.mouseDown (mouseAt (se, at, juce::ModifierKeys::shiftModifier));
    const auto* bank = r.proc.getState().slots[2].sliceBank.get();
    CHECK (bank != nullptr && ((bank->patterns[0].fillA >> cell) & 1) && ! ((bank->patterns[0].fillB >> cell) & 1));
    se.mouseDown (mouseAt (se, at, juce::ModifierKeys::shiftModifier));
    bank = r.proc.getState().slots[2].sliceBank.get();
    CHECK (! ((bank->patterns[0].fillA >> cell) & 1) && ((bank->patterns[0].fillB >> cell) & 1));
}

TEST_CASE ("Plugin GUI: Edit page mappings, ring flip, pattern resets and bank presets")
{
    Rig r;
    r.proc.setEffect (0, r.effect ("mod8.rhythm.volume"));
    r.proc.setEffect (2, r.effect ("mod8.slicearranger"));
    r.proc.setEffect (3, r.effect ("mod8.filter"));
    r.proc.modifyState ("map", [] (PluginState& st) {
        st.modulation.assignments[0] = { 0, ModTarget::SlotParam, 3, 1, 0.1f, true }; // LFO 1 -> S4 cutoff, unipolar
        st.modulation.numAssignments = 1;
    });
    setEnv ("MOD8_NO_OPENGL", "1");
    std::unique_ptr<juce::AudioProcessorEditor> base (r.proc.createEditor());
    auto* editor = dynamic_cast<Mod8Editor*> (base.get());
    CHECK (editor != nullptr);
    editor->openEdit (3);

    // Ring flip: dragging the unipolar LFO ring's handle below the knob's value makes the depth negative.
    auto* cutoff = r.param ("s4_filter_cutoff");
    cutoff->setValueNotifyingHost (0.5f);
    editor->openEdit (3);
    bool flipped = false;
    for (auto* knob : findAll<gui::ParamKnob> (*editor))
    {
        if (! visibleIn (*knob, *editor) || ! knob->onRingDrag)
            continue;
        const auto& rings = knob->getRings();
        for (int i = 0; i < (int) rings.size(); ++i)
            if (rings[(size_t) i].colour == gui::theme::lfoColour (0))
            {
                knob->onRingDragStart (i);
                knob->onRingDrag (i, 0.3f);
                knob->onRingDragEnd (i);
                CHECK_NEAR (r.proc.getState().modulation.assignments[0].depth, -0.2f, 1e-4);
                CHECK (r.proc.getState().modulation.assignments[0].unipolar);
                flipped = true;
            }
    }
    CHECK (flipped);

    // The mappings list: LFO rows switch unipolar / bipolar, main-knob rows choose a curve.
    auto lists = findAll<gui::MappingList> (*editor);
    CHECK (lists.size() == 1);
    editor->openEdit (3); // rebuild the rows from the state
    bool toggled = false;
    for (auto* b : findAll<juce::TextButton> (*lists[0]))
        if (b->getButtonText() == "Unipolar")
        {
            b->onClick();
            toggled = true;
        }
    CHECK (toggled);
    CHECK (! r.proc.getState().modulation.assignments[0].unipolar);
    CHECK_NEAR (r.proc.getState().modulation.assignments[0].depth, -0.2f, 1e-4); // depth kept

    const auto entries = gui::Mappings::forSlot (r.proc, 3);
    int macroRow = -1;
    for (size_t i = 0; i < entries.size() && macroRow < 0; ++i)
        if (entries[i].kind == gui::Mappings::Entry::Kind::Macro)
            macroRow = (int) i;
    CHECK (macroRow >= 0);
    auto combos = findAll<juce::ComboBox> (*lists[0]);
    CHECK (! combos.empty());
    if (macroRow >= 0 && ! combos.empty())
    {
        CHECK (combos[0]->getSelectedId() == 1 + (int) entries[(size_t) macroRow].curve.type - (int) CurveType::Linear);
        combos[0]->setSelectedId (5, juce::sendNotificationSync); // Steps
        bool found = false;
        for (const auto& e : gui::Mappings::forSlot (r.proc, 3))
            if (e.kind == gui::Mappings::Entry::Kind::Macro && e.param == entries[(size_t) macroRow].param)
            {
                CHECK (e.curve.type == CurveType::Steps);
                found = true;
            }
        CHECK (found);
    }

    // Rhythm: double-clicking the Pattern knob restores the factory knob order (36 patterns).
    {
        auto bank = std::make_shared<fx::RhythmBank> (*fx::makeFactoryBank (fx::RhythmType::Volume));
        bank->order[0] = 7;
        bank->orderLength = 3;
        r.proc.setRhythmBank (0, 0, bank);
    }
    editor->openEdit (0);
    bool reset = false;
    for (auto* knob : findAll<gui::ParamKnob> (*editor))
        if (visibleIn (*knob, *editor) && knob->getTooltip().startsWith ("Pattern (through"))
        {
            knob->mouseDoubleClick (mouseAt (*knob, knob->getLocalBounds().getCentre(), {}));
            reset = true;
        }
    CHECK (reset);
    const auto* order = r.proc.getState().slots[0].rhythmBanks[0].get();
    CHECK (order != nullptr && order->orderLength == 36 && order->order[0] == 0 && order->order[35] == 35);

    // Rhythm bank presets round-trip and refuse another rhythm type.
    {
        auto bank = std::make_shared<fx::RhythmBank> (*order);
        bank->patterns[4].values[2] = 0.25f;
        r.proc.setRhythmBank (0, 0, bank);
        const auto preset = r.proc.createRhythmBankPreset (0, 0);
        r.proc.setRhythmBank (0, 0, fx::makeFactoryBank (fx::RhythmType::Volume));
        CHECK (! r.proc.loadRhythmBankPreset (0, 1, preset)); // a Volume bank is not a Filter bank
        CHECK (r.proc.loadRhythmBankPreset (0, 0, preset));
        CHECK (r.proc.getState().slots[0].rhythmBanks[0]->patterns[4].values[2] == 0.25f);
    }

    // Slice: double-clicking the Pattern knob puts the current pattern back to factory.
    {
        auto bank = std::make_shared<fx::SliceBank> (*fx::makeFactorySliceBank());
        bank->patterns[0].source[3] = 9;
        r.proc.setSliceBank (2, bank);
        const auto preset = r.proc.createSliceBankPreset (2);
        CHECK (r.proc.loadSliceBankPreset (2, preset));
        CHECK (r.proc.getState().slots[2].sliceBank->patterns[0].source[3] == 9);
    }
    editor->openEdit (2);
    reset = false;
    for (auto* knob : findAll<gui::ParamKnob> (*editor))
        if (visibleIn (*knob, *editor) && knob->getTooltip().startsWith ("Pattern. Double-click"))
        {
            knob->mouseDoubleClick (mouseAt (*knob, knob->getLocalBounds().getCentre(), {}));
            reset = true;
        }
    CHECK (reset);
    CHECK (r.proc.getState().slots[2].sliceBank->patterns[0].source[3] == fx::makeFactorySliceBank()->patterns[0].source[3]);
}

// --- Routing (round 18) ---

TEST_CASE ("Routing edits: move, join, parallel switch and templates")
{
    namespace rt = plugin::routing;
    auto orderOf = [] (const RoutingSettings& r) {
        juce::String o;
        for (int p = 0; p < kNumSlots; ++p)
            o << (r.order[(size_t) p] + 1) << (p + 1 < kNumSlots && r.parallelWithPrevious[(size_t) r.order[(size_t) p + 1]] ? "|" : " ");
        return o.trim();
    };

    RoutingSettings r;
    rt::move (r, 0, 3); // slot 1 to before row 3
    CHECK (orderOf (r) == "2 3 1 4 5 6 7 8");
    rt::move (r, 2, 2); // no-op
    CHECK (orderOf (r) == "2 3 1 4 5 6 7 8");

    // Join: slot 8 dropped onto slot 3 runs in parallel with it, right after it.
    rt::join (r, 7, 1);
    CHECK (orderOf (r) == "2 3|8 1 4 5 6 7");
    int step = 0, member = 0;
    rt::stepOf (r, 2, step, member);
    CHECK (step == 1 && member == 1);
    CHECK (rt::inParallelGroup (r, 1) && rt::inParallelGroup (r, 2) && ! rt::inParallelGroup (r, 3));

    // Dropped inside a group, a row joins it; the group's leader leaving hands the lead on.
    rt::move (r, 4, 2); // slot 4 into the gap between 3 and 8
    CHECK (orderOf (r) == "2 3|4|8 1 5 6 7");
    rt::move (r, 1, 8); // slot 3 (the leader) to the end
    CHECK (orderOf (r) == "2 4|8 1 5 6 7 3");
    CHECK (! r.parallelWithPrevious[3]); // slot 4 leads now

    // The first row never runs "in parallel with the previous".
    rt::join (r, 0, 1);
    CHECK (orderOf (r) == "4|2|8 1 5 6 7 3");
    CHECK (! r.parallelWithPrevious[(size_t) r.order[0]]);
    rt::setParallel (r, 0, true);
    CHECK (! r.parallelWithPrevious[(size_t) r.order[0]]);
    rt::setParallel (r, 4, true);
    CHECK (orderOf (r) == "4|2|8 1|5 6 7 3");

    CHECK (orderOf (rt::makeTemplate (0)) == "1 2 3 4 5 6 7 8");
    CHECK (orderOf (rt::makeTemplate (1)) == "1|2|3|4 5|6|7|8");
    CHECK (orderOf (rt::makeTemplate (2)) == "1|2 3|4 5|6 7|8");
    CHECK (orderOf (rt::makeTemplate (3)) == "1|2|3|4|5|6|7|8");
    CHECK (orderOf (rt::makeTemplate (4)) == "1 2 3 4 5|6|7|8");
}

TEST_CASE ("Plugin: routing lock keeps the routing when a preset loads; solo is not saved")
{
    Rig r;
    r.proc.modifyState ("routing", [] (PluginState& st) { st.routing = plugin::routing::makeTemplate (2); });
    const auto preset = r.proc.createGlobalPreset();
    r.proc.modifyState ("routing", [] (PluginState& st) { st.routing = plugin::routing::makeTemplate (3); });

    r.proc.modifyState ("lock", [] (PluginState& st) { st.settings.routingLock = true; });
    r.proc.loadGlobalPreset (preset);
    CHECK (r.proc.getState().routing == plugin::routing::makeTemplate (3)); // kept
    CHECK (r.proc.getState().settings.routingLock);                          // a preference, not part of the preset

    r.proc.modifyState ("lock", [] (PluginState& st) { st.settings.routingLock = false; });
    r.proc.loadGlobalPreset (preset);
    CHECK (r.proc.getState().routing == plugin::routing::makeTemplate (2)); // loaded

    r.proc.setSolo (3, true);
    CHECK (r.proc.anySolo() && r.proc.isSolo (3));
    juce::MemoryBlock saved;
    r.proc.getStateInformation (saved);
    Rig other;
    other.proc.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (! other.proc.anySolo());
    r.proc.clearSolo();
    CHECK (! r.proc.anySolo());
}

TEST_CASE ("Plugin GUI: Routing page drag joins a group, switches and solo")
{
    Rig r;
    r.proc.setEffect (0, r.effect ("mod8.filter"));
    r.proc.setEffect (2, r.effect ("mod8.reverb"));
    setEnv ("MOD8_NO_OPENGL", "1");
    std::unique_ptr<juce::AudioProcessorEditor> base (r.proc.createEditor());
    auto* editor = dynamic_cast<Mod8Editor*> (base.get());
    CHECK (editor != nullptr);
    editor->showPage (2);
    auto pages = findAll<gui::RoutingPage> (*editor);
    CHECK (pages.size() == 1);
    auto& page = *pages[0];

    // Drag row 3 (slot 3) onto the right half of row 1: slot 3 runs in parallel with slot 1.
    const auto from = page.rowBounds (2), onto = page.rowBounds (0);
    const juce::Point<int> start { from.getX() + 30, from.getCentreY() };
    const juce::Point<int> end { onto.getRight() - 200, onto.getCentreY() };
    int gap = -1, join = -1;
    page.dropTargetAt (2, end, gap, join);
    CHECK (join == 0 && gap == -1);
    page.mouseDown (mouseAt (page, start, {}));
    page.mouseDrag (mouseAt (page, end, {}, start));
    page.mouseUp (mouseAt (page, end, {}, start));
    const auto& routing = r.proc.getState().routing;
    CHECK (routing.order[0] == 0 && routing.order[1] == 2 && routing.order[2] == 1);
    CHECK (routing.parallelWithPrevious[2] && ! routing.parallelWithPrevious[1]);
    r.proc.undo(); // one undo step
    CHECK (r.proc.getState().routing == RoutingSettings {});

    // Left half of a row = a gap: row 1 dragged below row 4.
    page.dropTargetAt (0, { onto.getX() + 40, page.rowBounds (3).getBottom() + 2 }, gap, join);
    CHECK (gap == 4 && join == -1);

    // Parallel switch and solo buttons.
    editor->showPage (2);
    page.rebuild();
    bool switched = false, soloed = false;
    for (auto* b : findAll<juce::TextButton> (page))
    {
        if (b->getButtonText() == "Parallel" && b->isEnabled() && ! switched)
        {
            b->setToggleState (true, juce::dontSendNotification);
            b->onClick(); // the row at position 1 (slot 2)
            switched = true;
        }
        if (b->getButtonText() == "Solo" && ! soloed)
        {
            b->setToggleState (true, juce::dontSendNotification);
            b->onClick(); // slot 1
            soloed = true;
        }
    }
    CHECK (switched && soloed);
    CHECK (r.proc.getState().routing.parallelWithPrevious[1]);
    CHECK (r.proc.isSolo (0));
    r.proc.clearSolo();
}

// --- Morph (round 19) ---

TEST_CASE ("Plugin GUI: Morph cards store, edit by dragging, copy/paste/clear, recall")
{
    Rig r;
    setEnv ("MOD8_NO_OPENGL", "1");
    std::unique_ptr<juce::AudioProcessorEditor> base (r.proc.createEditor());
    auto* editor = dynamic_cast<Mod8Editor*> (base.get());
    CHECK (editor != nullptr);
    editor->showPage (3);
    auto pages = findAll<gui::MorphPage> (*editor);
    CHECK (pages.size() == 1);
    auto& page = *pages[0];
    const auto& m = r.proc.getState().morph;

    // Dragging the bars of empty snapshot 5 stores it: slot 3 near the top, slot 1 at the bottom.
    const auto bars = page.barsArea (4);
    const int bw = bars.getWidth() / kNumSlots;
    const juce::Point<int> top3 { bars.getX() + bw * 2 + bw / 2, bars.getY() + 1 };
    const juce::Point<int> bottom1 { bars.getX() + bw / 2, bars.getBottom() };
    page.mouseDown (mouseAt (page, top3, {}));
    page.mouseDrag (mouseAt (page, bottom1, {}, top3));
    page.mouseUp (mouseAt (page, bottom1, {}, top3));
    CHECK (m.stored[4]);
    CHECK (m.snapshots[4][2] > 0.9f);
    CHECK (m.snapshots[4][0] < 0.05f);
    r.proc.undo(); // one stroke = one undo step
    CHECK (! r.proc.getState().morph.stored[4]);
    r.proc.redo();

    // Copy 5 -> paste into 12; clear 5.
    page.copySnapshot (4);
    page.pasteSnapshot (11);
    CHECK (m.stored[11] && m.snapshots[11] == m.snapshots[4]);
    page.clearSnapshot (4);
    CHECK (! m.stored[4]);
    page.randomFill (8, false);
    CHECK (m.stored[8]);

    // Stored now: 9 and 12. Recall puts the fader on them (empty ones skipped).
    CHECK_NEAR (Morph::faderFor (8, m), 0.0, 1e-6);
    CHECK_NEAR (Morph::faderFor (11, m), 1.0, 1e-6);
    CHECK (Morph::faderFor (4, m) < 0.0f);

    // Names and the jump grid survive a save / load.
    r.proc.modifyState ("name", [] (PluginState& st) {
        st.morphNames[8] = "Drop";
        st.morph.glide = false;
        st.morph.jumpSync = NoteValue { NoteBase::Bar1, NoteModifier::Straight };
    });
    juce::MemoryBlock saved;
    r.proc.getStateInformation (saved);
    Rig other;
    other.proc.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (other.proc.getState().morphNames[8] == "Drop");
    CHECK (other.proc.getState().morph.stored[8] && ! other.proc.getState().morph.stored[4]);
    CHECK (other.proc.getState().morph.jumpSync.base == NoteBase::Bar1 && ! other.proc.getState().morph.glide);
}

// --- Settings (round 19) ---

TEST_CASE ("Plugin: global defaults remember changed preferences for new instances, not project loads")
{
    using plugin::GlobalDefaults;
    GlobalDefaults::file().deleteFile();
    juce::MemoryBlock projectWithQuality;
    {
        Rig r;
        r.proc.modifyState ("q", [] (PluginState& st) { st.settings.quality = QualityMode::Quality; });
        r.proc.getStateInformation (projectWithQuality);
        r.proc.modifyState ("q", [] (PluginState& st) {
            st.settings.quality = QualityMode::Live;
            st.settings.tooltips = false;
            st.settings.softTakeover = true;
        });
        r.proc.setZoomPreference (1.5f);
        CHECK (! GlobalDefaults::file().existsAsFile()); // written on the timer, not at once
        r.proc.savePreferencesIfChanged();
        CHECK (GlobalDefaults::file().existsAsFile());
    }
    {
        Rig fresh; // starts from the remembered preferences
        const auto& st = fresh.proc.getState().settings;
        CHECK (! st.tooltips && st.softTakeover);
        CHECK_NEAR (st.zoom, 1.5, 1e-6);
        CHECK (st.quality == QualityMode::Live);
        // Loading a project recalls its own settings but does not change the defaults.
        fresh.proc.setStateInformation (projectWithQuality.getData(), (int) projectWithQuality.getSize());
        CHECK (fresh.proc.getState().settings.quality == QualityMode::Quality);
        fresh.proc.savePreferencesIfChanged();
    }
    {
        Rig again;
        CHECK (again.proc.getState().settings.quality == QualityMode::Live);
    }

    // Preset folder and OpenGL live only in the defaults file.
    const auto custom = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mod8-test-presets");
    GlobalDefaults::setPresetRoot (custom);
    CHECK (Mod8Processor::presetFolder ("Effect") == custom.getChildFile ("Effect"));
    GlobalDefaults::setPresetRoot ({});
    CHECK (GlobalDefaults::presetRoot() == GlobalDefaults::defaultPresetRoot());
    CHECK (GlobalDefaults::useOpenGL());
    GlobalDefaults::setUseOpenGL (false);
    CHECK (! GlobalDefaults::useOpenGL());
    GlobalDefaults::file().deleteFile();
    custom.deleteRecursively();
}

TEST_CASE ("Plugin: MIDI soft takeover waits until the controller reaches the value")
{
    plugin::GlobalDefaults::file().deleteFile();
    Rig r;
    const int target = ParameterLayout::get().indexOf (ParameterLayout::knobId (0));
    r.proc.setMidiMapping (20, target);
    auto* knob = r.param (ParameterLayout::knobId (0));
    knob->setValueNotifyingHost (0.5f);
    auto send = [&r] (int value) {
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 20, value), 0);
        r.run (1, 0.0f, &midi);
    };

    send (10); // off: jumps
    CHECK_NEAR (knob->getValue(), 10.0 / 127.0, 1e-4);

    knob->setValueNotifyingHost (0.5f);
    r.proc.modifyState ("soft", [] (PluginState& st) { st.settings.softTakeover = true; });
    send (20);
    CHECK_NEAR (knob->getValue(), 0.5, 1e-4); // below the value: ignored
    send (40);
    CHECK_NEAR (knob->getValue(), 0.5, 1e-4);
    send (70); // passes 0.5 (63.5): takes over
    CHECK_NEAR (knob->getValue(), 70.0 / 127.0, 1e-4);
    send (30); // caught: follows
    CHECK_NEAR (knob->getValue(), 30.0 / 127.0, 1e-4);

    knob->setValueNotifyingHost (0.9f); // moved elsewhere (automation / mouse)
    send (35);
    CHECK_NEAR (knob->getValue(), 0.9, 1e-4); // lost it again
    send (120);
    CHECK_NEAR (knob->getValue(), 120.0 / 127.0, 1e-4);
    plugin::GlobalDefaults::file().deleteFile();
}

// Renders every GUI page of a demo session to PNG files (for review).
static int renderSnapshots (const juce::File& dir)
{
    Rig rig;
    const auto& layout = ParameterLayout::get();
    const char* fx[] = { "mod8.stutter.q", "mod8.filter", "mod8.delay.pattern", "mod8.reverb",
                         "mod8.rhythm.volume", "mod8.tapestop", "mod8.flanger", "mod8.slicearranger" };
    const float knobs[] = { 0.62f, 0.35f, 0.0f, 0.8f, 0.5f, 0.0f, 0.25f, 0.0f };
    for (int s = 0; s < kNumSlots; ++s)
    {
        rig.proc.setEffect (s, layout.effectIndex (fx[s]));
        rig.param (ParameterLayout::knobId (s))->setValueNotifyingHost (knobs[s]);
    }
    rig.proc.modifyState ("demo", [] (PluginState& st) {
        st.modulation.lfos[1].wave = LfoWave::Triangle;
        st.modulation.lfos[2].wave = LfoWave::SawUp;
        st.modulation.lfos[3].wave = LfoWave::Square;
        st.modulation.lfos[4].wave = LfoWave::SampleHold;
        st.modulation.assignments[0] = { 1, ModTarget::SlotParam, 0, 2, 0.25f, false };  // LFO 2 -> S1 Rate Fast
        st.modulation.assignments[1] = { kEnvelopeSource, ModTarget::SlotParam, 0, 8, -0.4f, true }; // Env -> S1 Gate
        st.modulation.assignments[2] = { 0, ModTarget::Knob, 1, 0, 0.25f, true };          // LFO 1 -> S2 knob
        st.modulation.numAssignments = 3;
        // 1 -> 2 -> (3 | 4) -> 5 -> (6 | 7 | 8)
        for (int s : { 3, 6, 7 })
            st.routing.parallelWithPrevious[(size_t) s] = true;
        for (int k : { 0, 1, 2, 4 })
        {
            for (int s = 0; s < kNumSlots; ++s)
                st.morph.snapshots[(size_t) k][(size_t) s] = (float) ((s * 37 + k * 53) % 100) / 100.0f;
            st.morph.stored[(size_t) k] = true;
        }
        st.morphNames[0] = "Intro";
        st.morphNames[1] = "Build";
        st.morphNames[4] = "Drop";
    });
    rig.param (ParameterLayout::knobId (7))->setValueNotifyingHost (0.6f);
    rig.param ("morph")->setValueNotifyingHost (0.0f);
    for (const auto& e : gui::Mappings::forSlot (rig.proc, 0))
        if (e.kind == gui::Mappings::Entry::Kind::Macro)
            gui::Mappings::setCurve (rig.proc, e, CurveType::SCurve, 0.7f); // show a shaped curve
    rig.run (20); // let the engine run so lights and values are live
    // A drum-like signal for 2 bars, so the slice arranger has a region to show.
    rig.runSignal (400, [] (int64_t n) {
        const int64_t beat = 24000, eighth = 12000;
        const float kick = (n % beat < 6000) ? std::exp (-(float) (n % beat) / 1500.0f) * std::sin ((float) (n % beat) * 0.008f) : 0.0f;
        const float hat = std::exp (-(float) (n % eighth) / 300.0f) * (((n * 7919) % 997) / 498.0f - 1.0f) * 0.3f;
        const float snare = ((n / beat) % 2 == 1) ? std::exp (-(float) (n % beat) / 2500.0f) * (((n * 104729) % 1009) / 504.0f - 1.0f) * 0.6f
                                                  : 0.0f;
        return 0.8f * kick + hat + snare;
    });

    setEnv ("MOD8_NO_OPENGL", "1");
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto* editor = dynamic_cast<Mod8Editor*> (base.get());
    rig.param ("morph")->setValueNotifyingHost (0.42f); // between "Build" (2) and 3, nearer 2
    rig.run (4);
    const char* names[] = { "1-main", "2-edit", "3-routing", "4-morph", "5-settings" };
    dir.createDirectory();
    for (int page = 0; page < 5; ++page)
    {
        if (page == 1)
            editor->openEdit (0);
        const auto image = editor->renderPage (page);
        juce::FileOutputStream out (dir.getChildFile (juce::String (names[page]) + ".png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
    }
    for (auto [slot, name] : { std::pair { 4, "2b-edit-rhythm" }, std::pair { 7, "2c-edit-slice" } })
    {
        editor->openEdit (slot);
        const auto image = editor->renderPage (1);
        juce::FileOutputStream out (dir.getChildFile (juce::String (name) + ".png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
    }
    {
        // Morph in Jump mode on a 1-bar grid: knobs on "Build", fader moved on to 5 ("Drop").
        rig.proc.modifyState ("jump", [] (PluginState& st) {
            st.morph.glide = false;
            st.morph.jumpSync = NoteValue { NoteBase::Bar1, NoteModifier::Straight };
        });
        rig.param ("morph")->setValueNotifyingHost (0.34f);
        rig.run (2);
        rig.param ("morph")->setValueNotifyingHost (0.95f);
        rig.run (2);
        const auto image = editor->renderPage (3);
        juce::FileOutputStream out (dir.getChildFile ("4b-morph-jump.png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
    }
    {
        // Routing with a solo and a drag in progress (row 8 onto row 1).
        rig.proc.setSolo (3, true);
        editor->renderPage (2);
        auto& page = *findAll<gui::RoutingPage> (*editor)[0];
        const auto from = page.rowBounds (7), onto = page.rowBounds (0);
        const juce::Point<int> start { from.getX() + 20, from.getCentreY() };
        const juce::Point<int> end { onto.getRight() - 260, onto.getCentreY() + 10 };
        page.mouseDown (mouseAt (page, start, {}));
        page.mouseDrag (mouseAt (page, end, {}, start));
        const auto image = editor->renderPage (2);
        juce::FileOutputStream out (dir.getChildFile ("3b-routing-solo-drag.png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
        rig.proc.clearSolo();
    }
    {
        // The preset browser on "Build-ups", with a preset loaded and one favourite.
        const auto& lib = plugin::FactoryLibrary::get();
        const auto& item = lib.globals()[0];
        rig.proc.loadGlobalPreset (item.data, item.key, item.name);
        plugin::setFavourite (lib.globals()[3].key, true);
        editor->renderPage (0);
        auto& browser = *findAll<gui::PresetBrowser> (*editor)[0];
        browser.open();
        browser.setVisible (true);
        browser.setCategory ("Build-ups");
        browser.selectRow (0);
        const auto image = editor->renderPage (0);
        juce::FileOutputStream out (dir.getChildFile ("6-presets.png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
        browser.setVisible (false);
        plugin::setFavourite (lib.globals()[3].key, false);
    }
    std::printf ("wrote %s\n", dir.getFullPathName().toRawUTF8());
    return 0;
}

// --- Factory content (round 20) ---

TEST_CASE ("Factory: every preset and bank loads and matches what it describes")
{
    const auto& lib = plugin::FactoryLibrary::get();
    CHECK (lib.globals().size() == 100);
    CHECK (lib.categories().size() == 9);
    CHECK (lib.numEffectPresets() == 125);
    CHECK (lib.numBanks() == 12);

    Rig r;
    for (const auto& item : lib.globals())
    {
        r.proc.loadGlobalPreset (item.data, item.key, item.name);
        const auto& st = r.proc.getState();
        CHECK (st.presetName == item.name && st.presetKey == item.key);
        int stored = 0;
        for (bool b : st.morph.stored)
            stored += b ? 1 : 0;
        CHECK (stored >= 4 && stored <= 8);
        CHECK (st.morphNames[0].isNotEmpty());
        for (int s = 0; s < kNumSlots; ++s)
            CHECK (r.param (ParameterLayout::knobId (s))->getValue() == 0.0f); // loads silent
        int effects = 0;
        for (const auto& slot : st.slots)
            effects += slot.effect >= 0 ? 1 : 0;
        CHECK (effects >= 2);
    }
    // Sparse: what a preset does not list is back at its default.
    r.proc.modifyState ("x", [] (PluginState& st) { st.routing.parallelWithPrevious[3] = true; });
    r.param ("output")->setValueNotifyingHost (0.1f);
    r.proc.loadGlobalPreset (lib.globals()[0].data);
    CHECK (! r.proc.getState().routing.parallelWithPrevious[3]);
    CHECK_NEAR (r.param ("output")->getValue(), r.param ("output")->getDefaultValue(), 1e-6);

    const auto& layout = ParameterLayout::get();
    for (int e = 0; e < layout.numEffects(); ++e)
    {
        const auto presets = lib.effectPresets (layout.effectInfo (e).typeId);
        CHECK (presets.size() == 5);
        for (const auto* item : presets)
        {
            r.proc.loadEffectPreset (2, item->data);
            CHECK (r.proc.getState().slots[2].effect == e);
        }
    }
    for (int type = 0; type < 3; ++type)
        for (const auto* item : lib.rhythmBanks (type))
            CHECK (r.proc.loadRhythmBankPreset (1, type, item->data));
    for (const auto* item : lib.sliceBanks())
        CHECK (r.proc.loadSliceBankPreset (1, item->data));
    CHECK (lib.rhythmBanks (0).size() == 3 && lib.rhythmBanks (1).size() == 3 && lib.rhythmBanks (2).size() == 3);
    CHECK (lib.sliceBanks().size() == 3);
}

TEST_CASE ("Factory: favourites and the preset catalogue")
{
    plugin::GlobalDefaults::file().deleteFile();
    const auto all = plugin::listGlobalPresets();
    CHECK (all.size() >= 100);
    const auto key = all[5].key;
    CHECK (! plugin::isFavourite (key));
    plugin::setFavourite (key, true);
    CHECK (plugin::isFavourite (key) && plugin::favourites().size() == 1);
    plugin::setFavourite (key, false);
    CHECK (! plugin::isFavourite (key));
    CHECK (plugin::listEffectPresets ("mod8.reverb").size() >= 5);
    CHECK (plugin::listRhythmBanks (2).size() >= 3);
    plugin::GlobalDefaults::file().deleteFile();
}

TEST_CASE ("Plugin GUI: preset browser, favourites and header stepping")
{
    plugin::GlobalDefaults::file().deleteFile();
    Rig r;
    setEnv ("MOD8_NO_OPENGL", "1");
    std::unique_ptr<juce::AudioProcessorEditor> base (r.proc.createEditor());
    auto* editor = dynamic_cast<Mod8Editor*> (base.get());
    CHECK (editor != nullptr);
    auto browsers = findAll<gui::PresetBrowser> (*editor);
    CHECK (browsers.size() == 1 && ! browsers[0]->isVisible());
    for (auto* b : findAll<juce::TextButton> (*editor))
        if (b->getButtonText() == "Browse")
            b->onClick();
    auto& browser = *browsers[0];
    CHECK (browser.isVisible());

    browser.setCategory ("Build-ups");
    CHECK (browser.numVisible() == 12);
    browser.setCategory (gui::PresetBrowser::kAll);
    browser.setSearch ("tape stop");
    bool found = false;
    for (int row = 0; row < browser.numVisible(); ++row)
        if (browser.visibleItem (row).name == "Tape Stop Drop")
        {
            found = true;
            browser.loadRow (row);
            browser.toggleFavourite (row);
        }
    CHECK (found);
    CHECK (r.proc.getState().presetName == "Tape Stop Drop");
    CHECK (plugin::isFavourite (r.proc.getState().presetKey));
    browser.setSearch ({});
    browser.setCategory (gui::PresetBrowser::kFavourites);
    CHECK (browser.numVisible() == 1);

    // Header: < > steps through all presets, or favourites only.
    auto& header = *findAll<gui::HeaderBar> (*editor)[0];
    header.stepPreset (1);
    CHECK (r.proc.getState().presetName != "Tape Stop Drop");
    plugin::GlobalDefaults::setStepFavouritesOnly (true);
    header.stepPreset (1);
    CHECK (r.proc.getState().presetName == "Tape Stop Drop");
    header.stepPreset (1);
    CHECK (r.proc.getState().presetName == "Tape Stop Drop"); // the only favourite
    plugin::GlobalDefaults::file().deleteFile();
}

// --- Review (round 21): one test per bug found ---

TEST_CASE ("Review plugin: sidechain works on a mono track")
{
    Rig r;
    auto layouts = r.proc.getBusesLayout();
    layouts.inputBuses.getReference (0) = juce::AudioChannelSet::mono();
    layouts.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
    CHECK (r.proc.setBusesLayout (layouts));
    r.proc.prepareToPlay (48000.0, 512);
    r.proc.modifyState ("sc", [] (PluginState& s) { s.modulation.envelope.useSidechain = true; });
    juce::AudioBuffer<float> buf (3, 512); // main, sidechain left, sidechain right
    juce::MidiBuffer midi;
    for (int b = 0; b < 40; ++b)
    {
        buf.clear();
        for (int i = 0; i < 512; ++i)
            buf.setSample (1, i, 0.5f); // only the sidechain's left channel sounds
        r.proc.processBlock (buf, midi);
    }
    CHECK (r.proc.getEngine().getModulation().sourceValue (kEnvelopeSource) > -0.1f);
}

TEST_CASE ("Review plugin: bypass keeps the reported latency")
{
    Rig r;
    r.proc.setQualityMode (QualityMode::Quality);
    const int latency = r.proc.getLatencySamples();
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    buf.clear();
    buf.setSample (0, 0, 1.0f);
    buf.setSample (1, 0, 1.0f);
    r.proc.processBlockBypassed (buf, midi);
    CHECK_NEAR (buf.getSample (0, latency), 1.0, 1e-6);
    CHECK_NEAR (buf.getSample (0, 0), 0.0, 1e-6);
}

TEST_CASE ("Review plugin: typed parameter values are understood")
{
    Rig r;
    CHECK_NEAR (r.param ("mix")->getValueForText ("50%"), 0.5, 1e-4);
    CHECK_NEAR (r.param ("knob1")->getValueForText ("25 %"), 0.25, 1e-4);
    int wrong = 0;
    for (const auto& info : ParameterLayout::get().all())
    {
        if (info.slot > 0)
            continue;
        auto* p = r.proc.hostParameter (ParameterLayout::get().indexOf (info.id));
        for (float v : { 0.2f, 0.5f, 0.8f })
        {
            const auto text = p->getText (p->convertTo0to1 (p->convertFrom0to1 (v)), 64);
            const auto back = p->getText (p->getValueForText (text), 64);
            if (back != text && ++wrong <= 5)
                std::printf ("    %s: \"%s\" is read as \"%s\"\n", info.id.toRawUTF8(), text.toRawUTF8(), back.toRawUTF8());
        }
    }
    if (wrong > 0)
        std::printf ("    %d values are misread\n", wrong);
    CHECK (wrong == 0);
}

TEST_CASE ("Review plugin: an effect preset without a bank brings the factory patterns")
{
    Rig r;
    r.proc.setEffect (0, r.effect ("mod8.rhythm.volume"));
    const auto preset = r.proc.createEffectPreset (0); // factory patterns
    auto bank = std::make_shared<fx::RhythmBank> (*fx::makeFactoryBank (fx::RhythmType::Volume));
    bank->orderLength = 3;
    r.proc.setRhythmBank (0, 0, bank);
    r.proc.loadEffectPreset (0, preset);
    CHECK (r.proc.getState().slots[0].rhythmBanks[0] == nullptr);
}

TEST_CASE ("Review plugin: modulation belongs to the effect it was made for")
{
    Rig r;
    r.proc.setEffect (0, r.effect ("mod8.filter"));
    CHECK (gui::Mappings::dropOnParam (r.proc, gui::DragSource::parse (gui::DragSource::lfo (0)), 0, 1));
    const auto matrix = [&r] {
        int n = 0;
        for (const auto& e : gui::Mappings::forSlot (r.proc, 0))
            n += e.kind == gui::Mappings::Entry::Kind::Matrix ? 1 : 0;
        return n;
    };
    CHECK (matrix() == 1);
    r.proc.setEffect (0, r.effect ("mod8.stutter.r"));
    CHECK (matrix() == 0); // the new effect's parameter 1 is something else
    const auto saved = r.stateString();
    r.proc.setEffect (0, r.effect ("mod8.filter"));
    CHECK (matrix() == 1); // and it is back with the filter
    Rig b;
    b.proc.setStateInformation (saved.toRawUTF8(), (int) saved.getNumBytesAsUTF8());
    CHECK (b.stateString() == saved);
}

TEST_CASE ("Review plugin: dropping an LFO twice on a knob maps it once")
{
    Rig r;
    const auto lfo = gui::DragSource::parse (gui::DragSource::lfo (2));
    gui::Mappings::dropOnTarget (r.proc, lfo, ModTarget::Knob, 0);
    gui::Mappings::dropOnTarget (r.proc, lfo, ModTarget::Knob, 0);
    CHECK (r.proc.getState().modulation.numAssignments == 1);
}

TEST_CASE ("Review plugin: a project reopens with the Morph still in charge")
{
    Rig a;
    a.proc.modifyState ("snap", [] (PluginState& s) {
        s.morph.snapshots[0].fill (0.2f);
        s.morph.snapshots[1].fill (0.8f);
        s.morph.stored[0] = s.morph.stored[1] = true;
    });
    a.run (4);
    a.param ("morph")->setValueNotifyingHost (1.0f);
    a.run (8);
    CHECK_NEAR (a.proc.getEngine().getGuiKnob (0), 0.8, 0.01);
    const auto saved = a.stateString();
    for (const bool loadFirst : { false, true })
    {
        Rig b;
        if (! loadFirst)
            b.run (4);
        b.proc.setStateInformation (saved.toRawUTF8(), (int) saved.getNumBytesAsUTF8());
        if (loadFirst)
            b.proc.prepareToPlay (48000.0, 512); // hosts load the state before starting
        b.run (8);
        CHECK_NEAR (b.proc.getEngine().getGuiKnob (0), 0.8, 0.01);
        b.proc.prepareToPlay (44100.0, 512); // and may prepare again at any time
        b.run (8);
        CHECK_NEAR (b.proc.getEngine().getGuiKnob (0), 0.8, 0.01);
    }
}

TEST_CASE ("Review plugin: broken values in a preset file are repaired")
{
    Rig a;
    a.proc.setEffect (0, a.effect ("mod8.filter"));
    auto v = juce::JSON::parse (a.stateString());
    auto st = v["state"];
    st["routing"].getDynamicObject()->setProperty ("order", juce::Array<juce::var> { 0, 0, 0, 3, 99, 5, 6, 7 });
    st["settings"].getDynamicObject()->setProperty ("keyRoot", 300);
    st["settings"].getDynamicObject()->setProperty ("bufferBars", -4);
    st["settings"].getDynamicObject()->setProperty ("keyScale", 77);
    (*st["modulation"]["lfos"].getArray())[0].getDynamicObject()->setProperty ("wave", 1234);
    (*st["modulation"]["lfos"].getArray())[0].getDynamicObject()->setProperty ("retriggerSlot", 400);
    Rig b;
    const auto text = juce::JSON::toString (v);
    b.proc.setStateInformation (text.toRawUTF8(), (int) text.getNumBytesAsUTF8());
    const auto& s = b.proc.getState();
    std::set<int> slots (s.routing.order.begin(), s.routing.order.end());
    CHECK (slots.size() == (size_t) kNumSlots); // every slot exactly once
    CHECK (s.settings.keyRoot >= 0 && s.settings.keyRoot < 12);
    CHECK (s.settings.bufferBars >= 1 && s.settings.bufferBars <= 8);
    CHECK (s.settings.keyScale >= 0 && s.settings.keyScale < 20);
    CHECK ((int) s.modulation.lfos[0].wave >= 0 && (int) s.modulation.lfos[0].wave <= (int) LfoWave::Custom);
    CHECK (s.modulation.lfos[0].retriggerSlot >= 0 && s.modulation.lfos[0].retriggerSlot < kNumSlots);
    b.run (4);
}

TEST_CASE ("Review plugin: every instance randomises differently")
{
    std::set<float> values;
    for (int k = 0; k < 3; ++k)
    {
        Rig r;
        r.proc.setEffect (0, r.effect ("mod8.filter"));
        r.proc.randomizeSlot (0, false, false);
        values.insert (r.param ("s1_filter_cutoff")->getValue());
    }
    CHECK (values.size() == 3);
}

TEST_CASE ("Review plugin: undo keeps the window size")
{
    Rig r;
    r.proc.setEffect (0, r.effect ("mod8.filter"));
    r.proc.setZoomPreference (1.5f);
    CHECK (r.proc.undo());
    CHECK_NEAR (r.proc.getState().settings.zoom, 1.5, 1e-6);
}

TEST_CASE ("Review plugin GUI: one tab lit, and a snapshot click only recalls that one")
{
    Rig r;
    setEnv ("MOD8_NO_OPENGL", "1");
    r.proc.modifyState ("snap", [] (PluginState& s) {
        for (int k = 0; k < 3; ++k)
        {
            s.morph.snapshots[(size_t) k].fill (0.3f * (float) k);
            s.morph.stored[(size_t) k] = true;
        }
    });
    std::unique_ptr<juce::AudioProcessorEditor> editor (r.proc.createEditor());
    // What a real mouse click does with a radio button.
    const auto click = [] (juce::Button& b) { b.setToggleState (true, juce::sendNotification); };
    const auto lit = [] (juce::Component& parent, const juce::StringArray& names) {
        int n = 0;
        for (auto* b : findAll<juce::TextButton> (parent))
            if (names.contains (b->getButtonText()) && b->getToggleState())
                ++n;
        return n;
    };
    auto& header = *findAll<gui::HeaderBar> (*editor)[0];
    for (const char* tab : { "Edit", "Morph", "Main" })
        for (auto* b : findAll<juce::TextButton> (header))
            if (b->getButtonText() == tab)
            {
                click (*b);
                CHECK (b->getToggleState());
                CHECK (lit (header, { "Main", "Edit", "Routing", "Morph", "Settings" }) == 1);
            }

    // Snapshot buttons: the Morph fader moves once, straight to the clicked one.
    auto& panel = *findAll<gui::GlobalPanel> (*editor)[0];
    std::vector<juce::TextButton*> snaps;
    for (auto* b : findAll<juce::TextButton> (panel))
        if (b->getButtonText().containsOnly ("0123456789"))
            snaps.push_back (b);
    CHECK (snaps.size() == 16);
    click (*snaps[1]);
    r.param ("morph")->setValueNotifyingHost (0.9f); // moved by hand since
    struct Watch final : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged (int, float v) override { seen.push_back (v); }
        void parameterGestureChanged (int, bool) override {}
        std::vector<float> seen;
    } watch;
    r.param ("morph")->addListener (&watch);
    click (*snaps[2]);
    r.param ("morph")->removeListener (&watch);
    CHECK (watch.seen.size() == 1 && std::abs (watch.seen[0] - 1.0f) < 1e-6f);

    // Recall also works when the fader is already there but the knobs were moved.
    r.run (8);
    CHECK_NEAR (r.proc.getEngine().getGuiKnob (0), 0.6, 0.01);
    r.param ("knob1")->setValueNotifyingHost (0.05f);
    r.run (8);
    CHECK_NEAR (r.proc.getEngine().getGuiKnob (0), 0.05, 0.01);
    snaps[2]->onClick();
    r.run (8);
    CHECK_NEAR (r.proc.getEngine().getGuiKnob (0), 0.6, 0.01);
}

// Offline audit of the factory content: renders a drum loop with a chord
// through every preset (each Morph scene, then silence) and every effect
// preset, and writes a report. Run: mod8_plugin_tests --audit-factory report.md
namespace audit
{
struct Signal
{
    // 120 bpm drums (kick, snare, hats) plus a soft minor chord.
    float operator() (int64_t n) const
    {
        const int64_t beat = 24000, eighth = 12000;
        const float t = (float) (n % beat);
        const float kick = t < 9000.0f ? std::exp (-t / 2000.0f) * std::sin (6.2831853f * (50.0f + 80.0f * std::exp (-t / 600.0f)) * t / 48000.0f) : 0.0f;
        const float noise = (float) (((n * 1103515245 + 12345) >> 8) % 2001) / 1000.0f - 1.0f;
        const float hat = std::exp (-(float) (n % eighth) / 400.0f) * noise * 0.15f;
        const float snare = ((n / beat) % 2 == 1) ? std::exp (-t / 3000.0f) * noise * 0.4f : 0.0f;
        const float time = (float) n / 48000.0f;
        float chord = 0.0f;
        for (float hz : { 220.0f, 261.63f, 329.63f })
            chord += std::sin (6.2831853f * hz * time);
        return 0.5f * (0.55f * kick + hat + snare + 0.05f * chord); // peaks below the limiter
    }
};

struct Window
{
    double in2 = 0.0, out2 = 0.0, diff2 = 0.0;
    float peak = 0.0f;
    bool finite = true;
    int64_t n = 0;
    double db (double sumSquares) const { return 10.0 * std::log10 (sumSquares / (double) std::max<int64_t> (1, n) + 1e-20); }
    double inDb() const { return db (in2); }
    double outDb() const { return db (out2); }
    double changeDb() const { return db (diff2) - inDb(); } // how far the output is from the dry input
};

// Runs `blocks` blocks; measures them all (or only the second half).
inline Window render (Rig& r, int64_t& pos, int blocks, bool silent = false, bool secondHalf = false)
{
    Signal sig;
    Window w;
    juce::AudioBuffer<float> buf (2, 512);
    for (int b = 0; b < blocks; ++b)
    {
        float in[512];
        for (int i = 0; i < 512; ++i)
        {
            in[i] = silent ? 0.0f : sig (pos + i);
            buf.setSample (0, i, in[i]);
            buf.setSample (1, i, in[i]);
        }
        juce::MidiBuffer midi;
        r.proc.processBlock (buf, midi);
        r.head.ppq += 512.0 * 120.0 / 60.0 / 48000.0;
        if (! secondHalf || b >= blocks / 2)
            for (int i = 0; i < 512; ++i)
                for (int c = 0; c < 2; ++c)
                {
                    const float o = buf.getSample (c, i);
                    w.finite = w.finite && std::isfinite (o);
                    w.peak = std::max (w.peak, std::abs (o));
                    w.in2 += (double) in[i] * in[i];
                    w.out2 += (double) o * o;
                    w.diff2 += (double) (o - in[i]) * (o - in[i]);
                    ++w.n;
                }
        pos += 512;
    }
    return w;
}
} // namespace audit

static int auditFactory (const juce::File& reportFile)
{
    using audit::Window;
    const auto& lib = plugin::FactoryLibrary::get();
    // A Tape Stop in Stop mode with its knob up holds silence by design.
    auto tapeStopHeld = [] (const Mod8Processor& proc, const std::array<float, kNumSlots>& knobs) {
        const auto& layout = ParameterLayout::get();
        for (int s = 0; s < kNumSlots; ++s)
        {
            const int e = proc.getState().slots[(size_t) s].effect;
            if (e < 0 || juce::String (layout.effectInfo (e).typeId) != "mod8.tapestop" || knobs[(size_t) s] <= 0.0f)
                continue;
            auto* mode = proc.hostParameter (layout.indexOf (layout.effectParamId (s, e, 2)));
            if (mode->convertFrom0to1 (mode->getValue()) < 0.5f)
                return true;
        }
        return false;
    };
    juce::String report;
    report << "# Factory audit (generated)\n\n"
           << "Offline render at 48 kHz, 120 bpm: drums + a soft chord. For every global preset each Morph scene plays "
           << "2 bars, then 12 s of silence with the knobs at 0. Columns per scene: "
           << "output level change vs. the input (dB) / how different the output is from the input (dB, lower = closer "
           << "to dry). Checks: finite, peak <= 1.0, the dry scene is dry (difference < -60 dB), every other scene changes "
           << "the sound (difference > -40 dB) and keeps a sensible level (-36..+8 dB; -36..-24 dB is a warning), the tail dies away (last second "
           << "< -60 dBFS).\n\n";
    int failures = 0, warned = 0;
    auto fmt = [] (double v) { return juce::String (v, 1); };

    report << "## Global presets\n\n| Category | Preset | Scenes: level / difference (dB) | Peak | Tail (dBFS) | Result |\n|---|---|---|---|---|---|\n";
    for (const auto& item : lib.globals())
    {
        Rig r;
        r.proc.loadGlobalPreset (item.data, item.key, item.name);
        int64_t pos = 0;
        audit::render (r, pos, 40); // warm up the history with the dry groove
        juce::StringArray problems, warnings, cells;
        float peak = 0.0f;
        const auto& morph = r.proc.getState().morph;
        for (int k = 0; k < kNumMorphSnapshots; ++k)
        {
            if (! morph.stored[(size_t) k])
                continue;
            r.param ("morph")->setValueNotifyingHost (Morph::faderFor (k, morph));
            const Window w = audit::render (r, pos, 188); // 2 bars, the 2nd measured
            peak = std::max (peak, w.peak);
            const double level = w.outDb() - w.inDb();
            cells.add (r.proc.getState().morphNames[(size_t) k] + " " + fmt (level) + "/" + fmt (w.changeDb()));
            if (! w.finite)
                problems.add ("not finite in " + r.proc.getState().morphNames[(size_t) k]);
            if (k == 0 && w.changeDb() > -60.0)
                problems.add ("dry scene is not dry");
            if (k > 0 && w.changeDb() < -40.0 && ! tapeStopHeld (r.proc, morph.snapshots[(size_t) k]))
                problems.add ("scene " + r.proc.getState().morphNames[(size_t) k] + " barely changes the sound");
            const bool held = tapeStopHeld (r.proc, morph.snapshots[(size_t) k]);
            const auto sceneName = r.proc.getState().morphNames[(size_t) k];
            if (k > 0 && ! held && (level < -36.0 || level > 8.0))
                problems.add ("scene " + sceneName + " level " + fmt (level) + " dB");
            else if (k > 0 && ! held && level < -24.0)
                warnings.add (sceneName + " quiet (" + fmt (level) + " dB)");
        }
        r.param ("morph")->setValueNotifyingHost (0.0f);
        audit::render (r, pos, 1125, true); // 12 s of silence
        const Window tail = audit::render (r, pos, 188, true);
        if (peak > 1.0f)
            problems.add ("peak " + juce::String (peak, 3));
        if (tail.outDb() > -60.0)
            problems.add ("tail does not die away");
        failures += problems.isEmpty() ? 0 : 1;
        warned += warnings.isEmpty() ? 0 : 1;
        report << "| " << item.category << " | " << item.name << " | " << cells.joinIntoString (", ") << " | "
               << juce::String (peak, 2) << " | " << fmt (tail.outDb()) << " | "
               << (problems.isEmpty() ? (warnings.isEmpty() ? juce::String ("ok") : "ok; warning: " + warnings.joinIntoString ("; "))
                                      : "**" + problems.joinIntoString ("; ") + "**") << " |\n";
        std::printf ("%-18s %-28s %s %s\n", item.category.toRawUTF8(), item.name.toRawUTF8(),
                     problems.isEmpty() ? "ok" : problems.joinIntoString ("; ").toRawUTF8(), warnings.joinIntoString ("; ").toRawUTF8());
    }

    report << "\n## Effect presets\n\nEach preset in slot 1 with the knob at 0.6 (4 bars), then the knob at 0 "
           << "and 12 s of silence.\n\n| Effect | Preset | Level (dB) | Difference (dB) | Peak | Tail (dBFS) | Result |\n|---|---|---|---|---|---|---|\n";
    const auto& layout = ParameterLayout::get();
    for (int e = 0; e < layout.numEffects(); ++e)
        for (const auto* item : lib.effectPresets (layout.effectInfo (e).typeId))
        {
            Rig r;
            r.proc.loadEffectPreset (0, item->data);
            int64_t pos = 0;
            audit::render (r, pos, 40);
            r.param (ParameterLayout::knobId (0))->setValueNotifyingHost (0.6f);
            const Window w = audit::render (r, pos, 375); // 4 bars
            r.param (ParameterLayout::knobId (0))->setValueNotifyingHost (0.0f);
            audit::render (r, pos, 1125, true);
            const Window tail = audit::render (r, pos, 188, true);
            const double level = w.outDb() - w.inDb();
            juce::StringArray problems, warnings;
            if (! w.finite)
                problems.add ("not finite");
            if (w.peak > 1.0f)
                problems.add ("peak " + juce::String (w.peak, 3));
            if (w.changeDb() < -40.0)
                problems.add ("barely changes the sound");
            const bool isTapeStop = juce::String (layout.effectInfo (e).typeId) == "mod8.tapestop";
            if ((level < -36.0 && ! isTapeStop) || level > 8.0)
                problems.add ("level " + fmt (level) + " dB");
            else if (level < -24.0 && ! isTapeStop)
                warnings.add ("quiet (" + fmt (level) + " dB)");
            if (tail.outDb() > -60.0)
                problems.add ("tail does not die away");
            failures += problems.isEmpty() ? 0 : 1;
            warned += warnings.isEmpty() ? 0 : 1;
            report << "| " << layout.effectInfo (e).displayName << " | " << item->name << " | " << fmt (level) << " | "
                   << fmt (w.changeDb()) << " | " << juce::String (w.peak, 2) << " | " << fmt (tail.outDb()) << " | "
                   << (problems.isEmpty() ? (warnings.isEmpty() ? juce::String ("ok") : "ok; warning: " + warnings.joinIntoString ("; "))
                                          : "**" + problems.joinIntoString ("; ") + "**") << " |\n";
            std::printf ("%-18s %-28s %s %s\n", layout.effectInfo (e).displayName, item->name.toRawUTF8(),
                         problems.isEmpty() ? "ok" : problems.joinIntoString ("; ").toRawUTF8(), warnings.joinIntoString ("; ").toRawUTF8());
        }
    report << "\n" << failures << " preset(s) with problems, " << warned
           << " with warnings (quiet: -24 to -36 dB below the input - band-pass and vowel filters on a full drum loop).\n";
    reportFile.replaceWithText (report);
    std::printf ("%d preset(s) with problems; wrote %s\n", failures, reportFile.getFullPathName().toRawUTF8());
    return failures == 0 ? 0 : 1;
}

// Writes every effect, its parameters and the global host parameters as
// JSON, for the factory preset generator (tools/factory).
static int dumpLayout (const juce::File& out)
{
    const auto& layout = ParameterLayout::get();
    juce::Array<juce::var> effects;
    for (int e = 0; e < layout.numEffects(); ++e)
    {
        const auto& info = layout.effectInfo (e);
        const auto& proto = layout.prototype (e);
        auto* eo = new juce::DynamicObject();
        eo->setProperty ("typeId", juce::String (info.typeId));
        eo->setProperty ("name", juce::String (info.displayName));
        eo->setProperty ("group", juce::String (info.group));
        eo->setProperty ("hostPrefix", ParameterLayout::shortType (info.typeId));
        eo->setProperty ("usesThreshold", proto.usesActivationThreshold());
        eo->setProperty ("readsHistory", proto.readsHistory());
        eo->setProperty ("tailSeconds", proto.tailSeconds());
        juce::Array<juce::var> params;
        const auto descs = proto.params();
        for (size_t p = 0; p < descs.size(); ++p)
        {
            const auto& d = descs[p];
            auto* po = new juce::DynamicObject();
            po->setProperty ("id", juce::String (d.id));
            po->setProperty ("name", juce::String (d.name));
            po->setProperty ("min", d.minValue);
            po->setProperty ("max", d.maxValue);
            po->setProperty ("default", d.defaultValue);
            po->setProperty ("steps", d.numSteps);
            po->setProperty ("unit", juce::String (d.unit));
            po->setProperty ("log", d.logScale);
            po->setProperty ("skew", d.skew);
            po->setProperty ("macro", proto.defaultMacroAmount (p));
            po->setProperty ("advanced", proto.isAdvancedParam (p));
            if (d.choiceNames != nullptr)
            {
                juce::Array<juce::var> names;
                for (int c = 0; c < d.numSteps; ++c)
                    names.add (juce::String (d.choiceNames[c]));
                po->setProperty ("choices", names);
            }
            params.add (juce::var (po));
        }
        eo->setProperty ("params", params);
        effects.add (juce::var (eo));
    }
    juce::Array<juce::var> globals;
    for (const auto& info : layout.all())
    {
        if (info.kind == plugin::ParamKind::EffectParam)
            continue;
        auto* go = new juce::DynamicObject();
        go->setProperty ("id", info.id);
        go->setProperty ("name", info.name);
        globals.add (juce::var (go));
    }
    // Global parameter ranges from a processor instance.
    Rig rig;
    for (auto& g : globals)
    {
        auto* hp = rig.param (g["id"].toString());
        g.getDynamicObject()->setProperty ("min", hp->convertFrom0to1 (0.0f));
        g.getDynamicObject()->setProperty ("max", hp->convertFrom0to1 (1.0f));
        g.getDynamicObject()->setProperty ("default", hp->convertFrom0to1 (hp->getDefaultValue()));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("effects", effects);
    root->setProperty ("globals", globals);
    root->setProperty ("numSlots", kNumSlots);
    root->setProperty ("numLfos", kNumLfos);
    root->setProperty ("noteValues", [] {
        juce::Array<juce::var> names;
        for (int i = 0; i < NoteValue::kNumChoices; ++i)
            names.add (gui::noteName (NoteValue::fromIndex (i)));
        return names;
    }());
    out.replaceWithText (juce::JSON::toString (juce::var (root)));
    std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
    return 0;
}

int main (int argc, char** argv)
{
    // Keep the tests away from the user's real defaults file.
    const auto defaults = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mod8-test-defaults.json");
    defaults.deleteFile();
    setEnv ("MOD8_DEFAULTS_FILE", defaults.getFullPathName().toRawUTF8());
    juce::ScopedJuceInitialiser_GUI juce;
    if (argc > 2 && std::strcmp (argv[1], "--audit-factory") == 0)
        return auditFactory (juce::File (argv[2]));
    if (argc > 2 && std::strcmp (argv[1], "--dump-layout") == 0)
        return dumpLayout (juce::File (argv[2]));
    if (argc > 2 && std::strcmp (argv[1], "--snapshots") == 0)
        return renderSnapshots (juce::File (argv[2]));
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int run = 0;
    for (auto& t : mod8test::registry())
    {
        if (filter != nullptr && std::strstr (t.name, filter) == nullptr)
            continue;
        const int before = mod8test::failures();
        std::printf ("[ RUN  ] %s\n", t.name);
        t.fn();
        std::printf ("%s %s\n", mod8test::failures() == before ? "[  OK  ]" : "[ FAIL ]", t.name);
        ++run;
    }
    std::printf ("\n%d tests, %d failed checks\n", run, mod8test::failures());
    return mod8test::failures() == 0 ? 0 : 1;
}
