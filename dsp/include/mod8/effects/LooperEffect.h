#pragma once

#include "mod8/core/Effect.h"
#include "mod8/effects/BufferSource.h"
#include "mod8/effects/EffectUtils.h"
#include "mod8/effects/SliceRepeater.h"

namespace mod8::fx
{

// Looper: loops the audio from the moment it switches on.
// Size (tempo-synced), swing, reverse (off / on / alternate), a fixed pitch
// step per repeat that wraps at a range, amp, grid retrigger and a Trigger
// control that re-samples when it crosses the middle upwards (for LFOs and
// step sequencers).
class LooperEffect final : public Effect
{
public:
    enum Param
    {
        RateSetP, Size, Swing, Reverse, PitchStep, PitchRange, Amp, Retrigger, Trigger, Source, NumParams
    };

    const char* typeId() const noexcept override { return "mod8.looper"; }
    const char* displayName() const noexcept override { return "Looper"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;
    void valueText (size_t p, float norm, char* buf, size_t size) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void onActivate (const ProcessContext& ctx) noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    bool usesActivationThreshold() const noexcept override { return true; }
    bool readsHistory() const noexcept override { return true; }

private:
    void capture (const ProcessContext& ctx, int i) noexcept;

    SliceRepeater repeater;
    BufferSource source;
    bool activatePending = false;
    double lastRetriggerCell = -1.0;
    float lastTrigger = 0.0f;
    float pitchAccumulator = 0.0f;
};

} // namespace mod8::fx
