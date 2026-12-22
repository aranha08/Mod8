#include "PluginProcessor.h"
#include "GlobalDefaults.h"

#include "PluginEditor.h"

#include "mod8/effects/EffectFactory.h"

namespace mod8::plugin
{

using juce::var;

// ============================================================ UndoStack

void UndoStack::begin (const juce::String& current)
{
    if (depth++ == 0)
        pending = current;
}

void UndoStack::end (const juce::String& current)
{
    if (depth == 0 || --depth > 0)
        return;
    if (current == pending)
        return; // nothing changed
    past.push_back (pending);
    if (past.size() > kMaxSteps)
        past.erase (past.begin());
    future.clear();
}

bool UndoStack::undo (const juce::String& current, juce::String& out)
{
    if (past.empty())
        return false;
    future.push_back (current);
    out = past.back();
    past.pop_back();
    return true;
}

bool UndoStack::redo (const juce::String& current, juce::String& out)
{
    if (future.empty())
        return false;
    past.push_back (current);
    out = future.back();
    future.pop_back();
    return true;
}

// ============================================================ construction

Mod8Processor::Mod8Processor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      layout (ParameterLayout::get()),
      apvts (*this, nullptr, "Mod8", layout.create()),
      published (std::make_unique<AudioStructure>())
{
    hostParams.reserve (layout.all().size());
    for (const auto& info : layout.all())
        hostParams.push_back (apvts.getParameter (info.id));

    for (int s = 0; s < kNumSlots; ++s)
    {
        knobRaw[(size_t) s] = apvts.getRawParameterValue (ParameterLayout::knobId (s));
        mixRaw[(size_t) s] = apvts.getRawParameterValue (ParameterLayout::slotMixId (s));
        bypassRaw[(size_t) s] = apvts.getRawParameterValue (ParameterLayout::slotBypassId (s));
    }
    inputGainRaw = apvts.getRawParameterValue ("inputGain");
    morphRaw = apvts.getRawParameterValue ("morph");
    globalMixRaw = apvts.getRawParameterValue ("mix");
    outputRaw = apvts.getRawParameterValue ("output");
    agcRaw = apvts.getRawParameterValue ("agcAmount");
    limiterRaw = apvts.getRawParameterValue ("limiter");
    limiterThresholdRaw = apvts.getRawParameterValue ("limiterThreshold");
    for (int l = 0; l < kNumLfos; ++l)
    {
        lfoHzRaw[(size_t) l] = apvts.getRawParameterValue (ParameterLayout::lfoId (l, "rateHz"));
        lfoSyncRaw[(size_t) l] = apvts.getRawParameterValue (ParameterLayout::lfoId (l, "rateSync"));
        lfoAmountRaw[(size_t) l] = apvts.getRawParameterValue (ParameterLayout::lfoId (l, "amount"));
    }

    resetMidiMappings();
    GlobalDefaults::applyTo (state.settings); // a new instance starts from the remembered preferences
    savedPrefs = state.settings;
    engine.prepare (sampleRate, state.settings.quality);
    publish();
    addListener (this);
    startTimerHz (20);
}

Mod8Processor::~Mod8Processor()
{
    stopTimer();
    removeListener (this);
}

void Mod8Processor::resetMidiMappings() noexcept
{
    for (auto& m : ccMap)
        m.store (-1);
    for (int s = 0; s < kNumSlots; ++s)
        ccMap[(size_t) (s + 1)].store (layout.indexOf (ParameterLayout::knobId (s))); // CC 1-8 -> knobs
}

// ============================================================ audio

bool Mod8Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    if (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono())
        return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto& sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono())
            return false;
    }
    return true;
}

void Mod8Processor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    engine.prepare (sr, state.settings.quality);
    prepareLatency();
    sidechainCopy.setSize (2, std::max (samplesPerBlock, 1));
    prepared = true;
}

void Mod8Processor::prepareLatency()
{
    setLatencySamples (engine.getLatencySamples());
    bypassDelay.setSize (2, engine.getLatencySamples());
    bypassDelay.clear();
    bypassPos = 0;
}

void Mod8Processor::delayInput (juce::AudioBuffer<float>& main, bool replace)
{
    const int length = bypassDelay.getNumSamples();
    if (length == 0 || main.getNumChannels() < 2)
        return;
    int pos = bypassPos;
    for (int c = 0; c < 2; ++c)
    {
        auto* line = bypassDelay.getWritePointer (c);
        auto* x = main.getWritePointer (c);
        pos = bypassPos;
        for (int i = 0; i < main.getNumSamples(); ++i)
        {
            const float late = line[pos];
            line[pos] = x[i];
            if (replace)
                x[i] = late;
            if (++pos == length)
                pos = 0;
        }
    }
    bypassPos = pos;
}

