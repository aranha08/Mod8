#include "mod8/effects/PatternFilters.h"

#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <cmath>

namespace mod8::fx
{

namespace
{
// ---------------------------------------------------------------- vowels

const char* const kVowelNames[] = { "A", "E", "I", "O", "U" };

struct Formants
{
    double f[3];
    double g[3];
};
// Classic male-voice formant frequencies and relative levels.
constexpr Formants kVowels[5] = {
    { { 730, 1090, 2440 }, { 1.0, 0.50, 0.25 } }, // A
    { { 530, 1840, 2480 }, { 1.0, 0.40, 0.25 } }, // E
    { { 270, 2290, 3010 }, { 1.0, 0.25, 0.20 } }, // I
    { { 570, 840, 2410 }, { 1.0, 0.60, 0.15 } },  // O
    { { 300, 870, 2240 }, { 1.0, 0.40, 0.10 } },  // U
};

std::array<ParamDesc, VowelFilter::NumParams> makeVowelParams()
{
    using P = VowelFilter;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::VowelA] = { "vowelA", "Vowel A", 0.0f, 4.0f, 0.0f, 1.0f, 5, "", kVowelNames };
    d[P::VowelB] = { "vowelB", "Vowel B", 0.0f, 4.0f, 2.0f, 1.0f, 5, "", kVowelNames };
    d[P::Morph] = { "morph", "Morph", 0.0f, 1.0f, 0.0f };
    d[P::Resonance] = { "reso", "Resonance", 0.0f, 1.0f, 0.6f };
    d[P::Shift] = { "shift", "Shift", -12.0f, 12.0f, 0.0f, 1.0f, 0, "st" };
    return d;
}
const auto kVowelParams = makeVowelParams();

// ---------------------------------------------------------------- sweeps

const char* const kLengthNames[] = { "1/2", "1 bar", "2 bars", "4 bars" };
const char* const kSpeedModeNames[] = { "Once", "Repeat", "Ping Pong", "Synced" };
const char* kPatternNames[FilterPattern::kNumPatterns];

constexpr int LP = 0, HP = 1, BP = 2;
std::array<SweepPattern, FilterPattern::kNumPatterns> makePatterns()
{
    std::array<SweepPattern, FilterPattern::kNumPatterns> p { {
        { "LP Open", 2, { { { 0.0f, 0.15f, LP }, { 1.0f, 1.0f, LP } } } },
        { "LP Close", 2, { { { 0.0f, 1.0f, LP }, { 1.0f, 0.15f, LP } } } },
        { "HP Rise", 2, { { { 0.0f, 0.0f, HP }, { 1.0f, 0.8f, HP } } } },
        { "HP Fall", 2, { { { 0.0f, 0.8f, HP }, { 1.0f, 0.0f, HP } } } },
        { "BP Up", 2, { { { 0.0f, 0.2f, BP }, { 1.0f, 0.9f, BP } } } },
        { "BP Down", 2, { { { 0.0f, 0.9f, BP }, { 1.0f, 0.2f, BP } } } },
        { "LP Wobble", 5, { { { 0.0f, 0.3f, LP }, { 0.25f, 0.8f, LP }, { 0.5f, 0.3f, LP }, { 0.75f, 0.8f, LP }, { 1.0f, 0.3f, LP } } } },
        { "LP Steps", 9, { { { 0.0f, 0.2f, LP }, { 0.249f, 0.2f, LP }, { 0.25f, 0.4f, LP }, { 0.499f, 0.4f, LP }, { 0.5f, 0.6f, LP },
                             { 0.749f, 0.6f, LP }, { 0.75f, 0.85f, LP }, { 0.999f, 0.85f, LP }, { 1.0f, 0.2f, LP } } } },
        { "LP to HP", 3, { { { 0.0f, 0.3f, LP }, { 0.5f, 1.0f, HP }, { 1.0f, 0.6f, HP } } } },
        { "HP to LP", 3, { { { 0.0f, 0.6f, HP }, { 0.5f, 0.0f, LP }, { 1.0f, 0.35f, LP } } } },
        { "BP Bounce", 5, { { { 0.0f, 0.3f, BP }, { 0.25f, 0.85f, BP }, { 0.5f, 0.45f, BP }, { 0.75f, 0.85f, BP }, { 1.0f, 0.3f, BP } } } },
        { "Rise & Fall", 3, { { { 0.0f, 0.15f, LP }, { 0.5f, 1.0f, LP }, { 1.0f, 0.15f, LP } } } },
        { "Fall & Rise", 3, { { { 0.0f, 1.0f, LP }, { 0.5f, 0.15f, LP }, { 1.0f, 1.0f, LP } } } },
        { "Random Steps", 9, { { { 0.0f, 0.55f, BP }, { 0.124f, 0.55f, BP }, { 0.125f, 0.3f, LP }, { 0.374f, 0.3f, LP }, { 0.375f, 0.75f, HP },
                                 { 0.624f, 0.5f, HP }, { 0.625f, 0.8f, BP }, { 0.874f, 0.6f, BP }, { 1.0f, 0.2f, LP } } } },
        { "Kick Drop", 4, { { { 0.0f, 1.0f, LP }, { 0.08f, 0.15f, LP }, { 0.9f, 0.3f, LP }, { 1.0f, 1.0f, LP } } } },
        { "Build Up", 4, { { { 0.0f, 0.0f, HP }, { 0.6f, 0.4f, HP }, { 0.95f, 0.85f, HP }, { 1.0f, 0.0f, HP } } } },
    } };
    for (int k = 0; k < FilterPattern::kNumPatterns; ++k)
        kPatternNames[k] = p[(size_t) k].name;
    return p;
}
const auto kSweeps = makePatterns();

std::array<ParamDesc, FilterPattern::NumParams> makePatternParams()
{
    using P = FilterPattern;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::Pattern] = { "pattern", "Pattern", 0.0f, 15.0f, 0.0f, 1.0f, 16, "", kPatternNames };
    d[P::Length] = { "length", "Length", 0.0f, 3.0f, 1.0f, 1.0f, 4, "", kLengthNames };
    d[P::Speed] = { "speed", "Sweep Speed", 0.0f, 1.0f, 0.5f };
    d[P::SpeedMode] = { "speedMode", "Speed Mode", 0.0f, 3.0f, 1.0f, 1.0f, 4, "", kSpeedModeNames };
    d[P::Range] = { "range", "Sweep Range", 0.0f, 1.0f, 0.8f };
    d[P::Resonance] = { "reso", "Resonance", 0.0f, 1.0f, 0.3f };
    return d;
}
const auto kPatternParams = makePatternParams();

