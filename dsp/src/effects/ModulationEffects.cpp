#include "mod8/effects/ModulationEffects.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

namespace
{
const char* const kFlangerModes[] = { "Normal", "Through-Zero" };
const char* const kStageNames[] = { "2", "4", "6", "8", "12" };
constexpr int kStageCounts[] = { 2, 4, 6, 8, 12 };
const char* const kChorusModes[] = { "Classic", "Wide" };

constexpr double kFlangerSweepMs = 8.0;   // depth 100% in normal mode
constexpr double kTzSweepMs = 2.5;        // depth 100% either side of the reference
constexpr double kPhaserOctaves = 2.5;    // depth 100%: +-2.5 octaves
constexpr double kChorusDepthMs = 4.0;    // depth 100%: +-4 ms

std::array<ParamDesc, FlangerEffect::NumParams> makeFlangerParams()
{
    using P = FlangerEffect;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::Mode] = { "mode", "Mode", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kFlangerModes };
    d[P::Delay] = { "delay", "Delay", 0.5f, 20.0f, 1.5f, 1.0f, 0, "ms", nullptr, true };
    d[P::Depth] = { "depth", "Depth", 0.0f, 1.0f, 0.5f };
    d[P::RateMode] = InternalLfo::modeDesc();
    d[P::RateSync] = InternalLfo::syncDesc (2.0f); // 2 bars
    d[P::RateHz] = InternalLfo::hzDesc (0.2f);
    d[P::Wave] = InternalLfo::waveDesc();
    d[P::StereoPhase] = { "stereo", "Stereo Phase", 0.0f, 180.0f, 90.0f, 1.0f, 0, "deg" };
    d[P::Feedback] = { "feedback", "Feedback", -0.95f, 0.95f, 0.5f };
    d[P::Tone] = { "tone", "Tone", -1.0f, 1.0f, 0.0f };
    return d;
}
const auto kFlangerParams = makeFlangerParams();

std::array<ParamDesc, PhaserEffect::NumParams> makePhaserParams()
{
    using P = PhaserEffect;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::Stages] = { "stages", "Stages", 0.0f, 4.0f, 1.0f, 1.0f, 5, "", kStageNames };
    d[P::Center] = { "center", "Center", 100.0f, 8000.0f, 800.0f, 1.0f, 0, "Hz", nullptr, true };
    d[P::Depth] = { "depth", "Depth", 0.0f, 1.0f, 0.6f };
    d[P::RateMode] = InternalLfo::modeDesc();
    d[P::RateSync] = InternalLfo::syncDesc (3.0f); // 1 bar
    d[P::RateHz] = InternalLfo::hzDesc (0.3f);
    d[P::Wave] = InternalLfo::waveDesc();
    d[P::StereoPhase] = { "stereo", "Stereo Phase", 0.0f, 180.0f, 90.0f, 1.0f, 0, "deg" };
    d[P::Feedback] = { "feedback", "Feedback", -0.95f, 0.95f, 0.3f };
    return d;
}
const auto kPhaserParams = makePhaserParams();

std::array<ParamDesc, ChorusEffect::NumParams> makeChorusParams()
{
    using P = ChorusEffect;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::Mode] = { "mode", "Mode", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kChorusModes };
    d[P::Voices] = { "voices", "Voices (Wide)", 3.0f, 6.0f, 4.0f, 1.0f, 4, "" };
    d[P::Delay] = { "delay", "Delay", 5.0f, 40.0f, 15.0f, 1.0f, 0, "ms", nullptr, true };
    d[P::Depth] = { "depth", "Depth", 0.0f, 1.0f, 0.4f };
    d[P::RateMode] = InternalLfo::modeDesc();
    d[P::RateSync] = InternalLfo::syncDesc (3.0f);
    d[P::RateHz] = InternalLfo::hzDesc (0.6f);
    d[P::Wave] = InternalLfo::waveDesc();
    d[P::Spread] = { "spread", "Stereo Spread", 0.0f, 1.0f, 1.0f };
    d[P::Feedback] = { "feedback", "Feedback", -0.9f, 0.9f, 0.0f };
    d[P::RateMode].defaultValue = 1.0f; // chorus defaults to a free rate
    return d;
}
const auto kChorusParams = makeChorusParams();

template <size_t N>
void configureLfo (InternalLfo& lfo, const std::array<ParamDesc, N>& d, const float* p, int modeIdx, int syncIdx,
                   int hzIdx, const ProcessContext& ctx, double sr)
{
    lfo.configure (d[(size_t) modeIdx].toIndex (p[modeIdx]) == 0, d[(size_t) syncIdx].toIndex (p[syncIdx]),
                   d[(size_t) hzIdx].fromNormalised (p[hzIdx]), ctx.transport, sr);
}
} // namespace

// ============================================================ Flanger

std::span<const ParamDesc> FlangerEffect::params() const noexcept { return { kFlangerParams.data(), kFlangerParams.size() }; }