void Mod8Processor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    auto mainIn = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    if (mainIn.getNumChannels() == 1 && mainOut.getNumChannels() > 1)
        mainOut.copyFrom (1, 0, mainOut, 0, 0, buffer.getNumSamples());
    delayInput (mainOut, true);
}

void Mod8Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    // ---- structural snapshot
    published.update();
    const AudioStructure& st = published.active();
    if (st.version != appliedVersion)
    {
        for (int s = 0; s < kNumSlots; ++s)
        {
            auto& slot = audioSettings.slots[(size_t) s];
            slot.macro = st.macros[(size_t) s];
            slot.keySync = st.keySync[(size_t) s];
            slot.activationThreshold = st.threshold[(size_t) s];
            slot.tailMode = st.tail[(size_t) s];
        }
        audioSettings.morphSettings = st.morph;
        audioSettings.routing = st.routing;
        audioSettings.modulation = st.modulation;
        audioSettings.autoGain.enabled = st.settings.agcEnabled;
        audioSettings.limiterReleaseMs = st.settings.limiterReleaseMs;
        audioSettings.stopWithHost = st.settings.stopWithHost;
        audioSettings.bufferBars = st.settings.bufferBars;
        audioSettings.keyRoot = st.settings.keyRoot;
        audioSettings.keyScale = st.settings.keyScale;
        appliedVersion = st.version;
    }

    // ---- MIDI: learn and CC -> parameter
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (! msg.isController())
            continue;
        const int cc = msg.getControllerNumber();
        const int learn = learnTarget.exchange (-1);
        if (learn >= 0)
        {
            for (auto& m : ccMap)          // one CC per parameter
                if (m.load() == learn)
                    m.store (-1);
            ccMap[(size_t) cc].store (learn);
        }
        if (learn >= 0)
            ccCaught[(size_t) cc] = true; // a freshly learned controller takes over at once
        const int target = ccMap[(size_t) cc].load();
        if (target >= 0 && target < (int) hostParams.size())
        {
            auto* p = hostParams[(size_t) target];
            const float v = (float) msg.getControllerValue() / 127.0f;
            bool apply = true;
            if (st.settings.softTakeover)
            {
                // Soft takeover: the controller only takes over once it
                // reaches or passes the parameter's current value.
                const float current = p->getValue();
                auto& caught = ccCaught[(size_t) cc];
                if (caught && std::abs (current - ccSent[(size_t) cc]) > 1.5f / 127.0f)
                    caught = false; // the parameter was moved by something else
                if (! caught)
                {
                    const float last = ccLast[(size_t) cc];
                    const bool crossed = last >= 0.0f && ((last <= current && v >= current) || (last >= current && v <= current));
                    caught = crossed || std::abs (v - current) <= 1.0f / 127.0f;
                }
                apply = caught;
            }
            ccLast[(size_t) cc] = v;
            if (apply)
            {
                p->setValueNotifyingHost (v);
                ccSent[(size_t) cc] = p->getValue();
            }
        }
    }

    // ---- parameters -> engine settings
    for (int s = 0; s < kNumSlots; ++s)
    {
        audioSettings.knobs[(size_t) s] = knobRaw[(size_t) s]->load();
        auto& slot = audioSettings.slots[(size_t) s];
        slot.mix = mixRaw[(size_t) s]->load();
        slot.bypass = bypassRaw[(size_t) s]->load() > 0.5f;
        audioSettings.solo[(size_t) s] = solo[(size_t) s].load (std::memory_order_relaxed);

        // The slot uses these only for the effect they belong to (during a
        // swap the running effect can still be the previous one).
        slot.effectId = st.typeIds[(size_t) s] != nullptr ? st.typeIds[(size_t) s] : "";
        for (int p = 0; p < st.numParams[(size_t) s]; ++p)
            slot.paramBase[(size_t) p] = st.desc[(size_t) s][(size_t) p]->toNormalised (st.raw[(size_t) s][(size_t) p]->load());
    }
    audioSettings.morph = morphRaw->load();
    audioSettings.inputGainDb = inputGainRaw->load();
    audioSettings.globalMix = globalMixRaw->load();
    audioSettings.outputGainDb = outputRaw->load();
    audioSettings.autoGain.amount = agcRaw->load();
    audioSettings.limiterEnabled = limiterRaw->load() > 0.5f;
    audioSettings.limiterThresholdDb = limiterThresholdRaw->load();
    for (int l = 0; l < kNumLfos; ++l)
    {
        auto& lfo = audioSettings.modulation.lfos[(size_t) l];
        lfo.hz = lfoHzRaw[(size_t) l]->load();
        lfo.syncIndex = (int) lfoSyncRaw[(size_t) l]->load();
        lfo.amount = lfoAmountRaw[(size_t) l]->load();
    }

    // ---- transport
    TransportInfo t;
    t.sampleRate = sampleRate;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            t.isPlaying = pos->getIsPlaying();
            if (const auto bpm = pos->getBpm())
                t.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition())
                t.ppqAtBlockStart = *ppq;
            if (const auto sig = pos->getTimeSignature())
            {
                t.timeSigNumerator = sig->numerator;
                t.timeSigDenominator = sig->denominator;
            }
        }

    // ---- audio
    auto mainIn = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    const bool monoIn = mainIn.getNumChannels() == 1 && mainOut.getNumChannels() > 1;

    StereoBlock io;
    io.ch[0] = mainOut.getWritePointer (0);
    io.ch[1] = mainOut.getWritePointer (mainOut.getNumChannels() > 1 ? 1 : 0);
    io.numSamples = n;

    StereoBlock sc;
    const StereoBlock* scPtr = nullptr;
    if (getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled())
    {
        auto scBuf = getBusBuffer (buffer, true, 1);
        if (scBuf.getNumChannels() > 0)
        {
            if (monoIn)
            {
                // The sidechain's first channel is also our right output.
                sidechainCopy.setSize (2, n, false, false, true);
                for (int c = 0; c < 2; ++c)
                    sidechainCopy.copyFrom (c, 0, scBuf, std::min (c, scBuf.getNumChannels() - 1), 0, n);
                scBuf.setDataToReferTo (sidechainCopy.getArrayOfWritePointers(), 2, n);
            }
            sc.ch[0] = scBuf.getWritePointer (0);
            sc.ch[1] = scBuf.getWritePointer (scBuf.getNumChannels() > 1 ? 1 : 0);
            sc.numSamples = n;
            scPtr = &sc;
        }
    }

    if (monoIn)
        mainOut.copyFrom (1, 0, mainOut, 0, 0, n); // mono in -> both channels
    delayInput (mainOut, false);

    engine.process (io, t, audioSettings, scPtr);
}

