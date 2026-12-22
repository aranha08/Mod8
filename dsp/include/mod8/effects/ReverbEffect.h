#pragma once

#include "mod8/core/Biquad.h"
#include "mod8/core/Effect.h"
#include "mod8/core/Smoother.h"
#include "mod8/effects/DspBlocks.h"

#include <array>

namespace mod8::fx
{

// Multi-mode algorithmic reverb.
//
// Pre-delay -> low cut -> 4 diffusion all-passes per side -> 8-line
// feedback delay network (Householder matrix, modulated lines, damping in
// the loop) -> width -> high cut. Decay 0.1 .. 20 s (RT60).
// Shimmer: a pitch shifter on the tank output fed back into the tank
// (amount + interval), available in every mode. Freeze holds the tank
// forever (input muted, no loss).
class ReverbEffect final : public Effect
{
public:
    enum Param
    {
        Mode, Size, Decay, PreDelay, Damping, LowCut, HighCut, Width, Modulation,
        ShimmerAmount, ShimmerInterval, Freeze, NumParams
    };
    enum class ReverbMode
    {
        Room, Chamber, Hall, Plate, Ambient, Shimmer
    };
    static constexpr int kLines = 8;

    const char* typeId() const noexcept override { return "mod8.reverb"; }
    const char* displayName() const noexcept override { return "Reverb"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 25.0; }
    double silenceWindowSeconds() const noexcept override { return 0.3; }

private:
    struct Allpass
    {
        RingBuffer buf;
        int delay = 100;
        float process (float x, float g) noexcept
        {
            const float d = buf.at (delay - 1);
            const float v = x + g * d;
            buf.push (v);
            return d - g * v;
        }
    };

    double sampleRate = 48000.0;
    SincInterpolator shimmerSinc;

    std::array<RingBuffer, 2> preDelay;
    std::array<Biquad, 2> lowCut, highCut;
    std::array<std::array<Allpass, 4>, 2> diffusers;

    std::array<RingBuffer, kLines> lines;
    std::array<double, kLines> damp {};
    std::array<double, kLines> lfoPhase {};
    std::array<double, kLines> lengthSmoothed {};

    RingBuffer shimmerBuf;
    PitchHeads shimmerHeads;
    float shimmerFeed = 0.0f;

    LinearSmoother inputGain, freezeAmount;
    OnePoleSmoother preDelaySmoother;
    float lastLowCut = -1.0f, lastHighCut = -1.0f;
    bool first = true;
};

} // namespace mod8::fx
