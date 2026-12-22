#include "mod8/effects/GranulizerEffect.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

namespace
{
const char* const kModeNames[] = { "Stretch", "Position" };
const char* const kDirNames[] = { "Forward", "Backward", "Ping Pong" };
const char* const kWindowNames[] = { "Smooth", "Triangle", "Wide", "Sharp" };
// Mean of each window shape (for overlap normalisation).
constexpr double kWindowMean[] = { 0.5, 0.5, 0.875, 0.95 };

constexpr double kSprayPositionSeconds = 0.25;
constexpr double kSprayPitchSemis = 3.0;

std::array<ParamDesc, GranulizerEffect::NumParams> makeParams()
{
    using P = GranulizerEffect;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::Mode] = { "mode", "Mode", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kModeNames };
    d[P::Amount] = { "amount", "Amount", 0.0f, 1.0f, 0.0f };
    d[P::GrainSize] = { "size", "Grain Size", 10.0f, 500.0f, 80.0f, 1.0f, 0, "ms", nullptr, true };
    d[P::Distance] = { "distance", "Distance", 5.0f, 500.0f, 40.0f, 1.0f, 0, "ms", nullptr, true };
    d[P::Direction] = { "direction", "Direction", 0.0f, 2.0f, 0.0f, 1.0f, 3, "", kDirNames };
    d[P::Pitch] = { "pitch", "Pitch", -24.0f, 24.0f, 0.0f, 1.0f, 0, "st" };
    d[P::Spray] = { "spray", "Spray", 0.0f, 1.0f, 0.0f };
    d[P::Window] = { "window", "Window", 0.0f, 3.0f, 0.0f, 1.0f, 4, "", kWindowNames };
    d[P::Source] = { "source", "Source", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kSourceNames };
    return d;
}
const auto kParams = makeParams();
} // namespace

std::span<const ParamDesc> GranulizerEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

void GranulizerEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    // Position mode reaches 1 bar back (+ grains + spray).
    source.prepare (info, kMaxQuarterNotesPerBar * 60.0 / kMinTempoBpm + 2.0);
    reset();
}

void GranulizerEffect::reset() noexcept
{
    source.reset();
    for (auto& g : grains)
        g.active = false;
    nextGrain = 0;
    playhead = 0.0;
    untilNextGrain = 0.0;
    pending = false;
    backwardToggle = false;
}

void GranulizerEffect::onActivate (const ProcessContext& ctx) noexcept
{
    pending = true;
    rng.seed ((uint64_t) std::llround (ctx.transport.ppqAtBlockStart * 960.0) + 3);
}

float GranulizerEffect::window (double x, int shape) const noexcept
{
    x = std::clamp (x, 0.0, 1.0);
    switch (shape)
    {
        case 0: return (float) std::pow (std::sin (kPi * x), 2.0);             // smooth (Hann)
        case 1: return (float) (1.0 - std::abs (2.0 * x - 1.0));               // triangle
        case 2:                                                               // wide (Tukey 25%)
        {
            const double e = 0.125;
            if (x < e) return (float) (0.5 - 0.5 * std::cos (kPi * x / e));
            if (x > 1.0 - e) return (float) (0.5 - 0.5 * std::cos (kPi * (1.0 - x) / e));
            return 1.0f;
        }
        default:                                                              // sharp (5% ramps)
            return (float) std::min ({ 1.0, x / 0.05, (1.0 - x) / 0.05 });
    }
}

