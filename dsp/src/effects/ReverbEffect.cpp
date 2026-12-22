#include "mod8/effects/ReverbEffect.h"

#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

namespace
{
const char* const kModeNames[] = { "Room", "Chamber", "Hall", "Plate", "Ambient", "Shimmer" };
const char* const kIntervalNames[] = { "-12", "+5", "+7", "+12", "+19", "+24" };
constexpr float kIntervals[] = { -12.0f, 5.0f, 7.0f, 12.0f, 19.0f, 24.0f };
const char* const kOffOn[] = { "Off", "On" };

struct Profile
{
    double longestMs;   // longest tank line at size 100%
    float diffusion;    // input all-pass coefficient
    float dampBias;     // added to the Damping control
    float modMs;        // line modulation depth at Modulation 100%
    float modRateHz;
    float shimmerBoost; // shimmer feedback scale
};

constexpr Profile kProfiles[] = {
    { 38.0, 0.62f, 0.15f, 0.12f, 0.50f, 0.6f },  // Room
    { 58.0, 0.70f, 0.08f, 0.20f, 0.40f, 0.6f },  // Chamber
    { 98.0, 0.72f, 0.00f, 0.35f, 0.30f, 0.6f },  // Hall
    { 48.0, 0.82f, -0.15f, 0.25f, 0.70f, 0.6f }, // Plate
    { 160.0, 0.76f, 0.00f, 0.80f, 0.20f, 0.7f }, // Ambient
    { 135.0, 0.75f, -0.10f, 0.60f, 0.25f, 1.0f } // Shimmer
};

constexpr double kRelativeLengths[ReverbEffect::kLines] = { 1.0, 0.9311, 0.8476, 0.7697, 0.6908, 0.6131, 0.5420, 0.4783 };
constexpr double kLfoRates[ReverbEffect::kLines] = { 1.0, 1.31, 0.77, 1.53, 0.89, 1.17, 0.63, 1.41 };
constexpr double kDiffuserMs[2][4] = { { 4.77, 3.59, 12.73, 9.30 }, { 4.97, 3.73, 12.03, 9.61 } };
constexpr double kMaxPreDelayMs = 250.0;
constexpr float kOutputScale = 0.45f;
// The tank loses a little energy beyond the loop gain (interpolation,
// diffusion); measured RT60 is ~15% short without this correction.
constexpr double kDecayCalibration = 1.15;
constexpr float kShimmerInject = 0.12f, kShimmerOut = 0.12f;

std::array<ParamDesc, ReverbEffect::NumParams> makeParams()
{
    std::array<ParamDesc, ReverbEffect::NumParams> d {};
    d[ReverbEffect::Mode] = { "mode", "Mode", 0.0f, 5.0f, 2.0f, 1.0f, 6, "", kModeNames };
    d[ReverbEffect::Size] = { "size", "Size", 0.0f, 1.0f, 0.6f };
    d[ReverbEffect::Decay] = { "decay", "Decay", 0.1f, 20.0f, 2.5f, 1.0f, 0, "s", nullptr, true };
    d[ReverbEffect::PreDelay] = { "predelay", "Pre-Delay", 0.0f, (float) kMaxPreDelayMs, 10.0f, 2.0f, 0, "ms" };
    d[ReverbEffect::Damping] = { "damping", "Damping", 0.0f, 1.0f, 0.4f };
    d[ReverbEffect::LowCut] = { "lowcut", "Low Cut", 20.0f, 1000.0f, 80.0f, 1.0f, 0, "Hz", nullptr, true };
    d[ReverbEffect::HighCut] = { "highcut", "High Cut", 1000.0f, 20000.0f, 12000.0f, 1.0f, 0, "Hz", nullptr, true };
    d[ReverbEffect::Width] = { "width", "Width", 0.0f, 1.0f, 1.0f };
    d[ReverbEffect::Modulation] = { "mod", "Modulation", 0.0f, 1.0f, 0.3f };
    d[ReverbEffect::ShimmerAmount] = { "shimmer", "Shimmer", 0.0f, 1.0f, 0.0f };
    d[ReverbEffect::ShimmerInterval] = { "interval", "Shimmer Interval", 0.0f, 5.0f, 3.0f, 1.0f, 6, "st", kIntervalNames };
    d[ReverbEffect::Freeze] = { "freeze", "Freeze", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kOffOn };
    return d;
}
const auto kParams = makeParams();
} // namespace

