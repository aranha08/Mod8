#include "TestFramework.h"
#include "TestHarness.h"

#include "mod8/core/Oversampler2x.h"
#include "mod8/effects/CombEffect.h"
#include "mod8/effects/EffectFactory.h"
#include "mod8/effects/FilterEffect.h"
#include "mod8/effects/LooperEffect.h"
#include "mod8/effects/StutterEffects.h"
#include "mod8/effects/TapeStopEffect.h"
#include "mod8/engine/Engine.h"

#include <cmath>
#include <memory>
#include <random>
#include <vector>

using namespace mod8;
using namespace mod8::fx;

using namespace mod8test;

namespace
{
double filterGainDb (FilterEffect::FilterType type, double cutoff, double freq, float reso = 0.0f)
{
    Harness h (std::make_unique<FilterEffect>());
    h.set (FilterEffect::Type, (float) type);
    h.set (FilterEffect::Cutoff, (float) cutoff);
    h.set (FilterEffect::Resonance, reso);
    auto l = sine (48000, freq, 0.25f);
    auto r = l;
    const auto ref = l;
    h.run (l, r);
    return 20.0 * std::log10 (rms (l, 24000, 48000) / rms (ref, 24000, 48000));
}

double maxStep (const std::vector<float>& v, size_t from)
{
    double m = 0.0;
    for (size_t i = from + 1; i < v.size(); ++i)
        m = std::max (m, (double) std::abs (v[i] - v[i - 1]));
    return m;
}
} // namespace

// ---------------------------------------------------------------- Oversampler

TEST_CASE ("Oversampler: whole-sample latency, unity passband")
{
    Oversampler2x os;
    std::vector<float> out (200);
    for (int i = 0; i < 200; ++i)
        out[(size_t) i] = os.process (0, i == 10 ? 1.0f : 0.0f, [] (float x) { return x; });
    int peak = 0;
    for (int i = 0; i < 200; ++i)
        if (std::abs (out[(size_t) i]) > std::abs (out[(size_t) peak]))
            peak = i;
    CHECK (peak == 10 + Oversampler2x::kLatency);

    Oversampler2x os2;
    double maxErr = 0.0;
    for (int i = 0; i < 4000; ++i)
    {
        const float x = 0.5f * (float) std::sin (kTwoPi * 1000.0 * i / 48000.0);
        const float y = os2.process (0, x, [] (float v) { return v; });
        if (i > 100)
        {
            const float expected = 0.5f * (float) std::sin (kTwoPi * 1000.0 * (i - Oversampler2x::kLatency) / 48000.0);
            maxErr = std::max (maxErr, (double) std::abs (y - expected));
        }
    }
    std::printf ("    oversampler 1 kHz error: %.1f dB\n", 20.0 * std::log10 (maxErr / 0.5));
    CHECK (maxErr < 0.5 * 0.01); // better than -40 dB, i.e. phase-exact
}

// ---------------------------------------------------------------- Filter

TEST_CASE ("Filter: slopes and types")
{
    using T = FilterEffect::FilterType;
    const double lp12 = filterGainDb (T::LP12, 1000.0, 8000.0);
    const double lp24 = filterGainDb (T::LP24, 1000.0, 8000.0);
    const double hp12 = filterGainDb (T::HP12, 1000.0, 125.0);
    const double hp24 = filterGainDb (T::HP24, 1000.0, 125.0);
    const double lad = filterGainDb (T::Ladder24, 1000.0, 8000.0);
    std::printf ("    3 octaves into the stopband: LP12 %.1f, LP24 %.1f, HP12 %.1f, HP24 %.1f, Ladder %.1f dB\n",
                 lp12, lp24, hp12, hp24, lad);
    CHECK (lp12 < -30.0 && lp12 > -40.0);
    CHECK (lp24 < -65.0);
    CHECK (hp12 < -30.0 && hp12 > -40.0);
    CHECK (hp24 < -65.0);
    CHECK (lad < -55.0);

    // Passbands.
    CHECK (std::abs (filterGainDb (T::LP12, 1000.0, 100.0)) < 0.3);
    CHECK (std::abs (filterGainDb (T::LP24, 1000.0, 100.0)) < 0.3);
    CHECK (std::abs (filterGainDb (T::HP24, 1000.0, 8000.0)) < 0.3);
    CHECK (std::abs (filterGainDb (T::BP12, 1000.0, 1000.0)) < 0.5);
    CHECK (std::abs (filterGainDb (T::BP24, 1000.0, 1000.0)) < 0.5);
    CHECK (filterGainDb (T::BP24, 1000.0, 8000.0) < -30.0); // 12 dB/oct per side
}

