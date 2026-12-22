#pragma once

#include "mod8/core/AudioBlock.h"
#include "mod8/core/DelayLine.h"
#include "mod8/core/Effect.h"
#include "mod8/core/Smoother.h"
#include "mod8/core/SpscQueue.h"
#include "mod8/engine/SlotSettings.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace mod8
{

// One of the 8 effect slots.
//
// Responsibilities:
//  - switch its effect on/off from the main knob (exactly 0 = bypassed,
//    zero effect CPU), honouring the activation threshold and Key Sync for
//    both start and stop
//  - Cut or RingOut tails when switched off
//  - evaluate base + macro + modulation per parameter, smoothed
//  - crossfade when the effect type is swapped
//  - linear dry/wet mix
//  - pad its output to a fixed latency (0 in Live, budget in Quality) so
//    every path through the plugin stays phase-aligned
class Slot
{
public:
    Slot() = default;
    ~Slot();
    Slot (const Slot&) = delete;
    Slot& operator= (const Slot&) = delete;

    // Audio must be stopped. Re-prepares any loaded effect.
    void prepare (double sampleRate, QualityMode mode, int latencyBudget);
    int getLatency() const noexcept { return latency; }
    PrepareInfo makePrepareInfo() const noexcept;

    // ----- message thread -----
    // Takes ownership. `fx` must already be prepared with makePrepareInfo();
    // nullptr empties the slot. Latest wins: a request the audio thread has
    // not picked up yet is replaced (and deleted here), so any number of
    // changes while audio is not running is safe (round 20).
    void requestEffect (Effect* fx) noexcept;
    // Effects the audio thread no longer uses; caller deletes them.
    bool popRetired (Effect*& fx) noexcept { return retired.pop (fx); }
    // Only while audio is stopped (e.g. before the first prepare).
    void setEffectDirect (Effect* fx);

    // ----- audio thread -----
    // `upstreamLag`: samples of latency between the plugin input and this
    // slot's input (so history-reading effects can line up).
    // `forceOff`: host stopped; effect stops (tails ring out).
    void process (const StereoBlock& io, float knob, const SlotSettings& settings,
                  const TransportInfo& transport, const HistoryBuffer& history,
                  int64_t blockStartIndex, int upstreamLag, bool forceOff,
                  const float* modOffsets = nullptr) noexcept;

    // Solo elsewhere: the slot passes its input through (latency-aligned)
    // while the effect keeps running, so un-soloing is seamless. Faded.
    void setSoloMuted (bool muted) noexcept { soloPass.setTarget (muted ? 1.0f : 0.0f); }

    // Increments every time the slot switches on (LFO retrigger).
    uint32_t getActivationCount() const noexcept { return activationCount; }

    enum class State
    {
        Off,
        Active,
        RingingOut,
        FadingOut
    };
    State getState() const noexcept { return state; }
    bool isWaitingForGrid() const noexcept { return pendingSamples >= 0; }

    // ---- GUI read-outs (any thread, relaxed)
    // Normalised parameter values as the effect hears them (base + macro +
    // modulation), and whether the slot is currently producing its effect.
    float getLiveValue (int p) const noexcept { return liveValues[(size_t) p].load (std::memory_order_relaxed); }
    bool isAudible() const noexcept { return audible.load (std::memory_order_relaxed); }
    const Effect* getEffect() const noexcept { return lanes[(size_t) current].fx; }

private:
    struct Lane
    {
        Effect* fx = nullptr;
        std::array<LinearSmoother, kMaxParamsPerEffect> smoothers;
        std::array<float, kMaxParamsPerEffect> values {};
        StereoDelay pad;      // pads the effect's own latency up to the slot latency
        StereoBuffer buffer;  // wet scratch
        bool frozenParams = false; // outgoing lane keeps its last params
    };

    void handleInbox (const SlotSettings* s) noexcept;
    void retire (Effect* fx) noexcept;
    void startLane (Lane& lane, bool snapParams) noexcept;
    void updateParams (Lane& lane, float knob, const SlotSettings& s, int samples, bool snap) noexcept;
    bool wantsOn (float knob, const SlotSettings& s, bool forceOff) const noexcept;
    void processChunk (const StereoBlock& io, float knob, const SlotSettings& s,
                       const ProcessContext& ctx) noexcept;
    void activate (const ProcessContext& ctx, const SlotSettings& s, float knob) noexcept;
    void deactivate (const SlotSettings& s, bool forceRingOut) noexcept;
    void finishOff() noexcept;

    double sampleRate = 48000.0;
    QualityMode quality = QualityMode::Live;
    int latency = 0;

    std::array<Lane, 2> lanes;
    int current = 0;
    bool crossfading = false;
    LinearSmoother swapFade;   // 0 -> 1 = old -> new
    bool activateLane = false; // the current effect still has to hear that it is on

    State state = State::Off;
    uint32_t activationCount = 0;
    std::array<std::atomic<float>, kMaxParamsPerEffect> liveValues {};
    std::atomic<bool> audible { false };
    const float* mod = nullptr; // modulation offsets for the current call
    int64_t pendingSamples = -1; // >= 0 while waiting for the Key Sync grid
    bool pendingOn = false;
    bool pendingForceRingOut = false;

    LinearSmoother dryGain, wetGain, inputGain;
    LinearSmoother soloPass; // 0 = normal, 1 = input passes through
    int64_t ringOutElapsed = 0, ringOutSilent = 0, ringOutMax = 0;

    StereoDelay dryDelay;
    StereoBuffer dryBuffer;

    std::atomic<Effect*> mailbox { nullptr }; // nullptr = no request; emptyRequest() = empty the slot
    static Effect* emptyRequest() noexcept;
    Effect* incoming = nullptr; // taken from the mailbox, waiting for its turn (audio thread)
    SpscQueue<Effect*, 32> retired;
};

} // namespace mod8
