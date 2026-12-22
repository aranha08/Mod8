#include "mod8/effects/RhythmEffects.h"

#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>

namespace mod8::fx
{

namespace
{
const char* const kStepNames[] = { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" };
constexpr double kStepQuarters[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
const char* const kSwitchNames[] = { "Next Step", "Next Bar" };
const char* const kSmoothNames[] = { "Hard", "Smooth" };

void fillCommon (ParamDesc* d)
{
    d[RhythmBase::Pattern] = { "pattern", "Pattern", 0.0f, 1.0f, 0.0f };
    d[RhythmBase::StepSize] = { "step", "Step Size", 0.0f, 5.0f, 2.0f, 1.0f, 6, "", kStepNames };
    d[RhythmBase::Switch] = { "switch", "Switch", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kSwitchNames };
    d[RhythmBase::Smooth] = { "smooth", "Transitions", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kSmoothNames };
    d[RhythmBase::Swing] = { "swing", "Swing", 0.0f, 1.0f, 0.0f };
}

std::array<ParamDesc, RhythmVolume::NumParams> makeVolumeParams()
{
    std::array<ParamDesc, RhythmVolume::NumParams> d {};
    fillCommon (d.data());
    d[RhythmVolume::Depth] = { "depth", "Depth", 0.0f, 1.0f, 1.0f };
    return d;
}

std::array<ParamDesc, RhythmFilter::NumParams> makeFilterParams()
{
    std::array<ParamDesc, RhythmFilter::NumParams> d {};
    fillCommon (d.data());
    d[RhythmFilter::Depth] = { "depth", "Depth", 0.0f, 1.0f, 1.0f };
    d[RhythmFilter::HighPassMax] = { "hpMax", "High-pass Max", 20.0f, 20000.0f, 1000.0f, 1.0f, 0, "Hz", nullptr, true };
    d[RhythmFilter::LowPassMin] = { "lpMin", "Low-pass Min", 20.0f, 20000.0f, 1000.0f, 1.0f, 0, "Hz", nullptr, true };
    d[RhythmFilter::Resonance] = { "reso", "Resonance", 0.0f, 1.0f, 0.2f };
    return d;
}

std::array<ParamDesc, RhythmTime::NumParams> makeTimeParams()
{
    std::array<ParamDesc, RhythmTime::NumParams> d {};
    fillCommon (d.data());
    d[RhythmTime::Source] = { "source", "Source", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kSourceNames };
    return d;
}

const auto kVolumeParams = makeVolumeParams();
const auto kFilterParams = makeFilterParams();
const auto kTimeParams = makeTimeParams();
// The common part is identical in all three.
const ParamDesc* const kCommon = kVolumeParams.data();
} // namespace

// ============================================================ RhythmBase

RhythmBase::RhythmBase (RhythmType type) : bank (makeFactoryBank (type)) {}

bool RhythmBase::submitBank (std::unique_ptr<RhythmBank> newBank) noexcept { return bank.submit (std::move (newBank)); }

void RhythmBase::collectGarbage() noexcept { bank.collectGarbage(); }

void RhythmBase::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    reset();
}

void RhythmBase::reset() noexcept
{
    switchPending = true;
    lastStep = lastBar = INT64_MIN;
    freeSamples = 0.0;
}

void RhythmBase::onActivate (const ProcessContext&) noexcept
{
    switchPending = true; // jump straight to the knob's pattern
}

void RhythmBase::valueText (size_t p, float norm, char* buf, size_t size) const noexcept
{
    if (p == Pattern)
    {
        const RhythmBank& latest = bank.latest();
        const int n = std::clamp (latest.orderLength, 1, RhythmBank::kNumPatterns);
        const int slot = std::min ((int) (norm * (float) n), n - 1);
        const int idx = std::clamp ((int) latest.order[(size_t) slot], 0, RhythmBank::kNumPatterns - 1);
        std::snprintf (buf, size, "%d %s", slot + 1, latest.patterns[(size_t) idx].name);
        return;
    }
    Effect::valueText (p, norm, buf, size);
}

bool RhythmBase::isSmooth (const float* p) const noexcept { return kCommon[Smooth].toIndex (p[Smooth]) == 1; }

int RhythmBase::targetPattern (const float* p) const noexcept
{
    const RhythmBank& active = bank.active();
    const int n = std::clamp (active.orderLength, 1, RhythmBank::kNumPatterns);
    const int slot = std::min ((int) (std::clamp (p[Pattern], 0.0f, 1.0f) * (float) n), n - 1);
    return std::clamp ((int) active.order[(size_t) slot], 0, RhythmBank::kNumPatterns - 1);
}

float RhythmBase::tick (const float* p, const ProcessContext& ctx, int i, StepInfo& info) noexcept
{
    if (i == 0)
        bank.update();

    const TransportInfo& t = ctx.transport;
    const double stepQ = kStepQuarters[kCommon[StepSize].toIndex (p[StepSize])];
    const double swing = kCommon[Swing].fromNormalised (p[Swing]);

    double quarters;
    if (t.isPlaying)
        quarters = t.ppqAt (i);
    else
    {
        quarters = freeSamples / t.samplesPerQuarter();
        freeSamples += 1.0;
    }

    // Swing: the second step of each pair starts later (up to a dotted feel).
    const double pairPos = quarters / (2.0 * stepQ);
    const double pair = std::floor (pairPos);
    const double u = (pairPos - pair) * 2.0;
    const int64_t step = (int64_t) pair * 2 + (u >= 1.0 + swing * 0.5 ? 1 : 0);
    const auto bar = (int64_t) std::floor (quarters / t.quarterNotesPerBar() + 1e-9);

    const int target = targetPattern (p);
    if (switchPending)
    {
        current = target;
        switchPending = false;
    }
    else if (target != current)
    {
        const bool onBar = kCommon[Switch].toIndex (p[Switch]) == 1;
        if ((! onBar && step != lastStep) || (onBar && bar != lastBar))
            current = target;
    }
    lastStep = step;
    lastBar = bar;

    const RhythmPattern& pat = pattern();
    const int n = std::clamp (pat.numSteps, 1, RhythmPattern::kMaxSteps);
    int64_t idx = step % n;
    if (idx < 0)
        idx += n;

    info.step = step;
    info.stepLength = stepQ * t.samplesPerQuarter();
    return pat.values[(size_t) idx];
}

// ============================================================ Volume

std::span<const ParamDesc> RhythmVolume::params() const noexcept { return { kVolumeParams.data(), kVolumeParams.size() }; }

void RhythmVolume::reset() noexcept
{
    RhythmBase::reset();
    gain = 1.0;
}

void RhythmVolume::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const float depth = kVolumeParams[Depth].fromNormalised (p[Depth]);
    const bool smooth = isSmooth (p);
    for (int i = 0; i < io.numSamples; ++i)
    {
        StepInfo info;
        const float v = tick (p, ctx, i, info);
        // Hard: 1 ms edges (no clicks). Smooth: a quarter of the step.
        const double tau = smooth ? std::max (0.001 * sampleRate, 0.25 * info.stepLength) : 0.001 * sampleRate;
        const double c = std::exp (-1.0 / tau);
        const double target = 1.0 - depth * (1.0 - v);
        gain = target + c * (gain - target);
        io.ch[0][i] *= (float) gain;
        io.ch[1][i] *= (float) gain;
    }
}

// ============================================================ Filter

std::span<const ParamDesc> RhythmFilter::params() const noexcept { return { kFilterParams.data(), kFilterParams.size() }; }

void RhythmFilter::reset() noexcept
{
    RhythmBase::reset();
    amount = 1.0;
    hp = {};
    lp = {};
}

void RhythmFilter::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const float depth = kFilterParams[Depth].fromNormalised (p[Depth]);
    const double hpMax = kFilterParams[HighPassMax].fromNormalised (p[HighPassMax]);
    const double lpMin = kFilterParams[LowPassMin].fromNormalised (p[LowPassMin]);
    const double k = 1.0 / (0.7071 + 4.0 * kFilterParams[Resonance].fromNormalised (p[Resonance]));
    const bool smooth = isSmooth (p);
    const double nyq = sampleRate * 0.49;

