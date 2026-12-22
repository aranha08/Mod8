#include "mod8/effects/FilterEffect.h"

#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

namespace
{
const char* const kTypeNames[] = { "LP 12", "LP 24", "HP 12", "HP 24", "BP 12", "BP 24", "Ladder 24" };

std::array<ParamDesc, FilterEffect::NumParams> makeParams()
{
    std::array<ParamDesc, FilterEffect::NumParams> d {};
    d[FilterEffect::Type] = { "type", "Type", 0.0f, 6.0f, 0.0f, 1.0f, 7, "", kTypeNames };
    d[FilterEffect::Cutoff] = { "cutoff", "Cutoff", 20.0f, 20000.0f, 20000.0f, 1.0f, 0, "Hz", nullptr, true };
    d[FilterEffect::Resonance] = { "reso", "Resonance", 0.0f, 1.0f, 0.2f };
    d[FilterEffect::Drive] = { "drive", "Drive", 0.0f, 24.0f, 0.0f, 1.0f, 0, "dB" };
    return d;
}
const auto kParams = makeParams();

// Soft saturation with unity small-signal gain scaled up by sqrt(g), so
// drive both colours and (moderately) pushes the level.
inline float drive (float x, float g, float makeup) noexcept { return std::tanh (g * x) / g * makeup; }
} // namespace

std::span<const ParamDesc> FilterEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

float FilterEffect::defaultMacroAmount (size_t p) const noexcept
{
    // Knob closes the (default low-pass) filter and adds a little resonance.
    if (p == Cutoff)
        return -0.85f;
    if (p == Resonance)
        return 0.3f;
    return 0.0f;
}

void FilterEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    quality = info.quality;
    reset();
}

void FilterEffect::reset() noexcept
{
    for (auto& c : channels)
        c.reset();
    oversampler.reset();
    lastLogCutoff = -1.0;
}

void FilterEffect::Svf::tick (double x, double g, double k, double& lp, double& bp, double& hp) noexcept
{
    // Cytomic / Zavalishin trapezoidal SVF.
    const double a1 = 1.0 / (1.0 + g * (g + k));
    const double a2 = g * a1;
    const double a3 = g * a2;
    const double v3 = x - ic2;
    const double v1 = a1 * ic1 + a2 * v3;
    const double v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0 * v1 - ic1;
    ic2 = 2.0 * v2 - ic2;
    if (std::abs (ic1) < 1e-30) ic1 = 0.0;
    if (std::abs (ic2) < 1e-30) ic2 = 0.0;
    lp = v2;
    bp = v1;
    hp = x - k * v1 - v2;
}

double FilterEffect::Ladder::tick (double x, double g, double k) noexcept
{
    // Zero-delay-feedback 4-pole ladder (Zavalishin), with a tanh at the
    // feedback summing point for analog-style compression of the resonance.
    const double G = g / (1.0 + g);
    const double inv = 1.0 / (1.0 + g);
    // Each one-pole: y = G * in + s / (1 + g)
    const double S = G * G * G * s[0] * inv + G * G * s[1] * inv + G * s[2] * inv + s[3] * inv;
    const double G4 = G * G * G * G;
    const double y4 = (G4 * x + S) / (1.0 + k * G4);
    double u = std::tanh (x - k * y4);

    for (int i = 0; i < 4; ++i)
    {
        const double v = (u - s[(size_t) i]) * G;
        const double y = v + s[(size_t) i];
        s[(size_t) i] = y + v;
        if (std::abs (s[(size_t) i]) < 1e-30)
            s[(size_t) i] = 0.0;
        u = y;
    }
    return u;
}

void FilterEffect::process (const StereoBlock& io, const float* p, const ProcessContext&) noexcept
{
    const int n = io.numSamples;
    const auto type = (FilterType) kParams[Type].toIndex (p[Type]);
    const float res = kParams[Resonance].fromNormalised (p[Resonance]);
    const float driveDb = kParams[Drive].fromNormalised (p[Drive]);
    const bool useDrive = driveDb > 0.01f;
    const float g = dbToGain (driveDb);
    const float makeup = std::sqrt (g);

    // Interpolate cutoff per sample in the log domain (no zipper on sweeps).
    const double nyquistGuard = sampleRate * 0.49;
    const double targetLog = std::log (std::min ((double) kParams[Cutoff].fromNormalised (p[Cutoff]), nyquistGuard));
    if (lastLogCutoff < 0.0)
        lastLogCutoff = targetLog;
    const double logStep = (targetLog - lastLogCutoff) / n;

    // Resonance -> damping. Never reaches self-oscillation.
    const double q12 = 0.7071 + res * 9.0;
    const double qStage1 = 0.5412, qStage2 = 1.3066 + res * 9.0;
    const double ladderK = res * 3.6; // < 4: no self-oscillation
    const double ladderComp = 1.0 + 0.5 * ladderK;

    for (int i = 0; i < n; ++i)
    {
        lastLogCutoff += logStep;
        const double fc = std::exp (lastLogCutoff);
        const double gc = std::tan (kPi * fc / sampleRate);

        for (int c = 0; c < kNumChannels; ++c)
        {
            float x = io.ch[c][i];
            if (quality == QualityMode::Quality)
                x = oversampler.process (c, x, [&] (float v) { return useDrive ? drive (v, g, makeup) : v; });
            else if (useDrive)
                x = drive (x, g, makeup);

            Channel& ch = channels[(size_t) c];
            double lp, bp, hp, y = x;
            switch (type)
            {
                case FilterType::LP12: ch.a.tick (x, gc, 1.0 / q12, lp, bp, hp); y = lp; break;
                case FilterType::HP12: ch.a.tick (x, gc, 1.0 / q12, lp, bp, hp); y = hp; break;
                case FilterType::BP12: ch.a.tick (x, gc, 1.0 / q12, lp, bp, hp); y = bp / q12; break;
                case FilterType::LP24:
                    ch.a.tick (x, gc, 1.0 / qStage1, lp, bp, hp);
                    ch.b.tick (lp, gc, 1.0 / qStage2, lp, bp, hp);
                    y = lp;
                    break;
                case FilterType::HP24:
                    ch.a.tick (x, gc, 1.0 / qStage1, lp, bp, hp);
                    ch.b.tick (hp, gc, 1.0 / qStage2, lp, bp, hp);
                    y = hp;
                    break;
                case FilterType::BP24:
                    ch.a.tick (x, gc, 1.0 / q12, lp, bp, hp);
                    ch.b.tick (bp / q12, gc, 1.0 / q12, lp, bp, hp);
                    y = bp / q12;
                    break;
                case FilterType::Ladder24:
                    y = ch.ladder.tick (x * ladderComp, gc, ladderK);
                    break;
            }
            io.ch[c][i] = (float) y;
        }
    }
    lastLogCutoff = targetLog;
}

} // namespace mod8::fx
