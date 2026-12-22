#include "mod8/effects/StutterEffects.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace mod8::fx
{

// ============================================================ StutterBase

void StutterBase::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    // Longest repeat: 1 bar of up to 6/4 at the slowest tempo.
    repeater.prepare (info.sampleRate, kMaxQuarterNotesPerBar * 60.0 / kMinTempoBpm);
    // Slices copy themselves out quickly, so the local buffer can be short.
    source.prepare (info, 4.0);
    reset();
}

void StutterBase::reset() noexcept
{
    repeater.reset();
    source.reset();
    activatePending = false;
    restartRequested = false;
    lastRetriggerCell = -1.0;
}

void StutterBase::onActivate (const ProcessContext& ctx) noexcept
{
    activatePending = true;
    rng.seed ((uint64_t) std::llround (ctx.transport.ppqAtBlockStart * 960.0) + 1);
}

void StutterBase::capture (const ProcessContext& ctx, int i) noexcept
{
    repeater.start (*ctx.history, ctx.blockStartIndex + i);
    restartRequested = false;
    onCapture (ctx, i);
}

SliceRepeater::Repeat StutterBase::makeRepeat (const Common& c, double length) noexcept
{
    SliceRepeater::Repeat r;
    const int n = repeater.repeatCount();
    r.length = length;
    r.gateWidth = c.gateWidth;
    r.gateTail = c.gateTail;
    r.pan = c.panWidth * ((n % 2 == 0) ? -1.0f : 1.0f);

    if (n > 0 && c.jitterSemis >= 1.0f && rng.uniform() < c.jitterChance)
    {
        const float semis = std::round (rng.bipolar() * c.jitterSemis);
        r.speed = std::pow (2.0, semis / 12.0);
    }
    return r;
}

void StutterBase::process (const StereoBlock& io, const float* params, const ProcessContext& hostCtx) noexcept
{
    const Common c = readCommon (params);
    const ProcessContext ctx = source.resolve (io, hostCtx, c.chain);
    const HistoryBuffer& history = *ctx.history;
    const SincInterpolator& sinc = history.interpolator();
    repeater.service (history);

    if (activatePending)
    {
        activatePending = false;
        lastRetriggerCell = -1.0;
        capture (ctx, 0);
    }

    const double grid = retriggerQuarters (c.retrigger, ctx.transport);
    const bool gridRetrigger = grid > 0.0 && ctx.transport.isPlaying;

    for (int i = 0; i < io.numSamples; ++i)
    {
        if (gridRetrigger)
        {
            const double cell = std::floor (ctx.transport.ppqAt (i) / grid + 1.0e-9);
            if (lastRetriggerCell >= 0.0 && cell > lastRetriggerCell)
                capture (ctx, i);
            lastRetriggerCell = cell;
        }

        perSample (params, ctx, i);

        if (restartRequested || repeater.needsRepeat())
        {
            restartRequested = false;
            repeater.beginRepeat (makeRepeat (c, nextLength (params, ctx, i)));
        }

        float l, r;
        repeater.tick (sinc, l, r);
        io.ch[0][i] = l;
        io.ch[1][i] = r;
    }
}

// ============================================================ Shared params

namespace
{
const char* const kOffOn[] = { "Off", "On" };

ParamDesc rateSetDesc() { return { "rateSet", "Rate Set", 0.0f, 3.0f, 0.0f, 1.0f, 4, "", kRateSetNames }; }

void appendCommon (ParamDesc* d)
{
    d[0] = { "gate", "Gate", 0.05f, 1.0f, 1.0f, 1.0f, 0, "" };
    d[1] = { "tail", "Tail", 0.0f, 1.0f, 0.3f, 1.0f, 0, "" };
    d[2] = { "pan", "Pan Alternate", 0.0f, 1.0f, 0.0f, 1.0f, 0, "" };
    d[3] = { "jitter", "Pitch Jitter", 0.0f, 24.0f, 0.0f, 1.0f, 25, "st" };
    d[4] = { "chance", "Jitter Chance", 0.0f, 1.0f, 0.5f, 1.0f, 0, "" };
    d[5] = { "retrig", "Retrigger", 0.0f, 4.0f, 0.0f, 1.0f, 5, "", kRetriggerNames };
    d[6] = { "source", "Source", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kSourceNames };
}

void rateText (int rateIndex, char* buf, size_t size)
{
    std::snprintf (buf, size, "%s", kRates[(size_t) std::clamp (rateIndex, 0, (int) kRates.size() - 1)].name);
}
} // namespace