    auto svf = [] (Svf& s, double x, double g, double kk, bool highPass) {
        const double a1 = 1.0 / (1.0 + g * (g + kk));
        const double a2 = g * a1, a3 = g * a2;
        const double v3 = x - s.ic2;
        const double v1 = a1 * s.ic1 + a2 * v3;
        const double v2 = s.ic2 + a2 * s.ic1 + a3 * v3;
        s.ic1 = 2.0 * v1 - s.ic1;
        s.ic2 = 2.0 * v2 - s.ic2;
        return highPass ? x - kk * v1 - v2 : v2;
    };

    for (int i = 0; i < io.numSamples; ++i)
    {
        StepInfo info;
        const float v = tick (p, ctx, i, info);
        const double tau = smooth ? std::max (0.001 * sampleRate, 0.25 * info.stepLength) : 0.001 * sampleRate;
        const double c = std::exp (-1.0 / tau);
        amount = v + c * (amount - v);

        // 1 = fully open (HP at 20 Hz, LP at 20 kHz); 0 = HP at its max, LP at its min.
        const double open = 1.0 - depth * (1.0 - amount);
        const double hpHz = std::min (20.0 * std::pow (hpMax / 20.0, 1.0 - open), nyq);
        const double lpHz = std::min (20000.0 * std::pow (lpMin / 20000.0, 1.0 - open), nyq);
        const double gh = std::tan (kPi * hpHz / sampleRate);
        const double gl = std::tan (kPi * lpHz / sampleRate);

        for (int ch = 0; ch < 2; ++ch)
        {
            double x = io.ch[ch][i];
            x = svf (hp[(size_t) ch], x, gh, k, true);
            x = svf (lp[(size_t) ch], x, gl, k, false);
            io.ch[ch][i] = (float) x;
        }
    }
}