TEST_CASE ("Filter: max resonance never self-oscillates, drive stays bounded")
{
    using T = FilterEffect::FilterType;
    for (auto type : { T::LP12, T::LP24, T::BP24, T::Ladder24 })
    {
        Harness h (std::make_unique<FilterEffect>());
        h.set (FilterEffect::Type, (float) type);
        h.set (FilterEffect::Cutoff, 1000.0f);
        h.set (FilterEffect::Resonance, 1.0f);
        h.set (FilterEffect::Drive, 24.0f);
        std::vector<float> l (96000, 0.0f), r (96000, 0.0f);
        l[100] = r[100] = 1.0f; // impulse, then silence
        h.run (l, r);
        double peak = 0.0;
        for (float v : l)
            peak = std::max (peak, (double) std::abs (v));
        CHECK (std::isfinite (peak) && peak < 20.0);
        CHECK (rms (l, 48000, 96000) < 1e-6); // rings down, does not sustain
    }
}

TEST_CASE ("Filter: Quality output = Live output delayed by exactly the reported latency")
{
    std::vector<float> outs[2];
    int latency[2] = {};
    int k = 0;
    for (auto mode : { QualityMode::Live, QualityMode::Quality })
    {
        Harness h (std::make_unique<FilterEffect>(), mode);
        latency[k] = h.fx->latencySamples();
        h.set (FilterEffect::Cutoff, 2000.0f);
        h.set (FilterEffect::Resonance, 0.5f);
        auto l = chirp (24000);
        auto r = l;
        h.run (l, r);
        outs[k++] = l;
    }
    CHECK (latency[0] == 0);
    CHECK (latency[1] == Oversampler2x::kLatency);
    double e = 0.0;
    for (size_t i = 1000; i < 24000; ++i)
        e = std::max (e, (double) std::abs (outs[1][i] - outs[0][i - (size_t) latency[1]]));
    std::printf ("    Quality vs delayed Live: max difference %.1f dB\n", 20.0 * std::log10 (e / 0.5));
    CHECK (e < 0.005);
}

// ---------------------------------------------------------------- Comb

TEST_CASE ("Comb: note tuning and bipolar feedback")
{
    for (float fb : { 0.7f, -0.7f })
    {
        Harness h (std::make_unique<CombEffect>());
        h.set (CombEffect::TuneMode, 1.0f); // Note
        h.set (CombEffect::Note, 57.0f);    // A3 = 220 Hz
        h.set (CombEffect::Feedback, fb);
        h.set (CombEffect::Damping, 0.0f);
        std::vector<float> l (4000, 0.0f), r (4000, 0.0f);
        l[0] = r[0] = 1.0f;
        h.run (l, r);
        // First echo one period (48000 / 220 = 218.2 samples) later.
        int peak = 100;
        for (int i = 100; i < 330; ++i)
            if (std::abs (l[(size_t) i]) > std::abs (l[(size_t) peak]))
                peak = i;
        CHECK (peak == 218);
        CHECK ((l[(size_t) peak] > 0.0f) == (fb > 0.0f)); // negative feedback flips the echo
    }
}

TEST_CASE ("Comb: stable at extreme settings")
{
    Harness h (std::make_unique<CombEffect>());
    h.set (CombEffect::Feedback, 0.99f);
    h.set (CombEffect::Drive, 24.0f);
    h.set (CombEffect::Frequency, 40.0f);
    std::mt19937 rng (5);
    std::uniform_real_distribution<float> d (-2.0f, 2.0f);
    std::vector<float> l (96000), r (96000);
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = r[i] = d (rng);
    h.run (l, r);
    double peak = 0.0;
    for (float v : l)
        peak = std::max (peak, (double) std::abs (v));
    CHECK (std::isfinite (peak) && peak < 50.0);
}