// ============================================================ StutterR

namespace
{
std::array<ParamDesc, StutterR::NumParams> makeStutterRParams()
{
    std::array<ParamDesc, StutterR::NumParams> d {};
    d[StutterR::RateSetP] = rateSetDesc();
    d[StutterR::Rate] = { "rate", "Rate", 0.0f, 1.0f, 0.45f };
    appendCommon (&d[StutterR::GateWidth]);
    return d;
}
const auto kStutterRParams = makeStutterRParams();

RateList stutterRList (const float* p)
{
    const auto set = (RateSet) kStutterRParams[StutterR::RateSetP].toIndex (p[StutterR::RateSetP]);
    return RateList::make (set, 0, kRateIndex1_64);
}
} // namespace

std::span<const ParamDesc> StutterR::params() const noexcept { return { kStutterRParams.data(), kStutterRParams.size() }; }

float StutterR::defaultMacroAmount (size_t p) const noexcept { return p == Rate ? 0.5f : 0.0f; }

void StutterR::valueText (size_t p, float norm, char* buf, size_t size) const noexcept
{
    if (p == Rate)
    {
        // Shown for the "All" set; the GUI re-asks with the live set.
        rateText (RateList::make (RateSet::All, 0, kRateIndex1_64).pick (norm), buf, size);
        return;
    }
    Effect::valueText (p, norm, buf, size);
}

StutterBase::Common StutterR::readCommon (const float* p) const noexcept
{
    const auto& d = kStutterRParams;
    return { d[GateWidth].fromNormalised (p[GateWidth]), d[GateTail].fromNormalised (p[GateTail]),
             d[PanWidth].fromNormalised (p[PanWidth]), d[JitterSemis].fromNormalised (p[JitterSemis]),
             d[JitterChance].fromNormalised (p[JitterChance]), d[Retrigger].toIndex (p[Retrigger]),
             d[Source].toIndex (p[Source]) == 1 };
}

double StutterR::nextLength (const float* p, const ProcessContext& ctx, int i) noexcept
{
    const TransportInfo t = ctx.transport.advanced (i);
    const int idx = stutterRList (p).pick (p[Rate]);
    return rateQuarters (idx, t) * t.samplesPerQuarter();
}

// ============================================================ StutterQ

namespace
{
const char* const kSweepNames[] = { "Off", "1/4", "1/2", "1 bar", "2 bars", "4 bars" };
const char* const kStepNames[] = { "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar" };
const char* const kModeNames[] = { "Free", "Closest", "Walk", "Skip", "Stagger", "Random" };

double sweepQuarters (int c, const TransportInfo& t)
{
    switch (c)
    {
        case 1: return 1.0;
        case 2: return 2.0;
        case 3: return t.quarterNotesPerBar();
        case 4: return 2.0 * t.quarterNotesPerBar();
        case 5: return 4.0 * t.quarterNotesPerBar();
        default: return 0.0;
    }
}

double stepQuarters (int c, const TransportInfo& t)
{
    const double q[] = { 0.125, 0.25, 0.5, 1.0, 2.0 };
    return c >= 0 && c < 5 ? q[c] : t.quarterNotesPerBar();
}

std::array<ParamDesc, StutterQ::NumParams> makeStutterQParams()
{
    const float rate18 = 8.0f / 20.0f;   // 1/8
    const float rate132 = 14.0f / 20.0f; // 1/32
    std::array<ParamDesc, StutterQ::NumParams> d {};
    d[StutterQ::RateSetP] = rateSetDesc();
    d[StutterQ::RateSlow] = { "rateSlow", "Rate Slow", 0.0f, 1.0f, rate18 };
    d[StutterQ::RateFast] = { "rateFast", "Rate Fast", 0.0f, 1.0f, rate132 };
    d[StutterQ::Position] = { "position", "Position", 0.0f, 1.0f, 0.0f };
    d[StutterQ::SweepLength] = { "sweep", "Auto Sweep", 0.0f, 5.0f, 0.0f, 1.0f, 6, "", kSweepNames };
    d[StutterQ::Quantize] = { "quantize", "Quantize", 0.0f, 1.0f, 1.0f, 1.0f, 2, "", kOffOn };
    d[StutterQ::Step] = { "step", "Step", 0.0f, 5.0f, 1.0f, 1.0f, 6, "", kStepNames };
    d[StutterQ::Mode] = { "mode", "Mode", 0.0f, 5.0f, 1.0f, 1.0f, 6, "", kModeNames };
    appendCommon (&d[StutterQ::GateWidth]);
    return d;
}
const auto kStutterQParams = makeStutterQParams();

int rateIndexFromNorm (float norm) { return (int) std::lround (std::clamp (norm, 0.0f, 1.0f) * kRateIndex1_128); }
} // namespace