// ============================================================ structure

void Mod8Processor::publish()
{
    // A new modulation of an effect parameter belongs to the effect that is
    // in the slot now; it rests while another effect is loaded.
    auto& matrix = state.modulation;
    for (int a = 0; a < matrix.numAssignments; ++a)
    {
        auto& m = matrix.assignments[(size_t) a];
        if (m.target == ModTarget::SlotParam && m.effect < 0)
            m.effect = state.slots[(size_t) m.slot].effect;
    }

    auto st = std::make_unique<AudioStructure>();
    st->version = ++publishCounter;
    for (int s = 0; s < kNumSlots; ++s)
    {
        const int e = state.slots[(size_t) s].effect;
        st->keySync[(size_t) s] = state.slots[(size_t) s].keySync;
        st->threshold[(size_t) s] = state.slots[(size_t) s].activationThreshold;
        st->tail[(size_t) s] = state.slots[(size_t) s].tailMode;
        if (e < 0)
            continue;
        const Effect& proto = layout.prototype (e);
        st->typeIds[(size_t) s] = proto.typeId();
        const auto descs = proto.params();
        st->numParams[(size_t) s] = (int) descs.size();
        for (int p = 0; p < (int) descs.size(); ++p)
        {
            st->desc[(size_t) s][(size_t) p] = &descs[(size_t) p];
            st->raw[(size_t) s][(size_t) p] = apvts.getRawParameterValue (layout.all()[(size_t) layout.effectParamIndex (s, e, p)].id);
        }
        st->macros[(size_t) s] = state.currentMacros (s);
    }
    st->morph = state.morph;
    st->routing = state.routing;
    st->modulation = state.modulation;
    for (int a = 0; a < matrix.numAssignments; ++a)
    {
        auto& m = st->modulation.assignments[(size_t) a];
        if (m.target == ModTarget::SlotParam && m.effect != state.slots[(size_t) m.slot].effect)
            m.depth = 0.0f;
    }
    st->settings = state.settings;
    published.submit (std::move (st));
}

