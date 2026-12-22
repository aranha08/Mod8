#pragma once

#include "mod8/core/Effect.h"
#include "mod8/core/Oversampler2x.h"

#include <array>

namespace mod8::fx
{

// Single-band distortion with 12 curves, drive, bias (asymmetry -> even
// harmonics), DC blocker, post-filter and output trim. The shaper runs 2x
// oversampled in Quality mode (fixed 15-sample latency, phase-exact).
// A two-band version is planned for later (spec).
class DistortionEffect final : public Effect
{
public:
    enum Param
    {
        Curve, Drive, Bias, PostFilter, Cutoff, Resonance, Output, NumParams
    };
    enum class CurveType
    {
        SoftClip, HardClip, Tube, Tape, Diode, Foldback, SineFold,
        RectifyHalf, RectifyFull, Bit, Asymmetric, Fuzz
    };
    static constexpr int kNumCurves = 12;

    // The raw curve (no drive, bias or makeup), for tests and the GUI.
    static float shape (CurveType c, float x) noexcept;

    const char* typeId() const noexcept override { return "mod8.distortion"; }
    const char* displayName() const noexcept override { return "Distortion"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Drive ? 0.5f : 0.0f; }

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    int latencySamples() const noexcept override { return quality == QualityMode::Quality ? Oversampler2x::kLatency : 0; }

private:
    struct Channel
    {
        double dcX = 0.0, dcY = 0.0;    // DC blocker
        double ic1 = 0.0, ic2 = 0.0;    // post-filter SVF
    };

    double sampleRate = 48000.0;
    QualityMode quality = QualityMode::Live;
    Oversampler2x oversampler;
    std::array<Channel, 2> channels {};
};

} // namespace mod8::fx
