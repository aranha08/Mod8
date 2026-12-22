#include "mod8/effects/LooperEffect.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace mod8::fx
{

namespace
{
const char* const kReverseNames[] = { "Off", "On", "Alternate" };

std::array<ParamDesc, LooperEffect::NumParams> makeParams()
{
    std::array<ParamDesc, LooperEffect::NumParams> d {};
    d[LooperEffect::RateSetP] = { "rateSet", "Rate Set", 0.0f, 3.0f, 0.0f, 1.0f, 4, "", kRateSetNames };
    d[LooperEffect::Size] = { "size", "Size", 0.0f, 1.0f, 0.4f };
    d[LooperEffect::Swing] = { "swing", "Swing", 0.0f, 0.66f, 0.0f };
    d[LooperEffect::Reverse] = { "reverse", "Reverse", 0.0f, 2.0f, 0.0f, 1.0f, 3, "", kReverseNames };
    d[LooperEffect::PitchStep] = { "pitchStep", "Pitch Step", -12.0f, 12.0f, 0.0f, 1.0f, 25, "st" };
    d[LooperEffect::PitchRange] = { "pitchRange", "Pitch Range", 0.0f, 24.0f, 12.0f, 1.0f, 25, "st" };
    d[LooperEffect::Amp] = { "amp", "Amp", 0.0f, 1.0f, 1.0f };
    d[LooperEffect::Retrigger] = { "retrig", "Retrigger", 0.0f, 4.0f, 0.0f, 1.0f, 5, "", kRetriggerNames };
    d[LooperEffect::Trigger] = { "trigger", "Trigger", 0.0f, 1.0f, 0.0f };
    d[LooperEffect::Source] = { "source", "Source", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kSourceNames };
    return d;
}
const auto kParams = makeParams();

RateList sizeList (const float* p)
{
    const auto set = (RateSet) kParams[LooperEffect::RateSetP].toIndex (p[LooperEffect::RateSetP]);
    return RateList::make (set, 0, kRateIndex1_128);
}
} // namespace

std::span<const ParamDesc> LooperEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

float LooperEffect::defaultMacroAmount (size_t p) const noexcept { return p == Size ? 0.5f : 0.0f; }

void LooperEffect::valueText (size_t p, float norm, char* buf, size_t size) const noexcept
{
    if (p == Size)
    {
        std::snprintf (buf, size, "%s", kRates[(size_t) RateList::make (RateSet::All, 0, kRateIndex1_128).pick (norm)].name);
        return;
    }
    Effect::valueText (p, norm, buf, size);
}

void LooperEffect::prepare (const PrepareInfo& info)
{
    repeater.prepare (info.sampleRate, kMaxQuarterNotesPerBar * 60.0 / kMinTempoBpm * 1.7);
    source.prepare (info, 4.0);
    reset();
}

void LooperEffect::reset() noexcept
{
    repeater.reset();
    source.reset();
    activatePending = false;
    lastRetriggerCell = -1.0;
    lastTrigger = 0.0f;
    pitchAccumulator = 0.0f;
}

void LooperEffect::onActivate (const ProcessContext&) noexcept { activatePending = true; }

void LooperEffect::capture (const ProcessContext& ctx, int i) noexcept
{
    repeater.start (*ctx.history, ctx.blockStartIndex + i);
    pitchAccumulator = 0.0f;
}

void LooperEffect::process (const StereoBlock& io, const float* p, const ProcessContext& hostCtx) noexcept
{
    const ProcessContext ctx = source.resolve (io, hostCtx, kParams[Source].toIndex (p[Source]) == 1);
    const HistoryBuffer& history = *ctx.history;
    repeater.service (history);

    if (activatePending)
    {
        activatePending = false;
        lastRetriggerCell = -1.0;
        lastTrigger = p[Trigger];
        capture (ctx, 0);
    }

    const RateList list = sizeList (p);
    const float swing = kParams[Swing].fromNormalised (p[Swing]);
    const int reverseMode = kParams[Reverse].toIndex (p[Reverse]);
    const float step = kParams[PitchStep].fromNormalised (p[PitchStep]);
    const float range = kParams[PitchRange].fromNormalised (p[PitchRange]);
    const float amp = kParams[Amp].fromNormalised (p[Amp]);
    const double grid = retriggerQuarters (kParams[Retrigger].toIndex (p[Retrigger]), ctx.transport);

    // Trigger control: re-sample on an upward crossing of the middle.
    const float trig = p[Trigger];
    const bool triggerNow = lastTrigger < 0.5f && trig >= 0.5f;
    lastTrigger = trig;
    if (triggerNow)
        capture (ctx, 0);

    for (int i = 0; i < io.numSamples; ++i)
    {
        if (grid > 0.0 && ctx.transport.isPlaying)
        {
            const double cell = std::floor (ctx.transport.ppqAt (i) / grid + 1.0e-9);
            if (lastRetriggerCell >= 0.0 && cell > lastRetriggerCell)
                capture (ctx, i);
            lastRetriggerCell = cell;
        }

        if (repeater.needsRepeat())
        {
            const TransportInfo t = ctx.transport.advanced (i);
            const int n = repeater.repeatCount();
            const double base = rateQuarters (list.pick (p[Size]), t) * t.samplesPerQuarter();

            SliceRepeater::Repeat r;
            r.length = base * (n % 2 == 0 ? 1.0 + swing : 1.0 - swing);
            r.gain = amp;
            r.reverse = reverseMode == 1 || (reverseMode == 2 && n % 2 == 1);
            if (n > 0 && step != 0.0f && range > 0.0f)
            {
                pitchAccumulator += step;
                if (std::abs (pitchAccumulator) > range + 1e-3f)
                    pitchAccumulator = step; // wrap back to the first step
                r.speed = std::pow (2.0, pitchAccumulator / 12.0);
            }
            repeater.beginRepeat (r);
        }

        float l, r;
        repeater.tick (history.interpolator(), l, r);
        io.ch[0][i] = l;
        io.ch[1][i] = r;
    }
}

} // namespace mod8::fx
