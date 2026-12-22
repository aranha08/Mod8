#include "mod8/effects/DelayEffects.h"

#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

namespace
{
// Synced delay times: kRates[0] (1 bar) .. kRates[14] (1/32).
constexpr int kSyncCount = 15;
const char* const kSyncNames[kSyncCount] = { "1 bar", "1/2.", "1/2", "1/4.", "1/2T", "1/4", "1/8.", "1/4T",
                                             "1/8", "1/16.", "1/8T", "1/16", "1/32.", "1/16T", "1/32" };
const char* const kModeNames[] = { "Sync", "Free" };
const char* const kOffOn[] = { "Off", "On" };
const char* const kGateNames[] = { "Always", "1/4 once", "1/4 ---", "1/4 -", "1/8 once", "1/8 ---", "1/8 -",
                                   "1/16 once", "1/16 ---", "1/16 -" };
const char* const kFilterNames[] = { "Off", "Low-pass", "High-pass", "Band-pass" };
const char* const kFollowNames[] = { "Fixed", "With Pitch", "Inverse" };

constexpr double kMaxSyncSeconds = kMaxQuarterNotesPerBar * 60.0 / kMinTempoBpm; // 1 bar, slowest
constexpr double kPitchWindowSeconds = 0.04;

double delaySamples (bool sync, int syncChoice, float ms, const TransportInfo& t, double sr)
{
    if (sync)
        return rateQuarters (syncChoice, t) * t.samplesPerQuarter();
    return ms * 0.001 * sr;
}

std::array<ParamDesc, PitchDubDelay::NumParams> makeDubParams()
{
    using P = PitchDubDelay;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::TimeMode] = { "timeMode", "Time Mode", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kModeNames };
    d[P::TimeL] = { "timeL", "Time L", 0.0f, 14.0f, 6.0f, 1.0f, kSyncCount, "", kSyncNames };
    d[P::TimeR] = { "timeR", "Time R", 0.0f, 14.0f, 6.0f, 1.0f, kSyncCount, "", kSyncNames };
    d[P::Link] = { "link", "Link L/R", 0.0f, 1.0f, 1.0f, 1.0f, 2, "", kOffOn };
    d[P::TimeLms] = { "timeLms", "Time L (ms)", 10.0f, 2000.0f, 375.0f, 1.0f, 0, "ms", nullptr, true };
    d[P::TimeRms] = { "timeRms", "Time R (ms)", 10.0f, 2000.0f, 375.0f, 1.0f, 0, "ms", nullptr, true };
    d[P::Feedback] = { "feedback", "Feedback", 0.0f, 1.0f, 0.5f };
    d[P::InputGate] = { "gate", "Input Gate", 0.0f, 9.0f, 0.0f, 1.0f, 10, "", kGateNames };
    d[P::Pitch] = { "pitch", "Pitch", -12.0f, 12.0f, 0.0f, 1.0f, 0, "st" };
    d[P::FilterType] = { "filter", "Filter", 0.0f, 3.0f, 1.0f, 1.0f, 4, "", kFilterNames };
    d[P::FilterFollow] = { "follow", "Filter Follow", 0.0f, 2.0f, 0.0f, 1.0f, 3, "", kFollowNames };
    d[P::Cutoff] = { "cutoff", "Cutoff", 20.0f, 20000.0f, 3000.0f, 1.0f, 0, "Hz", nullptr, true };
    d[P::Resonance] = { "reso", "Resonance", 0.0f, 1.0f, 0.2f };
    d[P::PingPong] = { "pingpong", "Ping Pong", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kOffOn };
    return d;
}
const auto kDubParams = makeDubParams();

std::array<ParamDesc, ReverseDelay::NumParams> makeReverseParams()
{
    using P = ReverseDelay;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::TimeMode] = { "timeMode", "Time Mode", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kModeNames };
    d[P::TimeL] = { "timeL", "Time L", 0.0f, 14.0f, 5.0f, 1.0f, kSyncCount, "", kSyncNames };
    d[P::TimeR] = { "timeR", "Time R", 0.0f, 14.0f, 5.0f, 1.0f, kSyncCount, "", kSyncNames };
    d[P::Link] = { "link", "Link L/R", 0.0f, 1.0f, 1.0f, 1.0f, 2, "", kOffOn };
    d[P::TimeLms] = { "timeLms", "Time L (ms)", 20.0f, 2000.0f, 500.0f, 1.0f, 0, "ms", nullptr, true };
    d[P::TimeRms] = { "timeRms", "Time R (ms)", 20.0f, 2000.0f, 500.0f, 1.0f, 0, "ms", nullptr, true };
    d[P::Fade] = { "fade", "Fade", 0.01f, 0.5f, 0.1f };
    d[P::Feedback] = { "feedback", "Feedback", 0.0f, 0.9f, 0.3f };
    return d;
}
const auto kReverseParams = makeReverseParams();