// ---------------------------------------------------------------- Stutter

TEST_CASE ("Stutter R: repeats the slice captured at activation")
{
    Harness h (std::make_unique<StutterR>());
    h.setNorm (StutterR::Rate, 5.0f / 17.0f); // 1/4 = 24000 samples at 120 BPM
    auto l = chirp (96000);
    auto r = l;
    const auto ref = l;
    h.run (l, r);

    double maxErr = 0.0;
    for (size_t t = 24000 + 200; t < 48000 - 200; t += 7)
        maxErr = std::max (maxErr, (double) std::abs (l[t] - ref[t - 24000]));
    for (size_t t = 72000 + 200; t < 96000 - 200; t += 7)
        maxErr = std::max (maxErr, (double) std::abs (l[t] - ref[t - 72000]));
    CHECK (maxErr < 1e-5);
    // First repeat is the live input.
    CHECK_NEAR (l[1000], ref[1000], 1e-6);
}

TEST_CASE ("Stutter R: gate and pan alternation")
{
    Harness h (std::make_unique<StutterR>());
    h.setNorm (StutterR::Rate, 8.0f / 17.0f); // 1/8 = 12000
    h.set (StutterR::GateWidth, 0.5f);
    h.set (StutterR::GateTail, 0.0f);
    h.set (StutterR::PanWidth, 1.0f);
    std::vector<float> l (48000, 0.5f), r (48000, 0.5f);
    h.run (l, r);
    // Second half of every repeat is silent.
    CHECK (std::abs (l[12000 + 9000]) < 1e-6f && std::abs (r[12000 + 9000]) < 1e-6f);
    // Repeats alternate hard left / hard right.
    CHECK (std::abs (l[3000]) > 0.6f && std::abs (r[3000]) < 1e-6f);
    CHECK (std::abs (r[15000]) > 0.6f && std::abs (l[15000]) < 1e-6f);
}

TEST_CASE ("Stutter Q: position selects the fast rate")
{
    Harness h (std::make_unique<StutterQ>());
    h.set (StutterQ::Position, 1.0f); // fast = default 1/32 = 3000 samples
    auto l = chirp (48000);
    auto r = l;
    const auto ref = l;
    h.run (l, r);
    double maxErr = 0.0;
    for (size_t t = 3000; t < 48000; ++t)
    {
        const size_t inRepeat = t % 3000;
        if (inRepeat > 100 && inRepeat < 2900)
            maxErr = std::max (maxErr, (double) std::abs (l[t] - ref[inRepeat]));
    }
    CHECK (maxErr < 1e-5);
}

TEST_CASE ("Stutter Q: every quantize mode sweeps without clicks")
{
    for (int mode = 0; mode < 6; ++mode)
    {
        for (int quantize : { 0, 1 })
        {
            Harness h (std::make_unique<StutterQ>());
            h.set (StutterQ::Mode, (float) mode);
            h.set (StutterQ::Quantize, (float) quantize);
            h.set (StutterQ::SweepLength, 3.0f); // 1 bar auto sweep
            h.set (StutterQ::JitterSemis, 7.0f);
            h.set (StutterQ::PanWidth, 0.5f);
            auto l = sine (192000, 100.0, 0.5f);
            auto r = l;
            h.run (l, r);
            const double step = maxStep (l, 0);
            if (step >= 0.06)
                std::printf ("    mode %d quantize %d: max step %.4f\n", mode, quantize, step);
            CHECK (step < 0.06);
            CHECK (rms (l, 96000, 192000) > 0.05); // still producing audio
        }
    }
}

// ---------------------------------------------------------------- Looper