void Mod8Processor::createEffectInstance (int slot)
{
    const int e = state.slots[(size_t) slot].effect;
    std::unique_ptr<Effect> fx = e >= 0 ? fx::createEffect (layout.effectInfo (e).typeId) : nullptr;

    // Hand over the slot's pattern banks, if it has edited ones.
    if (auto* r = dynamic_cast<fx::RhythmBase*> (fx.get()))
    {
        const int type = dynamic_cast<fx::RhythmVolume*> (r) ? 0 : (dynamic_cast<fx::RhythmFilter*> (r) ? 1 : 2);
        if (const auto& bank = state.slots[(size_t) slot].rhythmBanks[(size_t) type])
            r->submitBank (std::make_unique<fx::RhythmBank> (*bank));
    }
    if (auto* sa = dynamic_cast<fx::SliceArrangerEffect*> (fx.get()))
        if (const auto& bank = state.slots[(size_t) slot].sliceBank)
            sa->submitBank (std::make_unique<fx::SliceBank> (*bank));

    liveEffects[(size_t) slot] = fx.get();
    engine.setEffect (slot, std::move (fx));
}

void Mod8Processor::setEffect (int slot, int effectIndex)
{
    if (slot < 0 || slot >= kNumSlots || effectIndex >= layout.numEffects())
        return;
    beginUndoStep();
    if (state.slots[(size_t) slot].effect != effectIndex)
        state.slots[(size_t) slot].presetName = {};
    state.slots[(size_t) slot].effect = effectIndex;
    if (effectIndex >= 0)
        state.currentMacros (slot); // initialise default macro mapping
    createEffectInstance (slot);
    publish();
    endUndoStep();
}

void Mod8Processor::modifyState (const juce::String&, const std::function<void (PluginState&)>& change)
{
    beginUndoStep();
    const QualityMode before = state.settings.quality;
    change (state);
    publish();
    if (state.settings.quality != before)
        setQualityMode (state.settings.quality);
    endUndoStep();
}

void Mod8Processor::setQualityMode (QualityMode mode)
{
    state.settings.quality = mode;
    if (prepared)
    {
        suspendProcessing (true);
        engine.prepare (sampleRate, mode);
        prepareLatency();
        suspendProcessing (false);
        updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withLatencyChanged (true));
    }
    else
    {
        engine.prepare (sampleRate, mode);
        prepareLatency();
    }
    publish();
}

void Mod8Processor::setRhythmBank (int slot, int type, std::shared_ptr<const fx::RhythmBank> bank)
{
    beginUndoStep();
    state.slots[(size_t) slot].rhythmBanks[(size_t) type] = bank;
    if (auto* r = dynamic_cast<fx::RhythmBase*> (liveEffects[(size_t) slot]); r != nullptr && bank)
    {
        const int liveType = dynamic_cast<fx::RhythmVolume*> (r) ? 0 : (dynamic_cast<fx::RhythmFilter*> (r) ? 1 : 2);
        if (liveType == type) // a bank for another rhythm type waits in the state
            r->submitBank (std::make_unique<fx::RhythmBank> (*bank));
    }
    endUndoStep();
}

void Mod8Processor::setSliceBank (int slot, std::shared_ptr<const fx::SliceBank> bank)
{
    beginUndoStep();
    state.slots[(size_t) slot].sliceBank = bank;
    if (auto* sa = dynamic_cast<fx::SliceArrangerEffect*> (liveEffects[(size_t) slot]); sa != nullptr && bank)
        sa->submitBank (std::make_unique<fx::SliceBank> (*bank));
    endUndoStep();
}

// ============================================================ random

void Mod8Processor::randomizeSlot (int slot, bool subtle, bool includeEffectType)
{
    beginUndoStep();
    if (includeEffectType)
        setEffect (slot, std::uniform_int_distribution<int> (0, layout.numEffects() - 1) (rng));

    const int e = state.slots[(size_t) slot].effect;
    if (e >= 0)
    {
        std::uniform_real_distribution<float> uni (0.0f, 1.0f);
        const auto descs = layout.prototype (e).params();
        for (int p = 0; p < (int) descs.size(); ++p)
        {
            const juce::String id (descs[(size_t) p].id);
            if (id == "source" || id == "output")
                continue; // routing/level choices are not randomised
            auto* param = hostParams[(size_t) layout.effectParamIndex (slot, e, p)];
            const float v = subtle ? juce::jlimit (0.0f, 1.0f, param->getValue() + (uni (rng) * 2.0f - 1.0f) * 0.12f)
                                   : uni (rng);
            param->setValueNotifyingHost (v);
        }
    }
    endUndoStep();
}