std::span<const ParamDesc> ReverbEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

float ReverbEffect::defaultMacroAmount (size_t p) const noexcept
{
    if (p == Decay) return 0.25f;
    if (p == Size) return 0.2f;
    return 0.0f;
}

void ReverbEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    shimmerSinc.prepare (16);

    for (auto& p : preDelay)
        p.allocate ((int) std::ceil (kMaxPreDelayMs * 0.001 * sampleRate) + 8);
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < 4; ++k)
        {
            auto& ap = diffusers[(size_t) c][(size_t) k];
            ap.delay = std::max (2, (int) std::lround (kDiffuserMs[c][k] * 0.001 * sampleRate));
            ap.buf.allocate (ap.delay + 4);
        }

    const int maxLine = (int) std::ceil ((160.0 + 2.0) * 0.001 * sampleRate) + 8;
    for (auto& l : lines)
        l.allocate (maxLine);

    shimmerBuf.allocate ((int) (0.1 * sampleRate));
    shimmerHeads.setWindow (0.05 * sampleRate);

    inputGain.prepare (sampleRate, 0.05);
    freezeAmount.prepare (sampleRate, 0.05);
    preDelaySmoother.prepare (sampleRate, 0.05);
    reset();
}

void ReverbEffect::reset() noexcept
{
    for (auto& p : preDelay)
        p.clear();
    for (auto& side : diffusers)
        for (auto& ap : side)
            ap.buf.clear();
    for (auto& l : lines)
        l.clear();
    for (auto& f : lowCut)
        f.reset();
    for (auto& f : highCut)
        f.reset();
    damp.fill (0.0);
    for (int i = 0; i < kLines; ++i)
        lfoPhase[(size_t) i] = (double) i / kLines;
    shimmerBuf.clear();
    shimmerHeads.reset();
    shimmerFeed = 0.0f;
    inputGain.setCurrentAndTarget (1.0f);
    freezeAmount.setCurrentAndTarget (0.0f);
    lastLowCut = lastHighCut = -1.0f;
    first = true;
}