// ============================================================ Time

std::span<const ParamDesc> RhythmTime::params() const noexcept { return { kTimeParams.data(), kTimeParams.size() }; }

void RhythmTime::prepare (const PrepareInfo& info)
{
    source.prepare (info, kMaxLookbackQuarters * 60.0 / kMinTempoBpm + 1.0);
    RhythmBase::prepare (info);
}

void RhythmTime::reset() noexcept
{
    RhythmBase::reset();
    source.reset();
    currentLag = previousLag = 0;
    fadeLeft = 0;
}

void RhythmTime::process (const StereoBlock& io, const float* p, const ProcessContext& hostCtx) noexcept
{
    const ProcessContext ctx = source.resolve (io, hostCtx, kTimeParams[Source].toIndex (p[Source]) == 1);
    const HistoryBuffer& h = *ctx.history;
    fadeLength = std::max (1, (int) std::lround ((isSmooth (p) ? 0.010 : 0.001) * sampleRate));
    const double spq = ctx.transport.samplesPerQuarter();
    // Look-backs reach as far as the shared buffer length, 8 beats at most.
    const bool chain = kTimeParams[Source].toIndex (p[Source]) == 1;
    const double reachQ = chain ? kMaxLookbackQuarters
                                : std::min (kMaxLookbackQuarters, (double) h.lengthSamples (ctx.transport) / spq);
    // lag 0 = the slot's own input (keeps upstream effects); otherwise the
    // global history, or the dry input where it has not been recorded.
    auto read = [&] (int ch, int i, int64_t lag) -> float {
        if (lag <= 0)
            return io.ch[ch][i];
        const int64_t idx = ctx.blockStartIndex + i - lag;
        return h.hasRecorded (idx, 1) ? h.valid (ch, idx) : io.ch[ch][i];
    };

    for (int i = 0; i < io.numSamples; ++i)
    {
        StepInfo info;
        const float steps = tick (p, ctx, i, info);
        const double lagQ = std::min ((double) std::lround (steps) * info.stepLength / spq, reachQ);
        const auto lag = (int64_t) std::llround (lagQ * spq);
        if (lag != currentLag)
        {
            previousLag = currentLag;
            currentLag = lag;
            fadeLeft = fadeLength;
        }

        float l = read (0, i, currentLag), r = read (1, i, currentLag);
        if (fadeLeft > 0)
        {
            const float w = (float) fadeLeft / (float) fadeLength; // weight of the old head
            l = l + w * (read (0, i, previousLag) - l);
            r = r + w * (read (1, i, previousLag) - r);
            --fadeLeft;
        }
        io.ch[0][i] = l;
        io.ch[1][i] = r;
    }
}

} // namespace mod8::fx
