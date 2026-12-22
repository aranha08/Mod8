#pragma once

#include "ParameterLayout.h"
#include "PluginState.h"

#include "mod8/core/BankExchange.h"
#include "mod8/engine/Engine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <random>

namespace mod8::plugin
{

// Undo history of complete plugin states (round 13: every user change,
// ~200 steps; the host's own undo stays separate).
class UndoStack
{
public:
    static constexpr size_t kMaxSteps = 200;

    void begin (const juce::String& current);
    void end (const juce::String& current);
    bool isOpen() const noexcept { return depth > 0; }
    bool closesNext() const noexcept { return depth == 1; } // the next end() finishes the step
    bool undo (const juce::String& current, juce::String& out);
    bool redo (const juce::String& current, juce::String& out);
    bool canUndo() const noexcept { return ! past.empty(); }
    bool canRedo() const noexcept { return ! future.empty(); }

private:
    std::vector<juce::String> past, future;
    juce::String pending;
    int depth = 0;
};

class Mod8Processor final : public juce::AudioProcessor,
                            private juce::AudioProcessorListener,
                            private juce::Timer
{
public:
    Mod8Processor();
    ~Mod8Processor() override;

    // ---- juce::AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Mod8"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 25.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- message thread API (GUI and tests)
    juce::AudioProcessorValueTreeState& getParameterTree() noexcept { return apvts; }
    juce::RangedAudioParameter* hostParameter (int layoutIndex) const noexcept { return hostParams[(size_t) layoutIndex]; }
    const PluginState& getState() const noexcept { return state; }
    const Engine& getEngine() const noexcept { return engine; }

    // Structural edits: one undo step each, then published to the audio thread.
    void setEffect (int slot, int effectIndex); // -1 = empty slot
    void modifyState (const juce::String& undoName, const std::function<void (PluginState&)>& change);
    void setQualityMode (QualityMode mode);
    void setRhythmBank (int slot, int type, std::shared_ptr<const fx::RhythmBank> bank);
    void setSliceBank (int slot, std::shared_ptr<const fx::SliceBank> bank);

    // Random (round 13): parameters only by default; with includeEffectType
    // (the modifier) the effect type is randomised too. Subtle = small
    // variations of the current settings.
    void randomizeSlot (int slot, bool subtle, bool includeEffectType);
    void randomizeAll (bool subtle, bool includeEffectType);

    // Solo (round 18): a setup aid, not saved and not undoable. While any
    // slot is soloed, every other slot passes its input through.
    void setSolo (int slot, bool on) noexcept { solo[(size_t) slot].store (on, std::memory_order_relaxed); }
    bool isSolo (int slot) const noexcept { return solo[(size_t) slot].load (std::memory_order_relaxed); }
    bool anySolo() const noexcept;
    void clearSolo() noexcept;

    // "Init": every parameter to its default, all slots empty (one undo step;
    // user preferences are kept).
    void resetToDefaults();

    // Undo / redo
    void beginUndoStep();
    void endUndoStep();
    bool undo();
    bool redo();
    bool canUndo() const noexcept { return undoStack.canUndo(); }
    bool canRedo() const noexcept { return undoStack.canRedo(); }

    // Presets (JSON). Loading a global preset keeps the user preferences
    // (Quality mode, knob reset, CC lock), resets the knobs to 0 when that
    // setting is on, keeps the MIDI mapping when CC Recall Lock is on and
    // keeps the routing when Routing Lock is on.
    static juce::File presetFolder (const juce::String& kind); // Global, Effect, Rhythm, Slice
    juce::var createGlobalPreset() const;
    // A preset with "sparse": true lists only what differs from the defaults
    // (factory presets): everything else is reset to its default first.
    // `key` / `name` identify it for the preset display (round 20).
    void loadGlobalPreset (const juce::var& preset, const juce::String& key = {}, const juce::String& name = {});
    juce::var createEffectPreset (int slot) const;
    void loadEffectPreset (int slot, const juce::var& preset, const juce::String& name = {});
    // Moves the Morph fader to a stored snapshot and puts the Morph in charge
    // of all 8 knobs (also when the fader was already there).
    void recallSnapshot (int snapshot);
    // Pattern bank presets (Rhythm: one per rhythm type; Slice). Loading
    // refuses a bank of another rhythm type and returns false.
    juce::var createRhythmBankPreset (int slot, int type) const;
    bool loadRhythmBankPreset (int slot, int type, const juce::var& preset);
    juce::var createSliceBankPreset (int slot) const;
    bool loadSliceBankPreset (int slot, const juce::var& preset);
    static bool saveJson (const juce::var& v, const juce::File& file);
    static juce::var loadJson (const juce::File& file);

    // MIDI: CC 1-8 -> knobs 1-8 by default; MIDI Learn for any parameter.
    void startMidiLearn (int layoutIndex) noexcept { learnTarget.store (layoutIndex); }
    void cancelMidiLearn() noexcept { learnTarget.store (-1); }
    bool isLearning() const noexcept { return learnTarget.load() >= 0; }
    int getMidiMapping (int cc) const noexcept { return ccMap[(size_t) (cc & 127)].load(); }
    void setMidiMapping (int cc, int layoutIndex) noexcept { ccMap[(size_t) (cc & 127)].store (layoutIndex); }
    void resetMidiMappings() noexcept;

    // ---- GUI helpers (message thread)
    // Bumps on every structural change (effect swap, mapping, settings...).
    uint64_t getStructureVersion() const noexcept { return publishCounter; }
    float takeInputPeak() noexcept { return engine.takeInputPeak(); }
    // Writes preferences the user changed to the global defaults (the 20 Hz
    // timer calls it; public for tests).
    void savePreferencesIfChanged();
    void setZoomPreference (float z) noexcept { state.settings.zoom = juce::jlimit (0.75f, 2.0f, z); } // no undo
    float takeOutputPeak() noexcept { return engine.takeOutputPeak(); }
    static juce::Array<juce::File> listPresets (const juce::String& kind);

    // Live effect in a slot (message thread; valid until replaced).
    Effect* getLiveEffect (int slot) const noexcept { return liveEffects[(size_t) slot]; }

private:
    // What the audio thread needs from the non-parameter state, published
    // as an immutable snapshot after every structural change.
    struct AudioStructure
    {
        uint64_t version = 0;
        std::array<const char*, kNumSlots> typeIds {};
        std::array<std::array<std::atomic<float>*, kMaxParamsPerEffect>, kNumSlots> raw {};
        std::array<std::array<const ParamDesc*, kMaxParamsPerEffect>, kNumSlots> desc {};
        std::array<int, kNumSlots> numParams {};
        std::array<std::array<MacroAssignment, kMaxParamsPerEffect>, kNumSlots> macros {};
        std::array<NoteValue, kNumSlots> keySync {};
        std::array<float, kNumSlots> threshold {};
        std::array<TailMode, kNumSlots> tail {};
        MorphSettings morph;
        RoutingSettings routing;
        ModulationSettings modulation;
        PluginSettings settings;
    };

    void publish();
    void createEffectInstance (int slot);
    juce::String serialiseForUndo() const;
    enum class Restore { Session, Preset, Undo };
    void applyFullState (const juce::var& v, Restore kind);
    void prepareLatency();                                          // reported latency + bypass delay
    void delayInput (juce::AudioBuffer<float>& main, bool replace); // keeps the bypass delay fed
    juce::var paramsToVar() const;
    void paramsFromVar (const juce::var& v, bool resetMissing);
    juce::var midiToVar() const;
    void midiFromVar (const juce::var& v);

    // juce::AudioProcessorListener (gesture-based undo for parameter drags)
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override;
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override;

    void timerCallback() override;

    const ParameterLayout& layout;
    juce::AudioProcessorValueTreeState apvts;
    std::vector<juce::RangedAudioParameter*> hostParams;

    // Pre-fetched raw values of the global parameters.
    std::array<std::atomic<float>*, kNumSlots> knobRaw {}, mixRaw {}, bypassRaw {};
    std::atomic<float>* inputGainRaw = nullptr;
    std::atomic<float>* morphRaw = nullptr, *globalMixRaw = nullptr, *outputRaw = nullptr, *agcRaw = nullptr,
                      *limiterRaw = nullptr, *limiterThresholdRaw = nullptr;
    std::array<std::atomic<float>*, kNumLfos> lfoHzRaw {}, lfoSyncRaw {}, lfoAmountRaw {};

    PluginState state;          // message thread
    BankExchange<AudioStructure> published;
    uint64_t publishCounter = 0, appliedVersion = UINT64_MAX;
    EngineSettings audioSettings; // audio thread
    Engine engine;
    std::array<Effect*, kNumSlots> liveEffects {};

    double sampleRate = 48000.0;
    bool prepared = false;

    std::array<std::atomic<int>, 128> ccMap;
    std::array<std::atomic<bool>, kNumSlots> solo {};
    // Soft takeover (audio thread): last controller value, value last sent,
    // and whether the controller has caught its parameter.
    std::array<float, 128> ccLast = [] { std::array<float, 128> a {}; a.fill (-1.0f); return a; }();
    std::array<float, 128> ccSent {};
    std::array<bool, 128> ccCaught {};
    PluginSettings savedPrefs; // preferences last written to the global defaults
    std::atomic<int> learnTarget { -1 };

    UndoStack undoStack;
    bool restoring = false;
    std::mt19937 rng { std::random_device {}() };

    juce::AudioBuffer<float> sidechainCopy; // mono input: the host's channels overlap
    juce::AudioBuffer<float> bypassDelay;   // Quality mode: bypass must be as late as the effect
    int bypassPos = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Mod8Processor)
};

} // namespace mod8::plugin
