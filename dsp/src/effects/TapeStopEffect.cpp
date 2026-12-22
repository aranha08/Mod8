#include "mod8/effects/TapeStopEffect.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace mod8::fx
{

namespace
{
const char* const kTimeNames[] = { "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" };
const char* const kModeNames[] = { "Stop", "Spin Up", "Scratch" };
const char* const kIntervalNames[] = { "Once", "1/4", "1/2", "1 bar", "2 bars" };

std::array<ParamDesc, TapeStopEffect::NumParams> makeParams()
{
    std::array<ParamDesc, TapeStopEffect::NumParams> d {};
    d[TapeStopEffect::Time] = { "time", "Stop Time", 0.0f, 5.0f, 2.0f, 1.0f, 6, "", kTimeNames };
    d[TapeStopEffect::Source] = { "source", "Source", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kSourceNames };
    d[TapeStopEffect::Mode] = { "mode", "Mode", 0.0f, 2.0f, 0.0f, 1.0f, 3, "", kModeNames };
    d[TapeStopEffect::Interval] = { "interval", "Interval", 0.0f, 4.0f, 0.0f, 1.0f, 5, "", kIntervalNames };
    d[TapeStopEffect::DownCurve] = { "downCurve", "Down Curve", -1.0f, 1.0f, 0.0f };
    d[TapeStopEffect::UpCurve] = { "upCurve", "Up Curve", -1.0f, 1.0f, 0.0f };
    return d;
}
const auto kParams = makeParams();

double timeQuarters (int c, const TransportInfo& t)
{
    switch (c)
    {
        case 0: return 0.5;
        case 1: return 1.0;
        case 2: return 2.0;
        case 3: return t.quarterNotesPerBar();
        case 4: return 2.0 * t.quarterNotesPerBar();
        default: return 4.0 * t.quarterNotesPerBar();
    }
}

// Below this speed the output fades to silence (no frozen DC/hum).
constexpr double kFadeSpeed = 0.03;

// -1 = logarithmic (fast first), 0 = linear, +1 = exponential (slow first).
double bend (double x, float curve) { return std::pow (std::clamp (x, 0.0, 1.0), std::pow (4.0, (double) curve)); }

// Scratch stroke: 0 -> 1 -> 0 over one period, acceleration bent by the curve.
double stroke (double phase, float curve)
{
    const double e = std::pow (4.0, (double) curve);
    const double w = phase < 0.5 ? 0.5 * std::pow (2.0 * phase, e) : 1.0 - 0.5 * std::pow (2.0 * (1.0 - phase), e);
    return 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979323846 * w);
}
} // namespace

std::span<const ParamDesc> TapeStopEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

void TapeStopEffect::prepare (const PrepareInfo& info)
{
    // Reads lag behind "now" by at most half the longest stop time.
    source.prepare (info, 0.5 * 4.0 * kMaxQuarterNotesPerBar * 60.0 / kMinTempoBpm + 1.0);
    reset();
}

void TapeStopEffect::reset() noexcept
{
    source.reset();
    pending = running = false;
    position = elapsed = cycleStart = anchor = 0.0;
    firstCycle = true;
}

void TapeStopEffect::process (const StereoBlock& io, const float* p, const ProcessContext& hostCtx) noexcept
{
    const ProcessContext ctx = source.resolve (io, hostCtx, kParams[Source].toIndex (p[Source]) == 1);
    const HistoryBuffer& h = *ctx.history;
    const int mode = kParams[Mode].toIndex (p[Mode]);
    const double spq = ctx.transport.samplesPerQuarter();
    // Time and curves are read live, so they can be changed (or macro-driven)
    // during a gesture.
    const double total = std::max (1.0, timeQuarters (kParams[Time].toIndex (p[Time]), ctx.transport) * spq);
    const int intervalChoice = kParams[Interval].toIndex (p[Interval]);
    const double intervalQ[] = { 0.0, 1.0, 2.0, ctx.transport.quarterNotesPerBar(), 2.0 * ctx.transport.quarterNotesPerBar() };
    const double cycleLen = intervalChoice > 0 ? intervalQ[intervalChoice] * spq : 1e300;
    const float down = kParams[DownCurve].fromNormalised (p[DownCurve]);
    const float up = kParams[UpCurve].fromNormalised (p[UpCurve]);
    const double fadeIn = 0.002 * ctx.sampleRate;
    const double handBack = 0.010 * ctx.sampleRate;
    const double excursion = 0.35 * total; // scratch stroke length (samples of audio)

    auto startCycle = [&] (int i) {
        const double now = (double) (ctx.blockStartIndex + i);
        position = now;
        anchor = now - excursion; // strokes stay in the recorded past
        cycleStart = elapsed;
    };

    if (pending)
    {
        pending = false;
        running = true;
        elapsed = 0.0;
        firstCycle = true;
        startCycle (0);
    }
    if (! running)
    {
        io.clear();
        return;
    }

    for (int i = 0; i < io.numSamples; ++i)
    {
        double t = elapsed - cycleStart;
        if (t >= cycleLen)
        {
            startCycle (i);
            firstCycle = false;
            t = 0.0;
        }
        // Later cycles start from silence or a stop: fade in briefly.
        const double gIn = firstCycle ? 1.0 : std::min (1.0, (t + 1.0) / fadeIn);
        const float dryL = io.ch[0][i], dryR = io.ch[1][i];
        float l = 0.0f, r = 0.0f;

        if (mode == 0) // Stop
        {
            const double speed = 1.0 - bend (t / total, down);
            if (t < total && speed > 0.0)
            {
                const double g = std::min (1.0, speed / kFadeSpeed) * gIn;
                l = (float) (h.readInterpolated (0, position, 0, true) * g);
                r = (float) (h.readInterpolated (1, position, 0, true) * g);
                position += speed;
            }
        }
        else if (mode == 1) // Spin up
        {
            const double speed = t < total ? bend (t / total, up) : 1.0;
            const double g = std::min (1.0, speed / kFadeSpeed);
            l = (float) (h.readInterpolated (0, position, 0, true) * g);
            r = (float) (h.readInterpolated (1, position, 0, true) * g);
            position += speed;
            if (t >= total) // up to speed: hand back to the live input
            {
                const float w = (float) std::min (1.0, (t - total) / handBack);
                l += w * (dryL - l);
                r += w * (dryR - r);
            }
        }
        else // Scratch
        {
            const double phase = std::fmod (t, total) / total;
            const double pos = anchor + excursion * stroke (phase, down);
            const int band = SincInterpolator::bandForSpeed (std::abs (pos - position));
            position = pos;
            l = (float) (h.readInterpolated (0, pos, band, true) * gIn);
            r = (float) (h.readInterpolated (1, pos, band, true) * gIn);
        }

        io.ch[0][i] = l;
        io.ch[1][i] = r;
        elapsed += 1.0;
    }
}

} // namespace mod8::fx