float FlangerEffect::defaultMacroAmount (size_t p) const noexcept { return p == Feedback ? 0.4f : 0.0f; }

void FlangerEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    sinc.prepare (info.quality == QualityMode::Quality ? 32 : 16);
    for (auto& l : lines)
        l.allocate ((int) std::ceil ((20.0 + kFlangerSweepMs + kReferenceMs + kTzSweepMs) * 0.001 * sampleRate) + 64);
    delaySmooth.prepare (sampleRate, 0.03);
    reset();
}

void FlangerEffect::reset() noexcept
{
    for (auto& l : lines)
        l.clear();
    toneState = {};
    lastWet = {};
    lfo.reset (7);
    first = true;
}

void FlangerEffect::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const auto& d = kFlangerParams;
    const bool throughZero = d[Mode].toIndex (p[Mode]) == 1;
    const double delayMs = d[Delay].fromNormalised (p[Delay]);
    const double depth = d[Depth].fromNormalised (p[Depth]);
    const auto wave = (InternalLfo::Wave) d[Wave].toIndex (p[Wave]);
    const double stereo = d[StereoPhase].fromNormalised (p[StereoPhase]) / 360.0;
    const float fb = d[Feedback].fromNormalised (p[Feedback]);
    const float tone = d[Tone].fromNormalised (p[Tone]);
    configureLfo (lfo, d, p, RateMode, RateSync, RateHz, ctx, sampleRate);

    // Tone: one-pole low-pass (tone < 0) or high-pass (tone > 0) in the loop.
    const double toneHz = tone < 0.0f ? 20000.0 * std::pow (0.05, (double) -tone) : 20.0 * std::pow (500.0, (double) tone);
    const double toneCoef = std::exp (-2.0 * kPi * std::min (toneHz, sampleRate * 0.45) / sampleRate);

    const double msToSamples = 0.001 * sampleRate;
    const double minDelay = sinc.getHalfTaps() + 2.0;
    const double ref = kReferenceMs * msToSamples;
    const double edge = std::exp (-1.0 / (0.003 * sampleRate)); // softens the jump of the saw waves
    const bool snap = first;
    if (first)
    {
        delaySmooth.reset (delayMs);
        first = false;
    }

    for (int i = 0; i < io.numSamples; ++i)
    {
        const double cycles = lfo.phaseAt (i);
        const double dMs = delaySmooth.process (delayMs);
        for (int c = 0; c < 2; ++c)
        {
            const float v = lfo.value (wave, cycles, c == 1 ? stereo : 0.0);
            const float x = io.ch[c][i];
            RingBuffer& line = lines[(size_t) c];

            double swept;
            if (throughZero)
                swept = ref + depth * kTzSweepMs * msToSamples * v; // passes through the reference
            else
                swept = (dMs + depth * kFlangerSweepMs * (0.5 + 0.5 * v)) * msToSamples;
            double& sm = sweptSmooth[(size_t) c];
            sm = snap && i == 0 ? swept : swept + edge * (sm - swept);
            swept = std::max (sm, minDelay);
            // Read before writing: newest sample in the line is the previous one.
            const float y = line.readSinc (sinc, swept - 1.0);
            const float reference = throughZero ? line.readSinc (sinc, ref - 1.0) : x;

            double& ts = toneState[(size_t) c];
            double fbSig;
            if (tone < 0.0f)
            {
                ts = y + toneCoef * (ts - y);
                fbSig = ts;
            }
            else if (tone > 0.0f)
            {
                ts = y + toneCoef * (ts - y);
                fbSig = y - ts;
            }
            else
            {
                fbSig = y;
            }

            line.push (x + std::tanh (fb * (float) fbSig));
            io.ch[c][i] = 0.5f * (reference + y);
        }
    }
}

// ============================================================ Phaser

std::span<const ParamDesc> PhaserEffect::params() const noexcept { return { kPhaserParams.data(), kPhaserParams.size() }; }

float PhaserEffect::defaultMacroAmount (size_t p) const noexcept { return p == Feedback ? 0.4f : 0.0f; }

void PhaserEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    reset();
}

void PhaserEffect::reset() noexcept
{
    for (auto& a : x1) a.fill (0.0);
    for (auto& a : y1) a.fill (0.0);
    lastWet = {};
    lfo.reset (11);
}