void GranulizerEffect::process (const StereoBlock& io, const float* p, const ProcessContext& hostCtx) noexcept
{
    const ProcessContext ctx = source.resolve (io, hostCtx, kParams[Source].toIndex (p[Source]) == 1);
    const HistoryBuffer& h = *ctx.history;

    const bool positionMode = kParams[Mode].toIndex (p[Mode]) == 1;
    const double amount = kParams[Amount].fromNormalised (p[Amount]);
    const double size = kParams[GrainSize].fromNormalised (p[GrainSize]) * 0.001 * sampleRate;
    // At most kMaxGrains overlap: denser settings are spaced so that every
    // grain can finish (they used to be cut off, which lost most of the level).
    const double distance = std::max (kParams[Distance].fromNormalised (p[Distance]) * 0.001 * sampleRate,
                                      std::max (16.0, size) / (kMaxGrains - 1));
    const int direction = kParams[Direction].toIndex (p[Direction]);
    const double pitch = kParams[Pitch].fromNormalised (p[Pitch]);
    const double spray = kParams[Spray].fromNormalised (p[Spray]);
    const int shape = kParams[Window].toIndex (p[Window]);
    // Position scrubs over the shared buffer (Settings: 1, 2, 4 or 8 bars);
    // the effect's own Chain buffer holds one bar.
    const bool chain = kParams[Source].toIndex (p[Source]) == 1;
    const double reach = chain ? ctx.transport.quarterNotesPerBar() * ctx.transport.samplesPerQuarter()
                               : (double) h.lengthSamples (ctx.transport);
    const double margin = h.interpolator().getHalfTaps() + 2.0;

    // Overlapping windows add up: normalise so the level stays constant.
    const float norm = (float) (1.0 / std::max (1.0, size / distance * kWindowMean[shape]));

    if (pending)
    {
        pending = false;
        playhead = (double) ctx.blockStartIndex;
        untilNextGrain = 0.0;
        for (auto& g : grains)
            g.active = false;
    }

    for (int i = 0; i < io.numSamples; ++i)
    {
        const double now = (double) (ctx.blockStartIndex + i);
        const double head = positionMode ? now - amount * reach : playhead;

        // ---- spawn (waits if the oldest grain is still sounding, e.g.
        // right after the size was turned down)
        if (untilNextGrain <= 0.0 && ! grains[(size_t) nextGrain].active)
        {
            untilNextGrain = std::max (untilNextGrain, -1.0) + distance;
            Grain& g = grains[(size_t) nextGrain];
            nextGrain = (nextGrain + 1) % kMaxGrains;

            bool backward = direction == 1;
            if (direction == 2)
            {
                backward = backwardToggle;
                backwardToggle = ! backwardToggle;
            }
            const double semis = pitch + spray * kSprayPitchSemis * rng.bipolar();
            const double ratio = std::pow (2.0, semis / 12.0);
            const double jitter = spray * kSprayPositionSeconds * sampleRate * rng.uniform();

            g.active = true;
            g.age = 0.0;
            g.length = std::max (16.0, size);
            g.speed = backward ? -ratio : ratio;
            // A forward grain faster than real time must start far enough
            // back that it never reads audio that has not arrived yet.
            const double lookahead = backward ? 0.0 : std::max (0.0, (ratio - 1.0) * g.length);
            g.start = std::min (head - jitter, now - lookahead) - margin;
        }
        untilNextGrain -= 1.0;

        // ---- render
        float l = 0.0f, r = 0.0f;
        bool anyValid = false;
        for (auto& g : grains)
        {
            if (! g.active)
                continue;
            const double pos = g.start + g.age * g.speed;
            if (h.hasRecorded ((int64_t) std::floor (pos) - 1, 3))
            {
                anyValid = true;
                const int band = SincInterpolator::bandForSpeed (std::abs (g.speed));
                const float w = window (g.age / g.length, shape) * norm;
                l += h.readInterpolated (0, pos, band) * w;
                r += h.readInterpolated (1, pos, band) * w;
            }
            g.age += 1.0;
            if (g.age >= g.length)
                g.active = false;
        }

        // Nothing recorded yet for the grains to play: pass the dry input.
        if (! anyValid && ! h.hasRecorded ((int64_t) head - 1, 2))
        {
            l = io.ch[0][i];
            r = io.ch[1][i];
        }
        io.ch[0][i] = l;
        io.ch[1][i] = r;

        // Stretch: the play head crawls at (1 - amount) of normal speed. A
        // freeze held for minutes stays inside what the buffer still holds.
        if (! positionMode)
            playhead = std::max (playhead + 1.0 - amount,
                                 std::min (now, (double) h.oldestValidIndex() + size + margin + 1.0));
        else
            playhead = now; // keeps Stretch continuous if the mode is switched
    }
}

} // namespace mod8::fx