inline double svfBand (double& ic1, double& ic2, double x, double a1, double a2, double a3, double& lp, double& bp)
{
    const double v3 = x - ic2;
    const double v1 = a1 * ic1 + a2 * v3;
    const double v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0 * v1 - ic1;
    ic2 = 2.0 * v2 - ic2;
    lp = v2;
    bp = v1;
    return v1;
}
} // namespace

// ============================================================ Vowel filter

std::span<const ParamDesc> VowelFilter::params() const noexcept { return { kVowelParams.data(), kVowelParams.size() }; }

void VowelFilter::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    reset();
}

void VowelFilter::reset() noexcept
{
    for (auto& ch : formants)
        for (auto& f : ch)
            f = {};
    lastFreq = {};
}

void VowelFilter::process (const StereoBlock& io, const float* p, const ProcessContext&) noexcept
{
    const auto& d = kVowelParams;
    const Formants& va = kVowels[d[VowelA].toIndex (p[VowelA])];
    const Formants& vb = kVowels[d[VowelB].toIndex (p[VowelB])];
    const double m = d[Morph].fromNormalised (p[Morph]);
    const double q = 4.0 + 20.0 * d[Resonance].fromNormalised (p[Resonance]);
    const double shift = std::pow (2.0, d[Shift].fromNormalised (p[Shift]) / 12.0);

    double a1[3], a2[3], a3[3], gain[3];
    double gainSum = 0.0;
    for (int f = 0; f < 3; ++f)
    {
        // Morph frequencies in the log domain, levels linearly.
        const double target = std::exp (std::log (va.f[f]) + m * (std::log (vb.f[f]) - std::log (va.f[f]))) * shift;
        // Glide over the block from the previous frequency (no zipper).
        const double fr = std::min (target, sampleRate * 0.45);
        lastFreq[(size_t) f] = fr;
        const double g = std::tan (kPi * fr / sampleRate);
        const double k = 1.0 / q;
        a1[f] = 1.0 / (1.0 + g * (g + k));
        a2[f] = g * a1[f];
        a3[f] = g * a2[f];
        gain[f] = (va.g[f] + m * (vb.g[f] - va.g[f])) * k; // k: unity-peak band-pass
        gainSum += va.g[f] + m * (vb.g[f] - va.g[f]);
    }
    // Keep the overall level roughly constant across vowels and resonance.
    const double norm = 1.5 / gainSum * std::sqrt (q / 4.0);

    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < io.numSamples; ++i)
        {
            const double x = io.ch[c][i];
            double y = 0.0;
            for (int f = 0; f < 3; ++f)
            {
                double lp, bp;
                auto& s = formants[(size_t) c][(size_t) f];
                svfBand (s.ic1, s.ic2, x, a1[f], a2[f], a3[f], lp, bp);
                y += bp * gain[f];
            }
            io.ch[c][i] = (float) (y * norm);
        }
}