std::span<const ParamDesc> StutterQ::params() const noexcept { return { kStutterQParams.data(), kStutterQParams.size() }; }

float StutterQ::defaultMacroAmount (size_t p) const noexcept { return p == Position ? 1.0f : 0.0f; }

void StutterQ::valueText (size_t p, float norm, char* buf, size_t size) const noexcept
{
    if (p == RateSlow || p == RateFast)
    {
        rateText (rateIndexFromNorm (norm), buf, size);
        return;
    }
    Effect::valueText (p, norm, buf, size);
}

StutterBase::Common StutterQ::readCommon (const float* p) const noexcept
{
    const auto& d = kStutterQParams;
    return { d[GateWidth].fromNormalised (p[GateWidth]), d[GateTail].fromNormalised (p[GateTail]),
             d[PanWidth].fromNormalised (p[PanWidth]), d[JitterSemis].fromNormalised (p[JitterSemis]),
             d[JitterChance].fromNormalised (p[JitterChance]), d[Retrigger].toIndex (p[Retrigger]),
             d[Source].toIndex (p[Source]) == 1 };
}

void StutterQ::onCapture (const ProcessContext& ctx, int i) noexcept
{
    captureIndex = (double) (ctx.blockStartIndex + i);
    captureQuarter = ctx.transport.ppqAt (i);
    lastStepCell = -1.0; // first perSample() initialises the rate
    patternIndex = 0;
}

float StutterQ::position (const float* p, const ProcessContext& ctx, int i) const noexcept
{
    float pos = std::clamp (p[Position], 0.0f, 1.0f);
    const double sweepQ = sweepQuarters (kStutterQParams[SweepLength].toIndex (p[SweepLength]), ctx.transport);
    if (sweepQ > 0.0)
    {
        double progress;
        if (ctx.transport.isPlaying)
            progress = (ctx.transport.ppqAt (i) - captureQuarter) / sweepQ;
        else
            progress = ((double) (ctx.blockStartIndex + i) - captureIndex) / (sweepQ * ctx.transport.samplesPerQuarter());
        pos += (1.0f - pos) * (float) std::clamp (progress, 0.0, 1.0);
    }
    return pos;
}

namespace
{
// Continuous (unquantized) length in quarters between the slow and fast rates.
double continuousQuarters (int slowIdx, int fastIdx, float pos, const TransportInfo& t)
{
    const double ls = std::log (rateQuarters (slowIdx, t));
    const double lf = std::log (rateQuarters (fastIdx, t));
    return std::exp (ls + (double) pos * (lf - ls));
}
} // namespace

