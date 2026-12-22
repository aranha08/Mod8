#pragma once

#include "mod8/core/AudioBlock.h"
#include "mod8/core/DelayLine.h"
#include "mod8/core/HistoryBuffer.h"
#include "mod8/core/Smoother.h"
#include "mod8/engine/AutoGain.h"
#include "mod8/engine/Limiter.h"
#include "mod8/engine/Modulation.h"
#include "mod8/engine/Morph.h"
#include "mod8/engine/Slot.h"

#include <array>
#include <memory>

namespace mod8
{

// Slot order and grouping. Default: serial 1..8 (Turnado style).
// A slot with parallelWithPrevious = true shares its input with the slot
// before it in `order`; outputs of a parallel group are combined by summing
// each slot's difference from the group input (so bypassed slots add nothing
// and the dry signal is never doubled).
//
// A routing change while audio runs is click-free: the chain output fades to
// the latency-aligned dry signal (kRoutingFadeSeconds), the new routing is
// applied, and it fades back in. (Running old and new routing side by side is
// not possible: each effect has one memory, fed by one input.)
struct RoutingSettings
{
    std::array<int, kNumSlots> order { 0, 1, 2, 3, 4, 5, 6, 7 };
    std::array<bool, kNumSlots> parallelWithPrevious {};

    bool operator== (const RoutingSettings&) const = default;
};

struct EngineSettings
{
    std::array<float, kNumSlots> knobs {};
    float morph = 0.0f;
    MorphSettings morphSettings;
    ModulationSettings modulation; // 8 LFOs, envelope follower, matrix

    std::array<SlotSettings, kNumSlots> slots {};
    RoutingSettings routing;
    // Solo (a setup aid, not saved): while any slot is soloed, every other
    // slot passes its input through.
    std::array<bool, kNumSlots> solo {};

    float inputGainDb = 0.0f;     // before everything (round 14)
    float globalMix = 1.0f;       // 0..1, dry is latency-aligned
    AutoGain::Settings autoGain;  // end of chain: match output loudness to input
    float outputGainDb = 0.0f;
    bool limiterEnabled = true;
    float limiterThresholdDb = -0.3f;
    float limiterReleaseMs = 50.0f;

    int bufferBars = 2;           // 1, 2, 4, 8
    int keyRoot = 0;              // global song key: 0 = C .. 11 = B
    int keyScale = 1;             // ScaleType (default Major)
    bool stopWithHost = true;     // spec: plugin stops when host stops
};

class Engine
{
public:
    Engine();

    // Audio stopped. Also used to switch Live/Quality mode.
    void prepare (double sampleRate, QualityMode mode);
    QualityMode getQualityMode() const noexcept { return quality; }

    // Total latency to report to the host (constant per mode).
    int getLatencySamples() const noexcept { return totalLatency; }

    // ----- message thread -----
    // Prepares `fx` for this engine and hands it to the slot.
    bool setEffect (int slotIndex, std::unique_ptr<Effect> fx);
    // Deletes effects the audio thread has released. Call from a timer.
    void collectGarbage();

    // ----- audio thread -----
    // `sidechain` (optional, same length as io) feeds the envelope follower
    // when EnvelopeSettings::useSidechain is set.
    void process (const StereoBlock& io, const TransportInfo& transport, const EngineSettings& settings,
                  const StereoBlock* sidechain = nullptr) noexcept;

    // For the GUI (read-only, approximate).
    // Knob values after Morph and modulation.
    const float* getEffectiveKnobs() const noexcept { return effectiveKnobs.data(); }
    const ModulationEngine& getModulation() const noexcept { return modulation; }

    // ---- GUI read-outs (any thread, relaxed)
    float getGuiKnob (int slot) const noexcept { return guiKnobs[(size_t) slot].load (std::memory_order_relaxed); }
    float getGuiModSource (int source) const noexcept { return guiSources[(size_t) source].load (std::memory_order_relaxed); }
    // Morph position after modulation (0..1), and in Jump mode the snapshot
    // the knobs are on (-1 in Glide mode or with nothing stored).
    float getGuiMorph() const noexcept { return guiMorph.load (std::memory_order_relaxed); }
    int getGuiMorphJump() const noexcept { return guiMorphJump.load (std::memory_order_relaxed); }

    // Which knobs the Morph controls (bit k = knob k), for saving; and to
    // restore them after the parameters were set (any thread).
    uint32_t getMorphOwnedMask() const noexcept
    {
        const int request = morphOwnerRequest.load();
        return request >= 0 ? (uint32_t) request : morphOwned.load();
    }
    void requestMorphOwnedMask (uint32_t mask) noexcept { morphOwnerRequest.store ((int) (mask & 0xffu)); }
    // Peak levels since the last call (linear), then reset.
    float takeInputPeak() noexcept { return inputPeak.exchange (0.0f, std::memory_order_relaxed); }
    float takeOutputPeak() noexcept { return outputPeak.exchange (0.0f, std::memory_order_relaxed); }
    const Slot& getSlot (int i) const noexcept { return slots[(size_t) i]; }
    const HistoryBuffer& getHistory() const noexcept { return history; }
    float getAutoGainDb() const noexcept { return autoGain.getCurrentGainDb(); }

private:
    void processBlock (const StereoBlock& io, const TransportInfo& transport, const EngineSettings& s,
                       const StereoBlock* sidechain) noexcept;
    void runChain (const StereoBlock& io, const TransportInfo& transport, const EngineSettings& s,
                   const RoutingSettings& routing, const float* knobs, int64_t blockStart, bool forceOff) noexcept;

    double sampleRate = 48000.0;
    QualityMode quality = QualityMode::Live;
    int slotLatency = 0;
    int totalLatency = 0;

    HistoryBuffer history;
    std::array<Slot, kNumSlots> slots;
    KnobArbiter arbiter;
    ModulationEngine modulation;
    std::array<float, kNumSlots> effectiveKnobs {};
    std::array<std::atomic<float>, kNumSlots> guiKnobs {};
    std::array<std::atomic<float>, kNumModSources> guiSources {};
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
    std::atomic<float> guiMorph { 0.0f };
    std::atomic<int> guiMorphJump { -1 };
    int morphJump = -1; // Jump mode: snapshot the knobs are on
    std::atomic<uint32_t> morphOwned { 0 };
    std::atomic<int> morphOwnerRequest { -1 }; // -1 = none
    LinearSmoother inputGainSmoother;

    StereoBuffer dryBuffer, groupIn, groupAccum, slotScratch;
    StereoDelay globalDryDelay;
    std::array<StereoDelay, kNumSlots> groupDelays; // group input, aligned to slot latency
    AutoGain autoGain;
    Limiter limiter;
    LinearSmoother mixSmoother, gainSmoother;

    bool wasPlaying = false;
    bool firstBlock = true; // after prepare: gains start at their values, no fade-in

    RoutingSettings appliedRouting;  // what the chain runs now
    bool routingApplied = false;     // false until the first block after prepare
    LinearSmoother routingFade;      // 1 = chain, 0 = dry (during a routing change)
    int routingHold = 0;             // samples to stay on dry after the switch

public:
    // True while a routing change is fading (for tests).
    bool isRoutingFading() const noexcept
    {
        return routingHold > 0 || routingFade.isSmoothing() || routingFade.getCurrent() < 1.0f;
    }
};

} // namespace mod8