void Mod8Processor::randomizeAll (bool subtle, bool includeEffectType)
{
    beginUndoStep();
    for (int s = 0; s < kNumSlots; ++s)
        randomizeSlot (s, subtle, includeEffectType);
    endUndoStep();
}

void Mod8Processor::resetToDefaults()
{
    beginUndoStep();
    for (auto* p : hostParams)
        p->setValueNotifyingHost (p->getDefaultValue());
    var preset (new juce::DynamicObject());
    preset.getDynamicObject()->setProperty ("format", "mod8-global");
    preset.getDynamicObject()->setProperty ("state", PluginState().toVar());
    applyFullState (preset, Restore::Preset);
    state.presetKey = {};
    state.presetName = "Init";
    publish();
    endUndoStep();
}

// ============================================================ state / presets

var Mod8Processor::paramsToVar() const
{
    var o (new juce::DynamicObject());
    for (size_t i = 0; i < hostParams.size(); ++i)
        o.getDynamicObject()->setProperty (layout.all()[i].id,
                                           hostParams[i]->convertFrom0to1 (hostParams[i]->getValue()));
    return o;
}

void Mod8Processor::paramsFromVar (const var& v, bool resetMissing)
{
    auto* o = v.getDynamicObject();
    if (o == nullptr)
        return;
    if (resetMissing) // a project from an older version
        for (size_t i = 0; i < hostParams.size(); ++i)
            if (! o->hasProperty (layout.all()[i].id))
                hostParams[i]->setValueNotifyingHost (hostParams[i]->getDefaultValue());
    for (const auto& prop : o->getProperties())
    {
        const int idx = layout.indexOf (prop.name.toString());
        if (idx < 0)
            continue; // parameter from a newer/older version
        auto* p = hostParams[(size_t) idx];
        const float norm = p->convertTo0to1 ((float) prop.value);
        if (std::abs (norm - p->getValue()) > 1.0e-7f)
            p->setValueNotifyingHost (norm);
    }
}

var Mod8Processor::midiToVar() const
{
    var o (new juce::DynamicObject());
    for (int cc = 0; cc < 128; ++cc)
    {
        const int t = ccMap[(size_t) cc].load();
        if (t >= 0)
            o.getDynamicObject()->setProperty (juce::String (cc), layout.all()[(size_t) t].id);
    }
    return o;
}

void Mod8Processor::midiFromVar (const var& v)
{
    auto* o = v.getDynamicObject();
    if (o == nullptr)
        return;
    for (auto& m : ccMap)
        m.store (-1);
    for (const auto& prop : o->getProperties())
        setMidiMapping (prop.name.toString().getIntValue(), layout.indexOf (prop.value.toString()));
}

var Mod8Processor::createGlobalPreset() const
{
    var o (new juce::DynamicObject());
    auto* d = o.getDynamicObject();
    d->setProperty ("format", "mod8-global");
    d->setProperty ("version", 1);
    d->setProperty ("params", paramsToVar());
    d->setProperty ("state", state.toVar());
    d->setProperty ("midi", midiToVar());
    d->setProperty ("morphOwners", (int) engine.getMorphOwnedMask());
    return o;
}

