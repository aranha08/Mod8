#include "mod8/effects/TransientLooperEffect.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

namespace
{
// Hold choices: kRates[2] (1/2) .. kRates[14] (1/32).
constexpr int kHoldFirst = 2, kHoldCount = 13;
const char* const kHoldNames[kHoldCount] = { "1/2", "1/4.", "1/2T", "1/4", "1/8.", "1/4T", "1/8",
                                             "1/16.", "1/8T", "1/16", "1/32.", "1/16T", "1/32" };
const char* const kSpeedNames[] = { "1/1", "1/2", "1/4", "1/8" };

std::array<ParamDesc, TransientLooperEffect::NumParams> makeParams()
{
    using P = TransientLooperEffect;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::Sensitivity] = { "sensitivity", "Sensitivity", 0.0f, 1.0f, 0.5f };
    d[P::Hold] = { "hold", "Hold", 0.0f, (float) (kHoldCount - 1), 6.0f, 1.0f, kHoldCount, "", kHoldNames };
    d[P::Speed] = { "speed", "Speed", 0.0f, 3.0f, 0.0f, 1.0f, 4, "", kSpeedNames };
    d[P::Pitch] = { "pitch", "Pitch", -12.0f, 12.0f, 0.0f, 1.0f, 25, "st" };
    d[P::Decay] = { "decay", "Decay", 0.0f, 1.0f, 0.0f };
    d[P::Source] = { "source", "Source", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kSourceNames };
    return d;
}
const auto kParams = makeParams();
} // namespace

std::span<const ParamDesc> TransientLooperEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

void TransientLooperEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    source.prepare (info, 4.0);
    repeater.prepare (info.sampleRate, 4.0);
    reset();
}

void TransientLooperEffect::reset() noexcept
{
    source.reset();
    repeater.reset();
    fastEnv = slowEnv = 0.0;
    holdOff = 0.0;
    gain = 1.0f;
    mixToLoop = 0.0f;
    lastRepeat = 0;
    triggers = 0;
}

void TransientLooperEffect::process (const StereoBlock& io, const float* p, const ProcessContext& hostCtx) noexcept
{
    const ProcessContext ctx = source.resolve (io, hostCtx, kParams[Source].toIndex (p[Source]) == 1);
    const HistoryBuffer& h = *ctx.history;
    repeater.service (h);

    const float sens = kParams[Sensitivity].fromNormalised (p[Sensitivity]);
    // Hit = fast envelope jumps above the slow one by this ratio and is
    // louder than the floor. Higher sensitivity = smaller jump, lower floor.
    const double ratio = 4.0 - 2.8 * sens;                   // 4.0 .. 1.2
    const double floor = std::pow (10.0, (-20.0 - 30.0 * sens) / 20.0); // -20 .. -50 dBFS
    const double holdSamples = rateQuarters (kHoldFirst + kParams[Hold].toIndex (p[Hold]), ctx.transport)
                               * ctx.transport.samplesPerQuarter();
    const double loopLen = holdSamples / (double) (1 << kParams[Speed].toIndex (p[Speed]));
    const double speed = std::pow (2.0, kParams[Pitch].fromNormalised (p[Pitch]) / 12.0);
    const float decay = 1.0f - 0.5f * kParams[Decay].fromNormalised (p[Decay]);

    const double fastCoef = std::exp (-1.0 / (0.001 * sampleRate));
    const double slowAtt = std::exp (-1.0 / (0.030 * sampleRate));
    const double slowRel = std::exp (-1.0 / (0.150 * sampleRate));
    const float switchStep = (float) (1.0 / (0.005 * sampleRate));

    for (int i = 0; i < io.numSamples; ++i)
    {
        const double x = std::max (std::abs ((double) io.ch[0][i]), std::abs ((double) io.ch[1][i]));
        fastEnv = x > fastEnv ? x : x + fastCoef * (fastEnv - x);
        slowEnv = x + (x > slowEnv ? slowAtt : slowRel) * (slowEnv - x);

        if (holdOff > 0.0)
            holdOff -= 1.0;
        else if (fastEnv > floor && fastEnv > ratio * slowEnv + 1e-6)
        {
            // Hit: loop from here.
            repeater.start (h, ctx.blockStartIndex + i);
            gain = 1.0f;
            lastRepeat = 0;
            holdOff = holdSamples;
            ++triggers;
        }

        float l = 0.0f, r = 0.0f;
        if (repeater.isRunning())
        {
            if (repeater.needsRepeat())
            {
                if (repeater.repeatCount() > lastRepeat)
                    gain *= decay;
                lastRepeat = repeater.repeatCount();
                SliceRepeater::Repeat rep;
                rep.length = loopLen;
                rep.speed = speed;
                rep.gain = gain;
                repeater.beginRepeat (rep);
            }
            repeater.tick (h.interpolator(), l, r);
            mixToLoop = std::min (1.0f, mixToLoop + switchStep);
        }

        // Before the first hit the input passes through.
        io.ch[0][i] = io.ch[0][i] + mixToLoop * (l - io.ch[0][i]);
        io.ch[1][i] = io.ch[1][i] + mixToLoop * (r - io.ch[1][i]);
    }
}

} // namespace mod8::fx