TEST_CASE ("Looper: loop, reverse and pitch step")
{
    {
        Harness h (std::make_unique<LooperEffect>()); // default size 1/8 = 12000
        auto l = chirp (48000);
        auto r = l;
        const auto ref = l;
        h.run (l, r);
        double e = 0.0;
        for (size_t t = 12000 + 100; t < 24000 - 100; t += 5)
            e = std::max (e, (double) std::abs (l[t] - ref[t - 12000]));
        CHECK (e < 1e-5);
    }
    {
        Harness h (std::make_unique<LooperEffect>());
        h.set (LooperEffect::Reverse, 1.0f);
        auto l = chirp (48000);
        auto r = l;
        const auto ref = l;
        h.run (l, r);
        double e = 0.0;
        for (size_t j = 100; j < 12000 - 100; j += 5)
            e = std::max (e, (double) std::abs (l[12000 + j] - ref[12000 - 1 - j]));
        CHECK (e < 1e-5);
    }
    {
        Harness h (std::make_unique<LooperEffect>());
        h.set (LooperEffect::PitchStep, 12.0f);
        h.set (LooperEffect::PitchRange, 12.0f);
        auto l = sine (48000, 200.0, 0.5f);
        auto r = l;
        const auto ref = l;
        h.run (l, r);
        double e = 0.0;
        for (size_t j = 100; j < 5900; j += 3) // second repeat plays at 2x speed
            e = std::max (e, (double) std::abs (l[12000 + j] - ref[2 * j]));
        CHECK (e < 2e-3);
    }
}

// ---------------------------------------------------------------- Tape stop

TEST_CASE ("Tape stop: speed falls linearly to a full stop")
{
    Harness h (std::make_unique<TapeStopEffect>()); // default 1/2 = 48000 samples
    std::vector<float> l (72000), r (72000);
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = r[i] = (float) i * 1.0e-5f;
    h.run (l, r);
    // Position after t samples: sum of (1 - k/T) = t - t(t-1)/(2T).
    const double t = 24000.0, total = 48000.0;
    CHECK_NEAR (l[24000], (t - t * (t - 1.0) / (2.0 * total)) * 1.0e-5, 2e-4);
    CHECK (l[60000] == 0.0f);
}

// ---------------------------------------------------------------- Factory + engine

TEST_CASE ("Factory: every effect is valid and runs in the engine (Live and Quality)")
{
    for (const auto& info : availableEffects())
    {
        auto probe = createEffect (info.typeId);
        CHECK (probe != nullptr);
        if (! probe)
            continue;
        CHECK (probe->params().size() <= (size_t) kMaxParamsPerEffect);
        for (const auto& d : probe->params())
            CHECK_NEAR (d.fromNormalised (d.defaultNormalised()), d.defaultValue, std::abs (d.defaultValue) * 1e-4 + 1e-4);

        for (auto mode : { QualityMode::Live, QualityMode::Quality })
        {
            Engine e;
            e.prepare (48000.0, mode);
            auto fx = createEffect (info.typeId);
            EngineSettings s;
            for (size_t p = 0; p < fx->params().size(); ++p)
            {
                s.slots[0].paramBase[p] = fx->params()[p].defaultNormalised();
                s.slots[0].macro[p].amount = fx->defaultMacroAmount (p);
            }
            e.setEffect (0, std::move (fx));

            std::mt19937 rng (11);
            std::uniform_real_distribution<float> d (-0.5f, 0.5f);
            std::vector<float> l (96000), r (96000);
            for (size_t i = 0; i < l.size(); ++i)
                l[i] = r[i] = d (rng);

            TransportInfo t;
            t.isPlaying = true;
            t.sampleRate = 48000.0;
            bool finite = true;
            for (size_t pos = 0; pos < l.size(); pos += 480)
            {
                // Knob sweeps up and back down.
                s.knobs[0] = (float) std::sin (kTwoPi * (double) pos / 96000.0 * 0.5);
                StereoBlock b;
                b.ch[0] = l.data() + pos;
                b.ch[1] = r.data() + pos;
                b.numSamples = 480;
                e.process (b, t, s);
                t.ppqAtBlockStart += 480 * t.quartersPerSample();
                for (int i = 0; i < 480; ++i)
                    finite = finite && std::isfinite (b.ch[0][i]) && std::abs (b.ch[0][i]) <= 1.0f;
            }
            if (! finite)
                std::printf ("    %s produced non-finite or unlimited output\n", info.typeId);
            CHECK (finite);
            e.collectGarbage();
        }
    }
}