// ============================================================ Filter pattern

const std::array<SweepPattern, FilterPattern::kNumPatterns>& FilterPattern::patterns() noexcept { return kSweeps; }

std::span<const ParamDesc> FilterPattern::params() const noexcept { return { kPatternParams.data(), kPatternParams.size() }; }

void FilterPattern::evaluate (const SweepPattern& p, double x, float& y, int& type) noexcept
{
    x = std::clamp (x, 0.0, 1.0);
    const int n = std::clamp (p.numPoints, 1, (int) p.points.size());
    for (int k = 1; k < n; ++k)
    {
        const auto& a = p.points[(size_t) k - 1];
        const auto& b = p.points[(size_t) k];
        if (x <= b.x)
        {
            const double w = b.x > a.x ? (x - a.x) / (b.x - a.x) : 1.0;
            y = (float) (a.y + w * (b.y - a.y));
            type = a.type;
            return;
        }
    }
    y = p.points[(size_t) n - 1].y;
    type = p.points[(size_t) n - 1].type;
}

void FilterPattern::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    reset();
}

void FilterPattern::reset() noexcept
{
    elapsed = position = 0.0;
    svf = {};
    typeMix = { 1.0f, 0.0f, 0.0f };
    logCutoff = -1.0;
}

void FilterPattern::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const auto& d = kPatternParams;
    const SweepPattern& pat = kSweeps[(size_t) d[Pattern].toIndex (p[Pattern])];
    const double lengths[] = { 2.0, ctx.transport.quarterNotesPerBar(), 2.0 * ctx.transport.quarterNotesPerBar(),
                               4.0 * ctx.transport.quarterNotesPerBar() };
    const double lengthQ = lengths[d[Length].toIndex (p[Length])];
    const double lengthSamples = lengthQ * ctx.transport.samplesPerQuarter();
    // Speed: centre = once per Length, 0 = a quarter of it, 1 = 4 cycles.
    const double mult = std::pow (2.0, (d[Speed].fromNormalised (p[Speed]) - 0.5) * 4.0);
    const int mode = d[SpeedMode].toIndex (p[SpeedMode]);
    const float range = d[Range].fromNormalised (p[Range]);
    const double q = 0.7071 + 9.0 * d[Resonance].fromNormalised (p[Resonance]);
    const double k = 1.0 / q;
    const float mixStep = (float) (1.0 / (0.01 * sampleRate)); // 10 ms type crossfade
    const double glide = std::exp (-1.0 / (0.002 * sampleRate));

    for (int i = 0; i < io.numSamples; ++i)
    {
        double progress = mode == 3 && ctx.transport.isPlaying ? ctx.transport.ppqAt (i) / lengthQ * mult
                                                                : elapsed / lengthSamples * mult;
        switch (mode)
        {
            case 0: progress = std::min (progress, 1.0); break;                 // Once
            case 2: { const double c = std::fmod (progress, 2.0); progress = c < 1.0 ? c : 2.0 - c; break; } // Ping Pong
            default: progress -= std::floor (progress); break;                  // Repeat / Synced
        }
        position = progress;
        elapsed += 1.0;

        float y;
        int type;
        evaluate (pat, progress, y, type);
        const double yr = 0.5 + (y - 0.5) * range; // Range scales around the middle
        const double target = std::log (20.0) + yr * std::log (1000.0); // 20 Hz .. 20 kHz
        if (logCutoff < 0.0)
            logCutoff = target;
        logCutoff = target + glide * (logCutoff - target);
        const double fc = std::min (std::exp (logCutoff), sampleRate * 0.45);
        const double g = std::tan (kPi * fc / sampleRate);
        const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;

        for (int t = 0; t < 3; ++t)
        {
            const float targetMix = t == type ? 1.0f : 0.0f;
            typeMix[(size_t) t] += std::clamp (targetMix - typeMix[(size_t) t], -mixStep, mixStep);
        }

        for (int c = 0; c < 2; ++c)
        {
            const double x = io.ch[c][i];
            double lp, bp;
            svfBand (svf[(size_t) c].ic1, svf[(size_t) c].ic2, x, a1, a2, a3, lp, bp);
            const double hp = x - k * bp - lp;
            io.ch[c][i] = (float) (typeMix[0] * lp + typeMix[1] * hp + typeMix[2] * bp * k);
        }
    }
}

} // namespace mod8::fx
