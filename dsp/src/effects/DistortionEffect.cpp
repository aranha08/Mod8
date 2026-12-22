#include "mod8/effects/DistortionEffect.h"

#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

namespace
{
const char* const kCurveNames[] = { "Soft Clip", "Hard Clip", "Tube", "Tape", "Diode", "Foldback", "Sine Fold",
                                    "Rectify Half", "Rectify Full", "Bit", "Asymmetric", "Fuzz" };
const char* const kFilterNames[] = { "Off", "Low-pass", "High-pass", "Band-pass" };

std::array<ParamDesc, DistortionEffect::NumParams> makeParams()
{
    using P = DistortionEffect;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::Curve] = { "curve", "Curve", 0.0f, 11.0f, 0.0f, 1.0f, 12, "", kCurveNames };
    d[P::Drive] = { "drive", "Drive", 0.0f, 48.0f, 12.0f, 1.0f, 0, "dB" };
    d[P::Bias] = { "bias", "Bias", -1.0f, 1.0f, 0.0f };
    d[P::PostFilter] = { "filter", "Post Filter", 0.0f, 3.0f, 0.0f, 1.0f, 4, "", kFilterNames };
    d[P::Cutoff] = { "cutoff", "Cutoff", 20.0f, 20000.0f, 8000.0f, 1.0f, 0, "Hz", nullptr, true };
    d[P::Resonance] = { "reso", "Resonance", 0.0f, 1.0f, 0.1f };
    d[P::Output] = { "output", "Output", -24.0f, 12.0f, 0.0f, 1.0f, 0, "dB" };
    return d;
}
const auto kParams = makeParams();
} // namespace

std::span<const ParamDesc> DistortionEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

float DistortionEffect::shape (CurveType c, float x) noexcept
{
    switch (c)
    {
        case CurveType::SoftClip: return std::tanh (x);
        case CurveType::HardClip: return std::clamp (x, -1.0f, 1.0f);
        case CurveType::Tube:
            // Asymmetric exponential: positive side saturates earlier.
            return x >= 0.0f ? 1.0f - std::exp (-x) : -(1.0f - std::exp (1.2f * x)) / 1.2f;
        case CurveType::Tape: return 0.63661977f * std::atan (1.5707963f * x);
        case CurveType::Diode:
            // Conducts hard one way, stays soft the other.
            return x >= 0.0f ? 1.0f - std::exp (-1.5f * x) : std::tanh (0.35f * x);
        case CurveType::Foldback:
        {
            // Triangle fold: identity inside +-1, folds back outside.
            float t = (x + 1.0f) * 0.25f;
            t -= std::floor (t);
            return -(4.0f * std::abs (t - 0.5f) - 1.0f);
        }
        case CurveType::SineFold: return std::sin (1.5707963f * x);
        case CurveType::RectifyHalf: return std::tanh (std::max (0.0f, x));
        case CurveType::RectifyFull: return std::tanh (std::abs (x));
        case CurveType::Bit: return std::round (std::tanh (x) * 6.0f) / 6.0f;
        case CurveType::Asymmetric: return x >= 0.0f ? std::tanh (x) : 0.5f * std::tanh (2.0f * x);
        case CurveType::Fuzz:
        {
            // Hard exponential clip around a shifted operating point: the
            // uneven duty cycle at high drive gives fuzz its even harmonics.
            auto g = [] (float v) { const float y = 1.0f - std::exp (-3.0f * std::abs (v)); return v >= 0.0f ? y : -y; };
            constexpr float offset = 0.25f;
            const float g0 = 1.0f - std::exp (-3.0f * offset);
            return (g (x + offset) - g0) / (1.0f + g0);
        }
    }
    return x;
}

void DistortionEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    quality = info.quality;
    reset();
}

void DistortionEffect::reset() noexcept
{
    oversampler.reset();
    channels = {};
}

void DistortionEffect::process (const StereoBlock& io, const float* p, const ProcessContext&) noexcept
{
    const auto curve = (CurveType) kParams[Curve].toIndex (p[Curve]);
    const float g = dbToGain (kParams[Drive].fromNormalised (p[Drive]));
    const float bias = 0.5f * kParams[Bias].fromNormalised (p[Bias]);
    // Removes the static offset the bias itself would produce at the output.
    const float biasOffset = shape (curve, bias);
    // Rough level compensation: driven curves settle near full scale.
    const float makeup = dbToGain (kParams[Output].fromNormalised (p[Output])) / std::sqrt (g);
    const int filterType = kParams[PostFilter].toIndex (p[PostFilter]);

    const double fc = std::min ((double) kParams[Cutoff].fromNormalised (p[Cutoff]), sampleRate * 0.49);
    const double gc = std::tan (kPi * fc / sampleRate);
    const double k = 1.0 / (0.7071 + 6.0 * kParams[Resonance].fromNormalised (p[Resonance]));
    const double a1 = 1.0 / (1.0 + gc * (gc + k)), a2 = gc * a1, a3 = gc * a2;
    const double dcCoef = 1.0 - 2.0 * kPi * 10.0 / sampleRate; // 10 Hz DC blocker

    auto shaper = [&] (float x) { return shape (curve, g * x + bias) - biasOffset; };

    for (int c = 0; c < 2; ++c)
    {
        Channel& ch = channels[(size_t) c];
        for (int i = 0; i < io.numSamples; ++i)
        {
            const float x = io.ch[c][i];
            double y = quality == QualityMode::Quality ? oversampler.process (c, x, shaper) : shaper (x);

            // DC blocker (bias and rectifying curves create offset).
            const double dc = y - ch.dcX + dcCoef * ch.dcY;
            ch.dcX = y;
            ch.dcY = std::abs (dc) < 1e-30 ? 0.0 : dc;
            y = dc;

            if (filterType != 0)
            {
                const double v3 = y - ch.ic2;
                const double v1 = a1 * ch.ic1 + a2 * v3;
                const double v2 = ch.ic2 + a2 * ch.ic1 + a3 * v3;
                ch.ic1 = 2.0 * v1 - ch.ic1;
                ch.ic2 = 2.0 * v2 - ch.ic2;
                y = filterType == 1 ? v2 : (filterType == 2 ? y - k * v1 - v2 : v1 * k);
            }
            io.ch[c][i] = (float) (y * makeup);
        }
    }
}

} // namespace mod8::fx