void Mod8Processor::applyFullState (const var& v, Restore kind)
{
    const bool asPreset = kind == Restore::Preset;
    const juce::ScopedValueSetter<bool> guard (restoring, true);
    const PluginSettings prefs = state.settings;

    PluginState next;
    next.fromVar (v["state"]);
    if (asPreset)
    {
        // User preferences are not part of a preset.
        next.settings.quality = prefs.quality;
        next.settings.resetKnobsOnLoad = prefs.resetKnobsOnLoad;
        next.settings.ccRecallLock = prefs.ccRecallLock;
        next.settings.routingLock = prefs.routingLock;
        next.settings.tooltips = prefs.tooltips;
        next.settings.softTakeover = prefs.softTakeover;
        next.settings.stopWithHost = prefs.stopWithHost;
        if (prefs.routingLock)
            next.routing = state.routing; // Routing lock: the preset's routing is ignored
        next.settings.zoom = prefs.zoom;
    }

    if (kind == Restore::Undo)
        next.settings.zoom = prefs.zoom; // the window keeps its size

    std::array<int, kNumSlots> before {};
    for (int s = 0; s < kNumSlots; ++s)
        before[(size_t) s] = state.slots[(size_t) s].effect;
    const QualityMode oldQuality = state.settings.quality;
    state = next;

    paramsFromVar (v["params"], kind == Restore::Session);
    if (! asPreset || ! prefs.ccRecallLock)
        if (v.hasProperty ("midi"))
            midiFromVar (v["midi"]);

    if (asPreset && prefs.resetKnobsOnLoad)
        for (int s = 0; s < kNumSlots; ++s)
            hostParams[(size_t) layout.indexOf (ParameterLayout::knobId (s))]->setValueNotifyingHost (0.0f);

    // Who controls the knobs, the Morph or the knobs themselves: part of the
    // sound. A preset that loads with its knobs at 0 starts with the knobs.
    engine.requestMorphOwnedMask (asPreset && prefs.resetKnobsOnLoad ? 0u : (uint32_t) (int) v["morphOwners"]);

    for (int s = 0; s < kNumSlots; ++s)
    {
        if (state.slots[(size_t) s].effect != before[(size_t) s] || asPreset)
        {
            createEffectInstance (s);
            continue;
        }
        // Same effect kept (e.g. undo): bring its pattern bank up to date.
        const auto& slot = state.slots[(size_t) s];
        if (auto* r = dynamic_cast<fx::RhythmBase*> (liveEffects[(size_t) s]))
        {
            const int type = dynamic_cast<fx::RhythmVolume*> (r) ? 0 : (dynamic_cast<fx::RhythmFilter*> (r) ? 1 : 2);
            r->submitBank (slot.rhythmBanks[(size_t) type] ? std::make_unique<fx::RhythmBank> (*slot.rhythmBanks[(size_t) type])
                                                           : fx::makeFactoryBank ((fx::RhythmType) type));
        }
        if (auto* sa = dynamic_cast<fx::SliceArrangerEffect*> (liveEffects[(size_t) s]))
            sa->submitBank (slot.sliceBank ? std::make_unique<fx::SliceBank> (*slot.sliceBank) : fx::makeFactorySliceBank());
    }

    if (kind != Restore::Undo)
        savedPrefs = state.settings; // loading a project is not a change of the defaults
    if (state.settings.quality != oldQuality)
        setQualityMode (state.settings.quality);
    publish();
}

void Mod8Processor::loadGlobalPreset (const var& preset, const juce::String& key, const juce::String& name)
{
    if (preset["format"].toString() != "mod8-global")
        return;
    beginUndoStep();
    if ((bool) preset["sparse"])
        for (auto* p : hostParams)
            p->setValueNotifyingHost (p->getDefaultValue());
    applyFullState (preset, Restore::Preset);
    state.presetKey = key;
    state.presetName = name.isNotEmpty() ? name : preset["name"].toString();
    publish();
    endUndoStep();
}

var Mod8Processor::createEffectPreset (int slot) const
{
    var o (new juce::DynamicObject());
    auto* d = o.getDynamicObject();
    d->setProperty ("format", "mod8-effect");
    d->setProperty ("version", 1);
    const int e = state.slots[(size_t) slot].effect;
    if (e < 0)
        return o;
    d->setProperty ("effect", juce::String (layout.effectInfo (e).typeId));
    var params (new juce::DynamicObject());
    juce::Array<var> macros;
    const auto descs = layout.prototype (e).params();
    const auto& slotMacros = state.slots[(size_t) slot].macros[(size_t) e];
    for (int p = 0; p < (int) descs.size(); ++p)
    {
        auto* hp = hostParams[(size_t) layout.effectParamIndex (slot, e, p)];
        params.getDynamicObject()->setProperty (descs[(size_t) p].id, hp->convertFrom0to1 (hp->getValue()));
        macros.add (json::macroToVar (slotMacros[(size_t) p]));
    }
    d->setProperty ("params", params);
    d->setProperty ("macros", macros);
    if (auto* r = dynamic_cast<const fx::RhythmBase*> (&layout.prototype (e)))
    {
        const int type = dynamic_cast<const fx::RhythmVolume*> (r) ? 0 : (dynamic_cast<const fx::RhythmFilter*> (r) ? 1 : 2);
        if (const auto& bank = state.slots[(size_t) slot].rhythmBanks[(size_t) type])
            d->setProperty ("bank", json::rhythmBankToVar (*bank));
    }
    if (dynamic_cast<const fx::SliceArrangerEffect*> (&layout.prototype (e)) != nullptr && state.slots[(size_t) slot].sliceBank)
        d->setProperty ("bank", json::sliceBankToVar (*state.slots[(size_t) slot].sliceBank));
    return o;
}

