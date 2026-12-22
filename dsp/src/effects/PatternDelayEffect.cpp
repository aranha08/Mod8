#include "mod8/effects/PatternDelayEffect.h"

#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

namespace
{
// Sync choices: kRates[2] (1/2) .. kRates[14] (1/32).
constexpr int kSyncFirst = 2, kSyncLast = 14, kNumSync = kSyncLast - kSyncFirst + 1;
const char* const kSyncNames[kNumSync] = { "1/2", "1/4.", "1/2T", "1/4", "1/8.", "1/4T", "1/8",
                                           "1/16.", "1/8T", "1/16", "1/32.", "1/16T", "1/32" };
const char* const kModeNames[] = { "Sync", "Free" };
const char* const kTapNames[] = { "All", "Every 2nd", "Every 3rd" };
const char* kPatternNames[PatternDelayEffect::kNumPatterns];

constexpr double kMaxUnitSeconds = 3.0;   // 1/2 note at 40 BPM
constexpr double kMaxTapUnits = 8.5;
constexpr double kPitchWindowSeconds = 0.04;

using Tap = PatternDelayEffect::Tap;
using PatternDef = PatternDelayEffect::PatternDef;

std::array<Tap, 8> straight (std::array<float, 8> semis, std::array<float, 8> pans)
{
    std::array<Tap, 8> t {};
    for (int k = 0; k < 8; ++k)
        t[(size_t) k] = { (float) (k + 1), semis[(size_t) k], pans[(size_t) k], 1.0f };
    return t;
}

std::array<Tap, 8> timed (std::array<float, 8> times, std::array<float, 8> semis, std::array<float, 8> pans)
{
    std::array<Tap, 8> t {};
    for (int k = 0; k < 8; ++k)
        t[(size_t) k] = { times[(size_t) k], semis[(size_t) k], pans[(size_t) k], 1.0f };
    return t;
}

constexpr std::array<float, 8> kNoPitch {};
constexpr std::array<float, 8> kAltPan { -0.5f, 0.5f, -0.5f, 0.5f, -0.5f, 0.5f, -0.5f, 0.5f };
constexpr std::array<float, 8> kPingPong { -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f };
constexpr std::array<float, 8> kSweepPan { -1.0f, -0.7f, -0.4f, -0.1f, 0.1f, 0.4f, 0.7f, 1.0f };
constexpr std::array<float, 8> kCentre {};

std::array<PatternDef, PatternDelayEffect::kNumPatterns> makePatterns()
{
    std::array<PatternDef, PatternDelayEffect::kNumPatterns> p {};
    p[0] = { "Straight", straight (kNoPitch, kAltPan) };
    p[1] = { "Ping Pong", straight (kNoPitch, kPingPong) };
    p[2] = { "Rising", straight ({ 0, 2, 4, 5, 7, 9, 11, 12 }, kSweepPan) };
    p[3] = { "Falling", straight ({ 0, -2, -4, -5, -7, -9, -11, -12 }, kSweepPan) };
    p[4] = { "Octave Bounce", straight ({ 0, 12, 0, 12, 0, 12, 0, 12 }, kPingPong) };
    p[5] = { "Octave Drop", straight ({ 0, -12, 0, -12, 0, -12, 0, -12 }, kPingPong) };
    p[6] = { "Fifths", straight ({ 0, 7, 12, 7, 0, 7, 12, 7 }, kAltPan) };
    p[7] = { "Major Arp", straight ({ 0, 4, 7, 12, 7, 4, 0, 4 }, kAltPan) };
    p[8] = { "Minor Arp", straight ({ 0, 3, 7, 12, 7, 3, 0, 3 }, kAltPan) };
    p[9] = { "Dotted", timed ({ 0.75f, 1.5f, 2.25f, 3.0f, 3.75f, 4.5f, 5.25f, 6.0f }, kNoPitch, kPingPong) };
    p[10] = { "Triplet", timed ({ 0.667f, 1.333f, 2.0f, 2.667f, 3.333f, 4.0f, 4.667f, 5.333f }, kNoPitch, kAltPan) };
    p[11] = { "Swing", timed ({ 1.0f, 1.667f, 3.0f, 3.667f, 5.0f, 5.667f, 7.0f, 7.667f }, kNoPitch, kPingPong) };
    p[12] = { "Accelerate", timed ({ 1.0f, 1.9f, 2.7f, 3.4f, 4.0f, 4.5f, 4.9f, 5.2f }, { 0, 1, 2, 3, 4, 5, 6, 7 }, kSweepPan) };
    p[13] = { "Slow Down", timed ({ 1.0f, 1.3f, 1.8f, 2.5f, 3.4f, 4.5f, 5.8f, 7.3f }, { 0, -1, -2, -3, -4, -5, -6, -7 }, kSweepPan) };
    p[14] = { "Scatter", timed ({ 0.5f, 1.25f, 1.75f, 3.0f, 3.5f, 4.75f, 6.0f, 6.5f },
                                { 0, 12, -5, 7, -12, 5, 19, 0 }, { 0.8f, -0.6f, 0.2f, -1.0f, 0.5f, -0.2f, 1.0f, -0.4f }) };
    p[15] = { "Tape Fall", straight ({ 0, -1, -2, -3, -4, -5, -6, -7 }, kCentre) };
    for (int k = 0; k < PatternDelayEffect::kNumPatterns; ++k)
        kPatternNames[k] = p[(size_t) k].name;
    return p;
}
const auto kPatterns = makePatterns();

std::array<ParamDesc, PatternDelayEffect::NumParams> makeParams()
{
    std::array<ParamDesc, PatternDelayEffect::NumParams> d {};
    d[PatternDelayEffect::TimeMode] = { "timeMode", "Time Mode", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kModeNames };
    d[PatternDelayEffect::TimeSync] = { "timeSync", "Time", 0.0f, (float) (kNumSync - 1), 6.0f, 1.0f, kNumSync, "", kSyncNames };
    d[PatternDelayEffect::TimeMs] = { "timeMs", "Time (ms)", 10.0f, 1000.0f, 250.0f, 1.0f, 0, "ms", nullptr, true };
    d[PatternDelayEffect::Pattern] = { "pattern", "Pattern", 0.0f, 15.0f, 0.0f, 1.0f, 16, "", kPatternNames };
    d[PatternDelayEffect::Amount] = { "amount", "Pitch Amount", 0.0f, 1.0f, 0.5f };
    d[PatternDelayEffect::Decay] = { "decay", "Decay", 0.0f, 1.0f, 0.5f };
    d[PatternDelayEffect::Taps] = { "taps", "Taps", 0.0f, 2.0f, 0.0f, 1.0f, 3, "", kTapNames };
    d[PatternDelayEffect::Feedback] = { "feedback", "Feedback", 0.0f, 0.9f, 0.0f };
    return d;
}
const auto kParams = makeParams();
} // namespace