void ReverbEffect::process (const StereoBlock& io, const float* p, const ProcessContext&) noexcept
{
    const Profile& prof = kProfiles[kParams[Mode].toIndex (p[Mode])];
    const float size = kParams[Size].fromNormalised (p[Size]);
    const double rt60 = kParams[Decay].fromNormalised (p[Decay]);
    const double preDelaySamples = kParams[PreDelay].fromNormalised (p[PreDelay]) * 0.001 * sampleRate;
    const float dampAmount = std::clamp (kParams[Damping].fromNormalised (p[Damping]) + prof.dampBias, 0.0f, 1.0f);
    const float lowCutHz = kParams[LowCut].fromNormalised (p[LowCut]);
    const float highCutHz = kParams[HighCut].fromNormalised (p[HighCut]);
    const float width = kParams[Width].fromNormalised (p[Width]);
    const double modDepth = kParams[Modulation].fromNormalised (p[Modulation]) * prof.modMs * 0.001 * sampleRate;
    // Shimmer is its own mode: the Shimmer controls only act there.
    const bool shimmerMode = (ReverbMode) kParams[Mode].toIndex (p[Mode]) == ReverbMode::Shimmer;
    const float shimmer = shimmerMode ? kParams[ShimmerAmount].fromNormalised (p[ShimmerAmount]) : 0.0f;
    const double shimmerRatio = std::pow (2.0, kIntervals[kParams[ShimmerInterval].toIndex (p[ShimmerInterval])] / 12.0);
    const bool freeze = kParams[Freeze].toIndex (p[Freeze]) == 1;

    if (lowCutHz != lastLowCut)
    {
        for (auto& f : lowCut)
            f.setCoefficients (Biquad::highPass (sampleRate, lowCutHz));
        lastLowCut = lowCutHz;
    }
    if (highCutHz != lastHighCut)
    {
        for (auto& f : highCut)
            f.setCoefficients (Biquad::lowPass (sampleRate, highCutHz));
        lastHighCut = highCutHz;
    }

    const double longest = prof.longestMs * (0.3 + 0.7 * size) * 0.001 * sampleRate;
    if (first)
    {
        for (int k = 0; k < kLines; ++k)
            lengthSmoothed[(size_t) k] = longest * kRelativeLengths[k];
        preDelaySmoother.reset (preDelaySamples);
        first = false;
    }

    const double dampCutoff = 20000.0 * std::pow (0.03, (double) dampAmount);
    const double dampCoef = std::exp (-2.0 * kPi * std::min (dampCutoff, sampleRate * 0.45) / sampleRate);
    const double lengthCoef = std::exp (-1.0 / (0.1 * sampleRate)); // size glides over ~100 ms

    // Per-line loop gain for the RT60 (once per block).
    double lineGain[kLines];
    for (int k = 0; k < kLines; ++k)
        lineGain[k] = std::pow (10.0, -3.0 * (lengthSmoothed[(size_t) k] + modDepth) / (rt60 * kDecayCalibration * sampleRate));

    inputGain.setTarget (freeze ? 0.0f : 1.0f);
    freezeAmount.setTarget (freeze ? 1.0f : 0.0f);

    for (int i = 0; i < io.numSamples; ++i)
    {
        const float fz = freezeAmount.next();
        const float inG = inputGain.next();

        // ---- input: pre-delay, low cut, diffusion
        float in[2];
        const double pd = preDelaySmoother.process (preDelaySamples);
        for (int c = 0; c < 2; ++c)
        {
            preDelay[(size_t) c].push (io.ch[c][i]);
            float x = pd < 1.0 ? preDelay[(size_t) c].at (0) : preDelay[(size_t) c].readHermite (pd);
            x = (float) lowCut[(size_t) c].process (x);
            for (auto& ap : diffusers[(size_t) c])
                x = ap.process (x, prof.diffusion);
            in[c] = x * inG * 0.5f;
        }

        // ---- tank
        double outs[kLines];
        double sum = 0.0;
        for (int k = 0; k < kLines; ++k)
        {
            auto& len = lengthSmoothed[(size_t) k];
            len = longest * kRelativeLengths[k] + lengthCoef * (len - longest * kRelativeLengths[k]);

            lfoPhase[(size_t) k] += prof.modRateHz * kLfoRates[k] / sampleRate;
            lfoPhase[(size_t) k] -= std::floor (lfoPhase[(size_t) k]);
            const double d = len + modDepth * (1.0 + std::sin (2.0 * kPi * lfoPhase[(size_t) k]));

            double o = lines[(size_t) k].readHermite (d - 1.0);

            // Damping (one-pole low-pass), bypassed when frozen.
            const double c = dampCoef * (1.0 - fz);
            damp[(size_t) k] = o + c * (damp[(size_t) k] - o);
            o = damp[(size_t) k];

            // RT60: -60 dB after rt60 seconds; unity when frozen.
            const double g = lineGain[k];
            o *= g + (1.0 - g) * fz;

            outs[k] = o;
            sum += o;
        }

        const double householder = sum * (2.0 / kLines);
        const float inject = shimmerFeed * kShimmerInject * (1.0f - 0.7f * fz);
        float wetL = 0.0f, wetR = 0.0f;
        for (int k = 0; k < kLines; ++k)
        {
            const double fed = outs[k] - householder + in[k & 1] + inject;
            lines[(size_t) k].push ((float) fed);
            const float sign = ((k >> 1) & 1) ? -1.0f : 1.0f;
            if (k & 1)
                wetR += sign * (float) outs[k];
            else
                wetL += sign * (float) outs[k];
        }

        // ---- shimmer: pitch-shifted tank output fed back in
        float shimmerOut = 0.0f;
        shimmerBuf.push (0.5f * (wetL + wetR));
        if (shimmer > 0.0f)
        {
            shimmerOut = shimmerHeads.read (shimmerBuf, shimmerSinc, 8.0, shimmerRatio);
            shimmerFeed = std::tanh (shimmerOut * shimmer * prof.shimmerBoost);
        }
        else
        {
            shimmerFeed = 0.0f;
        }

        wetL = (wetL + shimmerOut * shimmer * kShimmerOut) * kOutputScale;
        wetR = (wetR + shimmerOut * shimmer * kShimmerOut) * kOutputScale;

        // ---- width and high cut
        const float mid = 0.5f * (wetL + wetR), side = 0.5f * (wetL - wetR) * width;
        io.ch[0][i] = (float) highCut[0].process (mid + side);
        io.ch[1][i] = (float) highCut[1].process (mid - side);
    }
}

} // namespace mod8::fx