void PhaserEffect::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const auto& d = kPhaserParams;
    const int stages = kStageCounts[d[Stages].toIndex (p[Stages])];
    const double center = d[Center].fromNormalised (p[Center]);
    const double depth = d[Depth].fromNormalised (p[Depth]);
    const auto wave = (InternalLfo::Wave) d[Wave].toIndex (p[Wave]);
    const double stereo = d[StereoPhase].fromNormalised (p[StereoPhase]) / 360.0;
    const double fb = d[Feedback].fromNormalised (p[Feedback]);
    configureLfo (lfo, d, p, RateMode, RateSync, RateHz, ctx, sampleRate);

    for (int i = 0; i < io.numSamples; ++i)
    {
        const double cycles = lfo.phaseAt (i);
        for (int c = 0; c < 2; ++c)
        {
            const float v = lfo.value (wave, cycles, c == 1 ? stereo : 0.0);
            const double f = std::clamp (center * std::pow (2.0, kPhaserOctaves * depth * v), 20.0, sampleRate * 0.45);
            const double t = std::tan (kPi * f / sampleRate);
            const double a = (t - 1.0) / (t + 1.0);

            const double x = io.ch[c][i];
            double u = x + std::tanh (fb * lastWet[(size_t) c]);
            for (int s = 0; s < stages; ++s)
            {
                // First-order all-pass: -90 degrees at f.
                const double y = a * u + x1[(size_t) c][(size_t) s] - a * y1[(size_t) c][(size_t) s];
                x1[(size_t) c][(size_t) s] = u;
                y1[(size_t) c][(size_t) s] = std::abs (y) < 1e-30 ? 0.0 : y;
                u = y;
            }
            lastWet[(size_t) c] = u;
            io.ch[c][i] = (float) (0.5 * (x + u));
        }
    }
}

// ============================================================ Chorus

std::span<const ParamDesc> ChorusEffect::params() const noexcept { return { kChorusParams.data(), kChorusParams.size() }; }

float ChorusEffect::defaultMacroAmount (size_t p) const noexcept { return p == Depth ? 0.4f : 0.0f; }

void ChorusEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    sinc.prepare (info.quality == QualityMode::Quality ? 32 : 16);
    line.allocate ((int) std::ceil ((40.0 * 1.2 + kChorusDepthMs) * 0.001 * sampleRate) + 64);
    reset();
}

void ChorusEffect::reset() noexcept
{
    line.clear();
    delaySmooth.fill (-1.0);
    lfo.reset (13);
    lastWet = 0.0f;
}

void ChorusEffect::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const auto& d = kChorusParams;
    const bool wide = d[Mode].toIndex (p[Mode]) == 1;
    const int n = wide ? (int) std::lround (d[Voices].fromNormalised (p[Voices])) : 2;
    const double delayMs = d[Delay].fromNormalised (p[Delay]);
    const double depth = d[Depth].fromNormalised (p[Depth]);
    const auto wave = (InternalLfo::Wave) d[Wave].toIndex (p[Wave]);
    const float spread = d[Spread].fromNormalised (p[Spread]);
    const float fb = d[Feedback].fromNormalised (p[Feedback]);
    configureLfo (lfo, d, p, RateMode, RateSync, RateHz, ctx, sampleRate);

    // Per-voice phase, rate detune, delay offset and pan.
    double phaseOff[kMaxVoices], rateMul[kMaxVoices], delayMul[kMaxVoices];
    float gl[kMaxVoices], gr[kMaxVoices];
    for (int k = 0; k < n; ++k)
    {
        const double pos = n > 1 ? (double) k / (n - 1) * 2.0 - 1.0 : 0.0; // -1..1
        phaseOff[k] = (double) k / n;
        rateMul[k] = wide ? 1.0 + 0.07 * pos : 1.0;
        delayMul[k] = wide ? 1.0 + 0.15 * pos : 1.0;
        panGains (spread * (float) pos, gl[k], gr[k]);
    }
    const float norm = 1.0f / std::sqrt ((float) n);
    const double msToSamples = 0.001 * sampleRate;
    const double minDelay = sinc.getHalfTaps() + 2.0;
    const double edge = std::exp (-1.0 / (0.003 * sampleRate)); // softens the jump of the saw waves
    for (int i = 0; i < io.numSamples; ++i)
    {
        const double cycles = lfo.phaseAt (i);
        float sumL = 0.0f, sumR = 0.0f, sum = 0.0f;
        for (int k = 0; k < n; ++k)
        {
            const float v = lfo.value (wave, cycles * rateMul[k], phaseOff[k]);
            const double wanted = (delayMs * delayMul[k] + depth * kChorusDepthMs * v) * msToSamples;
            double& sm = delaySmooth[(size_t) k];
            sm = sm < 0.0 ? wanted : wanted + edge * (sm - wanted);
            const double dly = std::max (minDelay, sm);
            const float y = line.readSinc (sinc, dly - 1.0);
            sumL += y * gl[k];
            sumR += y * gr[k];
            sum += y;
        }
        const float mono = 0.5f * (io.ch[0][i] + io.ch[1][i]);
        line.push (mono + std::tanh (fb * lastWet));
        lastWet = sum / (float) n;

        io.ch[0][i] = 0.5f * io.ch[0][i] + 0.5f * norm * sumL;
        io.ch[1][i] = 0.5f * io.ch[1][i] + 0.5f * norm * sumR;
    }
}

} // namespace mod8::fx