// Input gate: returns 1 (open) or 0 (closed).
double gateOpen (int choice, double elapsedQuarters, const TransportInfo& t)
{
    if (choice <= 0)
        return 1.0;
    const int base = (choice - 1) / 3;           // 0: 1/4, 1: 1/8, 2: 1/16
    const int kind = (choice - 1) % 3;           // 0: once, 1: ---, 2: -
    const double len = 1.0 / (double) (1 << base); // quarters
    if (kind == 0)
        return elapsedQuarters < len ? 1.0 : 0.0;
    const double pos = t.isPlaying ? t.ppqAtBlockStart : elapsedQuarters;
    const double cycle = kind == 1 ? 4.0 * len : 2.0 * len;
    const double inCycle = pos - std::floor (pos / cycle) * cycle;
    return inCycle < len ? 1.0 : 0.0;
}
} // namespace

// ============================================================ PitchDubDelay

std::span<const ParamDesc> PitchDubDelay::params() const noexcept { return { kDubParams.data(), kDubParams.size() }; }

float PitchDubDelay::defaultMacroAmount (size_t p) const noexcept { return p == Feedback ? 0.3f : 0.0f; }

void PitchDubDelay::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    sinc.prepare (info.quality == QualityMode::Quality ? 32 : 16);
    const int maxDelay = (int) std::ceil ((std::max (kMaxSyncSeconds, 2.0) + kPitchWindowSeconds) * sampleRate);
    for (auto& l : lines)
        l.allocate (maxDelay);
    for (auto& h : heads)
        h.setWindow (kPitchWindowSeconds * sampleRate);
    for (auto& t : time)
        t.prepare (sampleRate, 0.05);
    reset();
}

void PitchDubDelay::reset() noexcept
{
    for (auto& l : lines)
        l.clear();
    for (auto& h : heads)
        h.reset();
    filters = {};
    lastOut = {};
    gateGain = 1.0;
    gateElapsed = 0.0;
    first = true;
}

void PitchDubDelay::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const auto& d = kDubParams;
    const bool sync = d[TimeMode].toIndex (p[TimeMode]) == 0;
    const bool link = d[Link].toIndex (p[Link]) == 1;
    const double tl = delaySamples (sync, d[TimeL].toIndex (p[TimeL]), d[TimeLms].fromNormalised (p[TimeLms]), ctx.transport, sampleRate);
    const double tr = link ? tl
                           : delaySamples (sync, d[TimeR].toIndex (p[TimeR]), d[TimeRms].fromNormalised (p[TimeRms]), ctx.transport, sampleRate);
    // Very slow tempos: the longest time the lines can hold.
    const double longest = std::max (kMaxSyncSeconds, 2.0) * sampleRate;
    const double target[2] = { std::min (tl, longest), std::min (tr, longest) };
    const float fb = d[Feedback].fromNormalised (p[Feedback]);
    const int gateChoice = d[InputGate].toIndex (p[InputGate]);
    const double semis = d[Pitch].fromNormalised (p[Pitch]);
    const bool pitched = std::abs (semis) > 0.01;
    const double ratio = std::pow (2.0, semis / 12.0);
    const int filterType = d[FilterType].toIndex (p[FilterType]);
    const int follow = d[FilterFollow].toIndex (p[FilterFollow]);
    const bool pingPong = d[PingPong].toIndex (p[PingPong]) == 1;

    // Cutoff follows pitch at 2 octaves per octave (clearly audible).
    double cutoff = d[Cutoff].fromNormalised (p[Cutoff]);
    if (follow == 1) cutoff *= std::pow (2.0, 2.0 * semis / 12.0);
    if (follow == 2) cutoff *= std::pow (2.0, -2.0 * semis / 12.0);
    cutoff = std::clamp (cutoff, 20.0, sampleRate * 0.49);
    const double g = std::tan (kPi * cutoff / sampleRate);
    const double k = 1.0 / (0.7071 + 6.0 * d[Resonance].fromNormalised (p[Resonance]));
    const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;

    silenceWindow = std::max (0.2, 2.5 * std::max (target[0], target[1]) / sampleRate);

    if (first)
    {
        time[0].reset (target[0]);
        time[1].reset (target[1]);
        first = false;
    }

    const double gateCoef = std::exp (-1.0 / (0.002 * sampleRate));
    const double qps = ctx.transport.quartersPerSample();
    const double halfWindow = heads[0].getWindow() * 0.5;

    for (int i = 0; i < io.numSamples; ++i)
    {
        const double open = gateOpen (gateChoice, gateElapsed * qps, ctx.transport.advanced (i));
        gateGain = open + gateCoef * (gateGain - open);
        gateElapsed += 1.0;

        // Read the echoes first (the newest sample in the line is the
        // previous one, hence delay - 1), then write input + feedback, so
        // the echo loop is exactly one delay time long.
        float out[2];
        for (int c = 0; c < 2; ++c)
        {
            const double dt = std::max (2.0, time[(size_t) c].process (target[c])) - 1.0;
            double y = pitched ? heads[(size_t) c].read (lines[(size_t) c], sinc, std::max (8.0, dt - halfWindow), ratio)
                               : lines[(size_t) c].readSinc (sinc, dt);

            if (filterType != 0)
            {
                Svf& f = filters[(size_t) c];
                const double v3 = y - f.ic2;
                const double v1 = a1 * f.ic1 + a2 * v3;
                const double v2 = f.ic2 + a2 * f.ic1 + a3 * v3;
                f.ic1 = 2.0 * v1 - f.ic1;
                f.ic2 = 2.0 * v2 - f.ic2;
                y = filterType == 1 ? v2 : (filterType == 2 ? y - k * v1 - v2 : v1 * k);
            }
            out[c] = (float) y;
        }

        // Feed the lines. Ping-pong: the sound enters on the left (summed to
        // mono) and the feedback crosses over, so it bounces L, R, L, R.
        const float mono = 0.5f * (io.ch[0][i] + io.ch[1][i]);
        for (int c = 0; c < 2; ++c)
        {
            const float back = out[pingPong ? 1 - c : c];
            const float in = pingPong ? (c == 0 ? mono : 0.0f) : io.ch[c][i];
            lines[(size_t) c].push ((float) (in * gateGain) + std::tanh (fb * back));
            io.ch[c][i] = out[c];
        }
    }
}

