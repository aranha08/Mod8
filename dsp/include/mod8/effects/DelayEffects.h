#pragma once

#include "mod8/core/Effect.h"
#include "mod8/core/Smoother.h"
#include "mod8/effects/DspBlocks.h"

#include <array>

namespace mod8::fx
{

// Dub delay with pitch and filter in the echo path (Turnado / Stutter Edit
// style). The input can be gated so only part of the music enters the
// delay (once, 1-on-3-off, or alternating, per 1/4, 1/8 or 1/16).
// The filter cutoff can stay fixed, follow the pitch, or move against it.
// Feedback is soft-saturated, so 100% sustains without blowing up.
class PitchDubDelay final : public Effect
{
public:
    enum Param
    {
        TimeMode, TimeL, TimeR, Link, TimeLms, TimeRms, Feedback, InputGate, Pitch,
        FilterType, FilterFollow, Cutoff, Resonance, PingPong, NumParams
    };

    const char* typeId() const noexcept override { return "mod8.delay.dub"; }
    const char* displayName() const noexcept override { return "Pitch Dub Delay"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void onActivate (const ProcessContext&) noexcept override { gateElapsed = 0.0; }
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 30.0; }
    double silenceWindowSeconds() const noexcept override { return silenceWindow; }

private:
    struct Svf
    {
        double ic1 = 0.0, ic2 = 0.0;
    };

    double sampleRate = 48000.0;
    SincInterpolator sinc;
    std::array<RingBuffer, 2> lines;
    std::array<PitchHeads, 2> heads;
    std::array<OnePoleSmoother, 2> time;
    std::array<Svf, 2> filters {};
    std::array<float, 2> lastOut {};
    double gateGain = 1.0, gateElapsed = 0.0;
    double silenceWindow = 1.0;
    bool first = true;
};

// Reverse delay: the input is cut into chunks of the delay time, and each
// chunk is played backwards while the next one records. Separate L/R times,
// fades at the chunk edges, feedback.
class ReverseDelay final : public Effect
{
public:
    enum Param
    {
        TimeMode, TimeL, TimeR, Link, TimeLms, TimeRms, Fade, Feedback, NumParams
    };

    const char* typeId() const noexcept override { return "mod8.delay.reverse"; }
    const char* displayName() const noexcept override { return "Reverse Delay"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 20.0; }
    double silenceWindowSeconds() const noexcept override { return silenceWindow; }

private:
    double sampleRate = 48000.0;
    std::array<RingBuffer, 2> lines;
    std::array<int64_t, 2> chunk {}, pos {};
    std::array<float, 2> lastOut {};
    double silenceWindow = 1.0;
};

} // namespace mod8::fx
