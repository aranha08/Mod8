#pragma once

#include "mod8/core/Effect.h"
#include "mod8/effects/BufferSource.h"
#include "mod8/effects/EffectUtils.h"
#include "mod8/effects/SliceRepeater.h"

namespace mod8::fx
{

// Transient looper (Turnado "Reactor" style, Freeze mode): passes the input
// until it detects a hit, then loops a slice starting at that hit until the
// next hit (at least one Hold length later).
//  - Sensitivity: how easily a hit is detected
//  - Hold: slice length (tempo-synced)
//  - Speed: loop subdivision (1, 1/2, 1/4, 1/8 of the slice) -> stutter rolls
//  - Pitch: playback pitch of the repeats (+-12 st)
//  - Decay: each repeat a bit quieter (0 = no decay)
class TransientLooperEffect final : public Effect
{
public:
    enum Param
    {
        Sensitivity, Hold, Speed, Pitch, Decay, Source, NumParams
    };

    const char* typeId() const noexcept override { return "mod8.transientlooper"; }
    const char* displayName() const noexcept override { return "Transient Looper"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Sensitivity ? 0.5f : 0.0f; }

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    bool readsHistory() const noexcept override { return true; }

    int triggerCount() const noexcept { return triggers; }

private:
    double sampleRate = 48000.0;
    BufferSource source;
    SliceRepeater repeater;
    double fastEnv = 0.0, slowEnv = 0.0;
    double holdOff = 0.0;      // samples until another hit may trigger
    float gain = 1.0f;         // decay per repeat
    float mixToLoop = 0.0f;    // 0 = dry input, 1 = loop (5 ms switch)
    int lastRepeat = 0;
    int triggers = 0;
};

} // namespace mod8::fx
