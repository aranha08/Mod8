#pragma once

#include "mod8/core/Effect.h"
#include "mod8/effects/BufferSource.h"
#include "mod8/effects/EffectUtils.h"

#include <array>

namespace mod8::fx
{

// Granular time/pitch effect (Turnado Granulizer style).
//  - Stretch: the play head moves at (1 - Amount) x normal speed
//    (Amount 100% = frozen), grains keep the pitch.
//  - Position: the play head sits Amount x the shared buffer length (1 bar
//    for the Chain source) behind "now" (scrub).
// Grains: size, spacing (Distance), direction (forward / backward /
// ping-pong), pitch, window shape, and Spray (random position + pitch per
// grain). Passes the dry input until the buffer holds the audio it needs.
class GranulizerEffect final : public Effect
{
public:
    enum Param
    {
        Mode, Amount, GrainSize, Distance, Direction, Pitch, Spray, Window, Source, NumParams
    };
    static constexpr int kMaxGrains = 16;

    const char* typeId() const noexcept override { return "mod8.granulizer"; }
    const char* displayName() const noexcept override { return "Granulizer"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Amount ? 0.8f : 0.0f; }

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void onActivate (const ProcessContext& ctx) noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    bool usesActivationThreshold() const noexcept override { return true; }
    bool readsHistory() const noexcept override { return true; }

private:
    struct Grain
    {
        bool active = false;
        double start = 0.0;  // history index at grain time 0
        double speed = 1.0;  // signed: negative = backward
        double length = 1.0; // samples
        double age = 0.0;
    };

    float window (double x, int shape) const noexcept;

    double sampleRate = 48000.0;
    BufferSource source;
    Random rng;
    std::array<Grain, kMaxGrains> grains {};
    int nextGrain = 0;
    double playhead = 0.0;       // stretch mode: history index
    double untilNextGrain = 0.0;
    bool pending = false, backwardToggle = false;
};

} // namespace mod8::fx
