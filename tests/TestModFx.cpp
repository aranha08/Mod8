#include "TestFramework.h"
#include "TestHarness.h"

#include "mod8/effects/ModulationEffects.h"

#include <cmath>
#include <random>

using namespace mod8;
using namespace mod8::fx;
using namespace mod8test;

namespace
{
double toneGainDb (Harness& h, double freq)
{
    auto l = sine (48000, freq, 0.25f);
    auto r = l;
    const auto ref = l;
    h.run (l, r);
    return 20.0 * std::log10 (rms (l, 24000, 48000) / rms (ref, 24000, 48000));
}

double correlation (const std::vector<float>& a, const std::vector<float>& b, size_t from)
{
    double ab = 0, aa = 0, bb = 0;
    for (size_t i = from; i < a.size(); ++i)
    {
        ab += (double) a[i] * b[i];
        aa += (double) a[i] * a[i];
        bb += (double) b[i] * b[i];
    }
    return ab / std::sqrt (aa * bb);
}
} // namespace

TEST_CASE ("Flanger: static delay, bipolar feedback")
{
    for (float fb : { 0.5f, -0.5f })
    {
        Harness h (std::make_unique<FlangerEffect>());
        h.set (FlangerEffect::Depth, 0.0f);
        h.set (FlangerEffect::Delay, 1.0f); // 48 samples
        h.set (FlangerEffect::Feedback, fb);
        std::vector<float> l (400, 0.0f), r (400, 0.0f);
        l[10] = r[10] = 1.0f;
        h.run (l, r);
        CHECK_NEAR (l[10], 0.5, 1e-6);        // dry half
        CHECK_NEAR (l[10 + 48], 0.5, 1e-3);   // first pass through the delay
        // Second pass: tanh(fb) feedback, sign follows the feedback.
        CHECK_NEAR (l[10 + 96], 0.5 * std::tanh (fb), 2e-3);
    }
}

TEST_CASE ("Flanger: through-zero at depth 0 is a clean delayed copy")
{
    Harness h (std::make_unique<FlangerEffect>());
    h.set (FlangerEffect::Mode, 1.0f);
    h.set (FlangerEffect::Depth, 0.0f);
    h.set (FlangerEffect::Feedback, 0.0f);
    std::vector<float> l (1000, 0.0f), r (1000, 0.0f);
    l[10] = r[10] = 1.0f;
    h.run (l, r);
    const int ref = (int) std::lround (FlangerEffect::kReferenceMs * 48.0);
    CHECK_NEAR (l[(size_t) (10 + ref)], 1.0, 1e-3); // both paths line up: full cancellation point
    double rest = 0.0;
    for (size_t i = 0; i < l.size(); ++i)
        if ((int) i != 10 + ref)
            rest = std::max (rest, (double) std::abs (l[i]));
    CHECK (rest < 1e-3);
}

TEST_CASE ("Flanger and phaser: extreme feedback stays bounded in every mode")
{
    for (int mode : { 0, 1 })
    {
        for (float fb : { 0.95f, -0.95f })
        {
            Harness h (std::make_unique<FlangerEffect>());
            h.set (FlangerEffect::Mode, (float) mode);
            h.set (FlangerEffect::Feedback, fb);
            h.set (FlangerEffect::Depth, 1.0f);
            h.set (FlangerEffect::RateMode, 1.0f);
            h.set (FlangerEffect::RateHz, 5.0f);
            auto l = chirp (96000);
            auto r = l;
            h.run (l, r);
            double p = 0.0;
            for (float v : l)
                p = std::max (p, (double) std::abs (v));
            CHECK (std::isfinite (p) && p < 5.0);
        }
    }
    for (int stages = 0; stages < 5; ++stages)
    {
        Harness h (std::make_unique<PhaserEffect>());
        h.set (PhaserEffect::Stages, (float) stages);
        h.set (PhaserEffect::Feedback, -0.95f);
        h.set (PhaserEffect::Depth, 1.0f);
        auto l = chirp (96000);
        auto r = l;
        h.run (l, r);
        double p = 0.0;
        for (float v : l)
            p = std::max (p, (double) std::abs (v));
        CHECK (std::isfinite (p) && p < 5.0);
    }
}

TEST_CASE ("Phaser: notch where the all-pass chain reaches 180 degrees")
{
    // 4 stages: each first-order stage is -45 deg at f = fc * tan(22.5 deg).
    Harness h (std::make_unique<PhaserEffect>());
    h.set (PhaserEffect::Stages, 1.0f); // 4
    h.set (PhaserEffect::Center, 1000.0f);
    h.set (PhaserEffect::Depth, 0.0f);
    h.set (PhaserEffect::Feedback, 0.0f);
    const double notch = toneGainDb (h, 1000.0 * std::tan (3.14159265 / 8.0));
    Harness h2 (std::make_unique<PhaserEffect>());
    h2.set (PhaserEffect::Stages, 1.0f);
    h2.set (PhaserEffect::Center, 1000.0f);
    h2.set (PhaserEffect::Depth, 0.0f);
    h2.set (PhaserEffect::Feedback, 0.0f);
    const double peak = toneGainDb (h2, 1000.0);
    std::printf ("    4 stages @1 kHz: notch %.1f dB, peak %.2f dB\n", notch, peak);
    CHECK (notch < -30.0);
    CHECK (std::abs (peak) < 0.1);
}

TEST_CASE ("Chorus: classic and wide keep level and widen the image")
{
    for (int wide : { 0, 1 })
    {
        for (int voices : { 3, 6 })
        {
            Harness h (std::make_unique<ChorusEffect>());
            h.set (ChorusEffect::Mode, (float) wide);
            h.set (ChorusEffect::Voices, (float) voices);
            h.set (ChorusEffect::Depth, 0.6f);
            std::mt19937 rng (4);
            std::uniform_real_distribution<float> d (-0.3f, 0.3f);
            std::vector<float> l (96000), r;
            for (auto& v : l)
                v = d (rng);
            r = l; // mono input
            const auto ref = l;
            h.run (l, r);
            const double levelDb = 20.0 * std::log10 (rms (l, 48000, 96000) / rms (ref, 48000, 96000));
            const double corr = correlation (l, r, 48000);
            std::printf ("    %s %d voices: level %.1f dB, L/R correlation %.2f\n", wide ? "Wide" : "Classic",
                         wide ? voices : 2, levelDb, corr);
            CHECK (std::abs (levelDb) < 4.0);
            CHECK (corr < 0.9); // mono in, stereo out
        }
    }
}
