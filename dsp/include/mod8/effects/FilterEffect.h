#pragma once

#include "mod8/core/Effect.h"
#include "mod8/core/Oversampler2x.h"

#include <array>

namespace mod8::fx
{

// Multimode filter: LP/HP/BP at 12 and 24 dB/oct (state-variable, TPT),
// plus a 24 dB ladder type. Drive stage before the filter (2x oversampled
// in Quality mode). Resonance never self-oscillates (spec).
class FilterEffect final : public Effect
{
public:
    enum Param
    {
        Type, Cutoff, Resonance, Drive, NumParams
    };
    enum class FilterType
    {
        LP12, LP24, HP12, HP24, BP12, BP24, Ladder24
    };

    const char* typeId() const noexcept override { return "mod8.filter"; }
    const char* displayName() const noexcept override { return "Filter"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    int latencySamples() const noexcept override { return quality == QualityMode::Quality ? Oversampler2x::kLatency : 0; }

private:
    struct Svf
    {
        double ic1 = 0.0, ic2 = 0.0;
        void reset() noexcept { ic1 = ic2 = 0.0; }
        // Returns low, band, high via references.
        void tick (double x, double g, double k, double& lp, double& bp, double& hp) noexcept;
    };

    struct Ladder
    {
        std::array<double, 4> s {};
        void reset() noexcept { s.fill (0.0); }
        double tick (double x, double g, double k) noexcept;
    };

    struct Channel
    {
        Svf a, b;
        Ladder ladder;
        void reset() noexcept
        {
            a.reset();
            b.reset();
            ladder.reset();
        }
    };

    double sampleRate = 48000.0;
    QualityMode quality = QualityMode::Live;
    std::array<Channel, kNumChannels> channels;
    Oversampler2x oversampler;
    double lastLogCutoff = -1.0;
};

} // namespace mod8::fx