void Mod8Processor::recallSnapshot (int snapshot)
{
    const float v = Morph::faderFor (snapshot, state.morph);
    if (v < 0.0f)
        return; // empty
    auto* p = hostParams[(size_t) layout.indexOf ("morph")];
    p->beginChangeGesture();
    p->setValueNotifyingHost (v);
    engine.requestMorphOwnedMask (0xffu);
    p->endChangeGesture();
}

void Mod8Processor::loadEffectPreset (int slot, const var& preset, const juce::String& name)
{
    if (preset["format"].toString() != "mod8-effect")
        return;
    const int e = layout.effectIndex (preset["effect"].toString());
    if (e < 0)
        return;
    beginUndoStep();
    const auto descs = layout.prototype (e).params();
    auto& macros = state.slots[(size_t) slot].macros[(size_t) e];
    macros = {}; // nothing stays from what was mapped before
    for (size_t p = 0; p < descs.size(); ++p)
        macros[p].amount = layout.prototype (e).defaultMacroAmount (p);
    if (auto* list = preset["macros"].getArray())
        for (int p = 0; p < std::min (list->size(), (int) descs.size()); ++p)
            macros[(size_t) p] = json::macroFromVar ((*list)[p]);
    state.slots[(size_t) slot].macrosInitialised[(size_t) e] = true;

    // A preset without a bank was made with the factory patterns.
    const bool hasBank = preset.hasProperty ("bank");
    {
        if (auto* r = dynamic_cast<const fx::RhythmBase*> (&layout.prototype (e)))
        {
            const int type = dynamic_cast<const fx::RhythmVolume*> (r) ? 0 : (dynamic_cast<const fx::RhythmFilter*> (r) ? 1 : 2);
            state.slots[(size_t) slot].rhythmBanks[(size_t) type] = hasBank ? json::rhythmBankFromVar (preset["bank"]) : nullptr;
        }
        else if (dynamic_cast<const fx::SliceArrangerEffect*> (&layout.prototype (e)) != nullptr)
            state.slots[(size_t) slot].sliceBank = hasBank ? json::sliceBankFromVar (preset["bank"]) : nullptr;
    }

    const bool sparse = (bool) preset["sparse"]; // missing parameters go to their defaults
    for (int p = 0; p < (int) descs.size(); ++p)
    {
        const var value = preset["params"][descs[(size_t) p].id];
        auto* hp = hostParams[(size_t) layout.effectParamIndex (slot, e, p)];
        if (value.isVoid())
        {
            if (sparse)
                hp->setValueNotifyingHost (hp->getDefaultValue());
            continue;
        }
        hp->setValueNotifyingHost (hp->convertTo0to1 ((float) value));
    }
    setEffect (slot, e); // (re)creates the effect with the banks above
    state.slots[(size_t) slot].presetName = name;
    endUndoStep();
}

juce::File Mod8Processor::presetFolder (const juce::String& kind)
{
    auto dir = GlobalDefaults::presetRoot().getChildFile (kind);
    dir.createDirectory();
    return dir;
}

juce::Array<juce::File> Mod8Processor::listPresets (const juce::String& kind)
{
    auto files = presetFolder (kind).findChildFiles (juce::File::findFiles, true, "*.json");
    files.sort();
    return files;
}

bool Mod8Processor::anySolo() const noexcept
{
    for (const auto& s : solo)
        if (s.load (std::memory_order_relaxed))
            return true;
    return false;
}

void Mod8Processor::clearSolo() noexcept
{
    for (auto& s : solo)
        s.store (false, std::memory_order_relaxed);
}

juce::var Mod8Processor::createRhythmBankPreset (int slot, int type) const
{
    const auto& stored = state.slots[(size_t) slot].rhythmBanks[(size_t) type];
    auto* d = new juce::DynamicObject();
    d->setProperty ("kind", "rhythm");
    d->setProperty ("type", type);
    d->setProperty ("bank", json::rhythmBankToVar (stored ? *stored : *fx::makeFactoryBank ((fx::RhythmType) type)));
    return var (d);
}