// ============================================================ ReverseDelay

std::span<const ParamDesc> ReverseDelay::params() const noexcept { return { kReverseParams.data(), kReverseParams.size() }; }

float ReverseDelay::defaultMacroAmount (size_t p) const noexcept { return p == Feedback ? 0.3f : 0.0f; }

void ReverseDelay::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    // A reversed chunk reads up to two chunk lengths back.
    const int maxDelay = (int) std::ceil (2.0 * std::max (kMaxSyncSeconds, 2.0) * sampleRate) + 8;
    for (auto& l : lines)
        l.allocate (maxDelay);
    reset();
}

void ReverseDelay::reset() noexcept
{
    for (auto& l : lines)
        l.clear();
    chunk = { 0, 0 };
    pos = { 0, 0 };
    lastOut = {};
}

void ReverseDelay::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const auto& d = kReverseParams;
    const bool sync = d[TimeMode].toIndex (p[TimeMode]) == 0;
    const bool link = d[Link].toIndex (p[Link]) == 1;
    const double tl = delaySamples (sync, d[TimeL].toIndex (p[TimeL]), d[TimeLms].fromNormalised (p[TimeLms]), ctx.transport, sampleRate);
    const double tr = link ? tl
                           : delaySamples (sync, d[TimeR].toIndex (p[TimeR]), d[TimeRms].fromNormalised (p[TimeRms]), ctx.transport, sampleRate);
    const int64_t maxChunk = (int64_t) (std::max (kMaxSyncSeconds, 2.0) * sampleRate);
    const int64_t target[2] = { std::clamp<int64_t> (std::llround (tl), 64, maxChunk),
                                std::clamp<int64_t> (std::llround (tr), 64, maxChunk) };
    const float fade = d[Fade].fromNormalised (p[Fade]);
    const float fb = d[Feedback].fromNormalised (p[Feedback]);
    silenceWindow = std::max (0.2, 2.5 * (double) std::max (target[0], target[1]) / sampleRate);

    for (int c = 0; c < 2; ++c)
    {
        auto& T = chunk[(size_t) c];
        auto& t = pos[(size_t) c];
        if (T == 0)
            T = target[c];
        for (int i = 0; i < io.numSamples; ++i)
        {
            lines[(size_t) c].push (io.ch[c][i] + fb * lastOut[(size_t) c]);

            // Position t in the current chunk plays the previous chunk from
            // its end: that sample is 2t + 1 samples old.
            const double fadeLen = std::max (1.0, fade * (double) T);
            const double env = std::min ({ 1.0, (double) (t + 1) / fadeLen, (double) (T - t) / fadeLen });
            const float y = (float) (lines[(size_t) c].at (2 * t + 1) * env);
            lastOut[(size_t) c] = y;
            io.ch[c][i] = y;

            if (++t >= T)
            {
                t = 0;
                T = target[c]; // time changes take effect on chunk boundaries (no glitches)
            }
        }
    }
}

} // namespace mod8::fx