const std::array<PatternDelayEffect::PatternDef, PatternDelayEffect::kNumPatterns>& PatternDelayEffect::patterns() noexcept
{
    return kPatterns;
}

std::span<const ParamDesc> PatternDelayEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

float PatternDelayEffect::defaultMacroAmount (size_t p) const noexcept
{
    if (p == Amount) return 0.4f;
    if (p == Feedback) return 0.3f;
    return 0.0f;
}

void PatternDelayEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    sinc.prepare (info.quality == QualityMode::Quality ? 32 : 16);
    const int maxDelay = (int) std::ceil ((kMaxUnitSeconds * kMaxTapUnits + kPitchWindowSeconds) * sampleRate);
    for (auto& l : lines)
        l.allocate (maxDelay);
    for (auto& ch : heads)
        for (auto& h : ch)
            h.setWindow (kPitchWindowSeconds * sampleRate);
    timeSmoother.prepare (sampleRate, 0.05);
    reset();
}

void PatternDelayEffect::reset() noexcept
{
    for (auto& l : lines)
        l.clear();
    for (auto& ch : heads)
        for (auto& h : ch)
            h.reset();
    feedbackSample = {};
    first = true;
}

void PatternDelayEffect::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const bool sync = kParams[TimeMode].toIndex (p[TimeMode]) == 0;
    double unit;
    if (sync)
        unit = rateQuarters (kSyncFirst + kParams[TimeSync].toIndex (p[TimeSync]), ctx.transport) * ctx.transport.samplesPerQuarter();
    else
        unit = kParams[TimeMs].fromNormalised (p[TimeMs]) * 0.001 * sampleRate;
    unit = std::min (unit, kMaxUnitSeconds * sampleRate);

    const PatternDef& pat = kPatterns[(size_t) kParams[Pattern].toIndex (p[Pattern])];
    const float amount = kParams[Amount].fromNormalised (p[Amount]);
    const float decayFactor = 0.35f + 0.65f * kParams[Decay].fromNormalised (p[Decay]);
    const int every = 1 + kParams[Taps].toIndex (p[Taps]);
    const float fb = kParams[Feedback].fromNormalised (p[Feedback]);

    int lastTap = 0;
    float level = 1.0f;
    for (int k = 0; k < kNumTaps; ++k)
    {
        const bool on = (k % every) == 0;
        tapGains[(size_t) k] = on ? level * pat.taps[(size_t) k].level : 0.0f;
        if (on)
            lastTap = k;
        level *= decayFactor;
    }
    silenceWindow = std::max (0.2, 2.5 * unit / sampleRate);

    if (first)
    {
        timeSmoother.reset (unit);
        first = false;
    }

    const double halfWindow = heads[0][0].getWindow() * 0.5;
    double ratios[kNumTaps];
    bool pitchedTap[kNumTaps];
    float panL[kNumTaps], panR[kNumTaps];
    for (int k = 0; k < kNumTaps; ++k)
    {
        const double semis = pat.taps[(size_t) k].semis * amount;
        pitchedTap[k] = std::abs (semis) > 0.01;
        ratios[k] = std::pow (2.0, semis / 12.0);
        panGains (pat.taps[(size_t) k].pan, panL[k], panR[k]);
    }
    for (int i = 0; i < io.numSamples; ++i)
    {
        const double u = timeSmoother.process (unit);
        for (int c = 0; c < 2; ++c)
            lines[(size_t) c].push (io.ch[c][i] + feedbackSample[(size_t) c] * fb);

        float outL = 0.0f, outR = 0.0f;
        for (int k = 0; k < kNumTaps; ++k)
        {
            const float gain = tapGains[(size_t) k];
            const Tap& tap = pat.taps[(size_t) k];
            const double delay = std::max (1.0, tap.time * u); // delay 0 = this sample
            const bool pitched = pitchedTap[k];
            if (! pitched && gain <= 0.0f && k != lastTap)
                continue; // silent and nothing to keep running
            float v[2];
            for (int c = 0; c < 2; ++c)
            {
                // Taps always advance their pitch heads so switching taps
                // on/off or changing Amount never jumps.
                if (pitched)
                    v[c] = heads[(size_t) c][(size_t) k].read (lines[(size_t) c], sinc, std::max (8.0, delay - halfWindow), ratios[k]);
                else
                    v[c] = lines[(size_t) c].readSinc (sinc, delay);
            }

            if (k == lastTap)
            {
                feedbackSample[0] = std::tanh (v[0]);
                feedbackSample[1] = std::tanh (v[1]);
            }
            if (gain <= 0.0f)
                continue;
            outL += v[0] * gain * panL[k];
            outR += v[1] * gain * panR[k];
        }
        io.ch[0][i] = outL;
        io.ch[1][i] = outR;
    }
}

} // namespace mod8::fx
