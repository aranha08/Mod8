#pragma once

#include "mod8/core/Effect.h"
#include "mod8/core/Smoother.h"
#include "mod8/effects/DspBlocks.h"
#include "mod8/effects/InternalLfo.h"

#include <array>

namespace mod8::fx
{

// Flanger with its own LFO. Normal mode: input + swept delay (0.5-20 ms).
// Through-zero mode: a fixed reference delay + a swept delay that passes
// through it (the deep "tape flange" cancellation). Feedback is bipolar:
// negative = inverted (softer, hollow). Tone in the feedback loop: negative
// = low-pass, positive = high-pass.
class FlangerEffect final : public Effect
{
public:
    enum Param
    {
        Mode, Delay, Depth, RateMode, RateSync, RateHz, Wave, StereoPhase, Feedback, Tone, NumParams
    };

    const char* typeId() const noexcept override { return "mod8.flanger"; }
    const char* displayName() const noexcept override { return "Flanger"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 1.0; }

    static constexpr double kReferenceMs = 3.0; // through-zero reference delay

private:
    double sampleRate = 48000.0;
    SincInterpolator sinc;
    std::array<RingBuffer, 2> lines;
    std::array<double, 2> toneState {}, lastWet {};
    InternalLfo lfo;
    OnePoleSmoother delaySmooth;
    std::array<double, 2> sweptSmooth {}; // samples
    bool first = true;
};

// Phaser: 2-12 first-order all-pass stages around a centre frequency swept
// by its own LFO, bipolar (inverted) feedback, stereo phase offset.
class PhaserEffect final : public Effect
{
public:
    enum Param
    {
        Stages, Center, Depth, RateMode, RateSync, RateHz, Wave, StereoPhase, Feedback, NumParams
    };
    static constexpr int kMaxStages = 12;

    const char* typeId() const noexcept override { return "mod8.phaser"; }
    const char* displayName() const noexcept override { return "Phaser"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 0.5; }

private:
    double sampleRate = 48000.0;
    std::array<std::array<double, kMaxStages>, 2> x1 {}, y1 {};
    std::array<double, 2> lastWet {};
    InternalLfo lfo;
};

// Chorus: Classic (2 voices, opposite LFO phases, panned L/R) or Wide
// (3-6 voices with spread phases, slightly detuned rates, panned across the
// stereo field). Voices read a mono sum; the dry stereo image is kept.
class ChorusEffect final : public Effect
{
public:
    enum Param
    {
        Mode, Voices, Delay, Depth, RateMode, RateSync, RateHz, Wave, Spread, Feedback, NumParams
    };
    static constexpr int kMaxVoices = 6;

    const char* typeId() const noexcept override { return "mod8.chorus"; }
    const char* displayName() const noexcept override { return "Chorus"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 1.0; }

private:
    double sampleRate = 48000.0;
    SincInterpolator sinc;
    RingBuffer line;
    InternalLfo lfo;
    std::array<double, kMaxVoices> delaySmooth {}; // samples, < 0 = not set yet
    float lastWet = 0.0f;
};

} // namespace mod8::fx