bool Mod8Processor::loadRhythmBankPreset (int slot, int type, const juce::var& preset)
{
    if (preset["kind"].toString() != "rhythm" || (int) preset["type"] != type)
        return false;
    auto bank = json::rhythmBankFromVar (preset["bank"]);
    if (! bank)
        return false;
    setRhythmBank (slot, type, std::move (bank));
    return true;
}

juce::var Mod8Processor::createSliceBankPreset (int slot) const
{
    const auto& stored = state.slots[(size_t) slot].sliceBank;
    auto* d = new juce::DynamicObject();
    d->setProperty ("kind", "slice");
    d->setProperty ("bank", json::sliceBankToVar (stored ? *stored : *fx::makeFactorySliceBank()));
    return var (d);
}

bool Mod8Processor::loadSliceBankPreset (int slot, const juce::var& preset)
{
    if (preset["kind"].toString() != "slice")
        return false;
    auto bank = json::sliceBankFromVar (preset["bank"]);
    if (! bank)
        return false;
    setSliceBank (slot, std::move (bank));
    return true;
}

bool Mod8Processor::saveJson (const var& v, const juce::File& file)
{
    file.getParentDirectory().createDirectory();
    return file.replaceWithText (juce::JSON::toString (v));
}

var Mod8Processor::loadJson (const juce::File& file)
{
    return juce::JSON::parse (file);
}

void Mod8Processor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto text = juce::JSON::toString (createGlobalPreset(), true);
    destData.replaceAll (text.toRawUTF8(), text.getNumBytesAsUTF8());
}

void Mod8Processor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), sizeInBytes));
    if (v["format"].toString() != "mod8-global")
        return;
    applyFullState (v, Restore::Session); // a session restores everything, including preferences and knobs
}

// ============================================================ undo

juce::String Mod8Processor::serialiseForUndo() const
{
    var o (new juce::DynamicObject());
    o.getDynamicObject()->setProperty ("params", paramsToVar());
    o.getDynamicObject()->setProperty ("state", state.toVar());
    o.getDynamicObject()->setProperty ("morphOwners", (int) engine.getMorphOwnedMask());
    return juce::JSON::toString (o, true);
}

void Mod8Processor::beginUndoStep()
{
    if (! restoring)
        undoStack.begin (undoStack.isOpen() ? juce::String() : serialiseForUndo()); // (only the outermost needs it)
}

void Mod8Processor::endUndoStep()
{
    if (! restoring)
        undoStack.end (undoStack.closesNext() ? serialiseForUndo() : juce::String());
}

bool Mod8Processor::undo()
{
    juce::String target;
    if (undoStack.isOpen() || ! undoStack.undo (serialiseForUndo(), target))
        return false;
    applyFullState (juce::JSON::parse (target), Restore::Undo);
    return true;
}

bool Mod8Processor::redo()
{
    juce::String target;
    if (undoStack.isOpen() || ! undoStack.redo (serialiseForUndo(), target))
        return false;
    applyFullState (juce::JSON::parse (target), Restore::Undo);
    return true;
}

void Mod8Processor::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int)
{
    // Only gestures from the GUI (message thread) are undoable; host
    // automation and MIDI do not create undo steps.
    if (juce::MessageManager::existsAndIsCurrentThread())
        beginUndoStep();
}

void Mod8Processor::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int)
{
    if (juce::MessageManager::existsAndIsCurrentThread())
        endUndoStep();
}

// ============================================================ housekeeping

void Mod8Processor::savePreferencesIfChanged()
{
    // Preferences the user changed become the defaults for new instances.
    if (! GlobalDefaults::samePreferences (state.settings, savedPrefs))
    {
        GlobalDefaults::storeChanged (state.settings, savedPrefs);
        savedPrefs = state.settings;
    }
}

void Mod8Processor::timerCallback()
{
    savePreferencesIfChanged();
    engine.collectGarbage();
    published.collectGarbage();
    for (auto* fx : liveEffects)
    {
        if (auto* r = dynamic_cast<fx::RhythmBase*> (fx))
            r->collectGarbage();
        if (auto* sa = dynamic_cast<fx::SliceArrangerEffect*> (fx))
            sa->collectGarbage();
    }
}

juce::AudioProcessorEditor* Mod8Processor::createEditor()
{
    return new Mod8Editor (*this);
}

} // namespace mod8::plugin

// JUCE plugin entry point.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new mod8::plugin::Mod8Processor();
}