void StutterQ::quantizeStep (const float* p, float pos) noexcept
{
    const int slowIdx = rateIndexFromNorm (p[RateSlow]);
    const int fastIdx = rateIndexFromNorm (p[RateFast]);
    const auto set = (RateSet) kStutterQParams[RateSetP].toIndex (p[RateSetP]);
    const RateList list = RateList::make (set, slowIdx, fastIdx);
    const int n = list.count;

    // The list is ordered slow -> fast; if the user set "slow" faster than
    // "fast", the sweep runs the other way.
    const float dirPos = slowIdx <= fastIdx ? pos : 1.0f - pos;
    const int target = (int) std::lround (dirPos * (float) (n - 1));
    k = std::clamp (k, 0, n - 1);

    const auto mode = (QuantizeMode) kStutterQParams[Mode].toIndex (p[Mode]);
    const int dir = target > k ? 1 : (target < k ? -1 : 0);

    switch (mode)
    {
        case QuantizeMode::Free:
        case QuantizeMode::Closest:
            k = target;
            break;
        case QuantizeMode::Walk:
            k += dir;
            break;
        case QuantizeMode::Skip:
        {
            static constexpr int pattern[] = { 2, -1 };
            if (dir != 0)
                k += dir * pattern[patternIndex++ % 2];
            break;
        }
        case QuantizeMode::Stagger:
        {
            static constexpr int pattern[] = { 1, 1, -1 };
            if (dir != 0)
                k += dir * pattern[patternIndex++ % 3];
            break;
        }
        case QuantizeMode::Random:
            k = rng.range (0, std::max (0, target));
            break;
    }
    k = std::clamp (k, 0, n - 1);
}

void StutterQ::perSample (const float* p, const ProcessContext& ctx, int i) noexcept
{
    const bool quantize = kStutterQParams[Quantize].toIndex (p[Quantize]) == 1;
    if (! quantize)
        return;

    const TransportInfo t = ctx.transport.advanced (i);
    const double stepQ = stepQuarters (kStutterQParams[Step].toIndex (p[Step]), t);
    double cell;
    if (t.isPlaying)
        cell = std::floor (t.ppqAtBlockStart / stepQ + 1.0e-9);
    else
        cell = std::floor (((double) (ctx.blockStartIndex + i) - captureIndex) / (stepQ * t.samplesPerQuarter()));

    if (cell == lastStepCell)
        return;

    const float pos = position (p, ctx, i);
    const auto mode = (QuantizeMode) kStutterQParams[Mode].toIndex (p[Mode]);
    const int slowIdx = rateIndexFromNorm (p[RateSlow]);
    const int fastIdx = rateIndexFromNorm (p[RateFast]);
    const double before = mode == QuantizeMode::Free ? freeLength : (double) k;

    if (lastStepCell < 0.0)
    {
        // Fresh capture: start at the closest rate, no pattern movement.
        const auto set = (RateSet) kStutterQParams[RateSetP].toIndex (p[RateSetP]);
        const RateList list = RateList::make (set, slowIdx, fastIdx);
        const float dirPos = slowIdx <= fastIdx ? pos : 1.0f - pos;
        k = (int) std::lround (dirPos * (float) (list.count - 1));
        freeLength = continuousQuarters (slowIdx, fastIdx, pos, t);
        lastStepCell = cell;
        return;
    }

    quantizeStep (p, pos);
    if (mode == QuantizeMode::Free)
        freeLength = continuousQuarters (slowIdx, fastIdx, pos, t);
    lastStepCell = cell;

    const double after = mode == QuantizeMode::Free ? freeLength : (double) k;
    if (after != before)
        forceNewRepeat(); // new rate starts exactly on the step line
}

double StutterQ::nextLength (const float* p, const ProcessContext& ctx, int i) noexcept
{
    const TransportInfo t = ctx.transport.advanced (i);
    const int slowIdx = rateIndexFromNorm (p[RateSlow]);
    const int fastIdx = rateIndexFromNorm (p[RateFast]);
    const bool quantize = kStutterQParams[Quantize].toIndex (p[Quantize]) == 1;

    if (! quantize)
        return continuousQuarters (slowIdx, fastIdx, position (p, ctx, i), t) * t.samplesPerQuarter();

    const auto mode = (QuantizeMode) kStutterQParams[Mode].toIndex (p[Mode]);
    if (mode == QuantizeMode::Free)
        return freeLength * t.samplesPerQuarter();

    const auto set = (RateSet) kStutterQParams[RateSetP].toIndex (p[RateSetP]);
    const RateList list = RateList::make (set, slowIdx, fastIdx);
    const int idx = list.idx[(size_t) std::clamp (k, 0, list.count - 1)];
    return rateQuarters (idx, t) * t.samplesPerQuarter();
}

} // namespace mod8::fx
