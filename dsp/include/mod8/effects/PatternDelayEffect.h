#pragma once

#include "mod8/core/Effect.h"
#include "mod8/core/Smoother.h"
#include "mod8/effects/DspBlocks.h"

#include <array>

namespace mod8::fx
{

// Eight delay taps whose timing, pitch, pan and level follow one of 16
// patterns. Time is tempo-synced or free (ms). Amount scales the pattern's
// pitch, Decay how fast later taps fade, Taps plays all / every 2nd / every
// 3rd tap, Feedback sends the last tap back into the input.
class PatternDelayEffect final : public Effect
{
public:
    enum Param
    {
        TimeMode, TimeSync, TimeMs, Pattern, Amount, Decay, Taps, Feedback, NumParams
    };

    static constexpr int kNumTaps = 8;
    static constexpr int kNumPatterns = 16;

    struct Tap
    {
        float time;  // in units of the delay time
        float semis; // at Amount = 100%
        float pan;   // -1..1
        float level; // 0..1
    };
    struct PatternDef
    {
        const char* name;
        std::array<Tap, kNumTaps> taps;
    };
    static const std::array<PatternDef, kNumPatterns>& patterns() noexcept;

    const char* typeId() const noexcept override { return "mod8.delay.pattern"; }
    const char* displayName() const noexcept override { return "Pattern Delay"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 30.0; }
    double silenceWindowSeconds() const noexcept override { return silenceWindow; }

private:
    double sampleRate = 48000.0;
    SincInterpolator sinc;
    std::array<RingBuffer, 2> lines;
    std::array<std::array<PitchHeads, kNumTaps>, 2> heads;
    OnePoleSmoother timeSmoother; // delay unit in samples
    std::array<float, kNumTaps> tapGains {};
    std::array<float, 2> feedbackSample {};
    double silenceWindow = 1.0;
    bool first = true;
};

} // namespace mod8::fx
