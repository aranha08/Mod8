#include "TestFramework.h"
#include "TestHarness.h"

#include "mod8/effects/GranulizerEffect.h"
#include "mod8/effects/SliceArrangerEffect.h"
#include "mod8/effects/TapeStopEffect.h"
#include "mod8/effects/TransientLooperEffect.h"

#include <cmath>

using namespace mod8;
using namespace mod8::fx;
using namespace mod8test;

namespace
{
std::vector<float> ramp (size_t n)
{
    std::vector<float> v (n);
    for (size_t i = 0; i < n; ++i)
        v[i] = (float) i * 1.0e-5f;
    return v;
}

int crossings (const std::vector<float>& v, size_t from, size_t to)
{
    int n = 0;
    for (size_t i = from + 1; i < to; ++i)
        if ((v[i - 1] < 0.0f) != (v[i] < 0.0f))
            ++n;
    return n;
}
} // namespace

// ---------------------------------------------------------------- Vinyl

TEST_CASE ("Vinyl: spin up accelerates, then hands back to the live input")
{
    Harness h (std::make_unique<TapeStopEffect>());
    h.set (TapeStopEffect::Mode, 1.0f); // Spin Up, Time 1/2 = 48000 samples
    auto l = ramp (72000);
    auto r = l;
    const auto ref = l;
    h.run (l, r);
    // Linear speed-up: position after t samples = t^2 / (2T) (from switch-on).
    const double t = 24000.0, total = 48000.0;
    CHECK_NEAR (l[24000], t * (t - 1.0) / (2.0 * total) * 1.0e-5, 2e-4);
    CHECK_NEAR (l[70000], ref[70000], 1e-6); // live again after the hand-back
}

TEST_CASE ("Vinyl: scratch strokes return to the same spot; interval restarts a stop")
{
    {
        Harness h (std::make_unique<TapeStopEffect>());
        h.set (TapeStopEffect::Mode, 2.0f); // Scratch
        h.set (TapeStopEffect::Time, 1.0f); // 1/4 = 24000 samples per stroke
        // 1 s of audio first, then switch on: strokes swing around that spot.
        h.activateNext = false;
        auto pre = ramp (48000);
        auto preR = pre;
        h.run (pre, preR);
        h.activateNext = true;
        std::vector<float> l (100000), r;
        for (size_t i = 0; i < l.size(); ++i)
            l[i] = (float) (48000 + i) * 1.0e-5f;
        r = l;
        h.run (l, r);
        // Each stroke starts and ends 35% of a stroke behind the switch-on point.
        const double anchor = (48000.0 - 0.35 * 24000.0) * 1.0e-5;
        CHECK_NEAR (l[24000], anchor, 1e-4);
        CHECK_NEAR (l[48000], anchor, 1e-4);
        CHECK_NEAR (l[12000], anchor + 0.35 * 24000.0 * 1.0e-5, 1e-4); // mid-stroke: furthest point
    }
    {
        Harness h (std::make_unique<TapeStopEffect>());
        h.set (TapeStopEffect::Time, 1.0f);     // stop over 1/4
        h.set (TapeStopEffect::Interval, 2.0f); // repeat every 1/2 (48000)
        auto l = ramp (100000);
        auto r = l;
        const auto ref = l;
        h.run (l, r);
        CHECK (l[40000] == 0.0f);                   // stopped
        CHECK_NEAR (l[48000 + 500], ref[48000 + 500], 2e-4); // restarted from "now"
    }
}

// ---------------------------------------------------------------- Granulizer

TEST_CASE ("Granulizer: neutral settings reproduce the input, freeze holds it")
{
    {
        Harness h (std::make_unique<GranulizerEffect>());
        auto l = chirp (48000);
        auto r = l;
        const auto ref = l;
        h.run (l, r);
        // Smooth windows at 50% overlap sum to exactly 1; grains read 10 samples back.
        double e = 0.0;
        for (size_t i = 8000; i < 48000; i += 3)
            e = std::max (e, (double) std::abs (l[i] - ref[i - 10]));
        CHECK (e < 1e-4);
    }
    {
        Harness h (std::make_unique<GranulizerEffect>());
        h.set (GranulizerEffect::Amount, 1.0f); // frozen
        auto l = sine (48000, 440.0, 0.5f);
        for (size_t i = 24000; i < l.size(); ++i)
            l[i] = 0.0f; // input stops
        auto r = l;
        h.run (l, r);
        CHECK (rms (l, 30000, 48000) > 0.1); // still sounding
    }
}

TEST_CASE ("Granulizer: pitch, position scrub and spray")
{
    {
        Harness h (std::make_unique<GranulizerEffect>());
        h.set (GranulizerEffect::Pitch, 12.0f);
        auto l = sine (48000, 500.0, 0.5f);
        auto r = l;
        h.run (l, r);
        const double hz = crossings (l, 12000, 48000) / 2.0 / 0.75;
        std::printf ("    +12 st grains on 500 Hz: %.0f Hz\n", hz);
        CHECK (std::abs (hz - 1000.0) < 30.0);
    }
    {
        Harness h (std::make_unique<GranulizerEffect>());
        h.history.setLengthBars (1);            // Position scrubs over the shared buffer
        h.set (GranulizerEffect::Mode, 1.0f);   // Position
        h.set (GranulizerEffect::Amount, 0.25f); // 1/4 bar = 24000 back
        auto l = chirp (96000);
        auto r = l;
        const auto ref = l;
        h.run (l, r);
        CHECK_NEAR (l[5000], ref[5000], 1e-6); // not recorded that far back yet: dry
        double e = 0.0;
        for (size_t i = 40000; i < 96000; i += 3)
            e = std::max (e, (double) std::abs (l[i] - ref[i - 24000 - 10]));
        CHECK (e < 1e-4);
    }
    {
        Harness h (std::make_unique<GranulizerEffect>());
        h.set (GranulizerEffect::Spray, 1.0f);
        h.set (GranulizerEffect::Direction, 2.0f);
        h.set (GranulizerEffect::Pitch, 24.0f);
        h.set (GranulizerEffect::GrainSize, 500.0f);
        h.set (GranulizerEffect::Distance, 5.0f); // more grains than voices
        auto l = chirp (96000);
        auto r = l;
        h.run (l, r);
        double p = 0.0;
        for (float v : l)
            p = std::max (p, (double) std::abs (v));
        CHECK (std::isfinite (p) && p < 3.0);
    }
}

// ---------------------------------------------------------------- Transient looper

TEST_CASE ("Transient looper: passes input until a hit, then loops from the hit")
{
    Harness h (std::make_unique<TransientLooperEffect>()); // Hold 1/8 = 12000
    std::vector<float> l (40000), r;
    for (size_t i = 0; i < l.size(); ++i)
    {
        const double quiet = 0.003 * std::sin (kTwoPi * 220.0 * (double) i / 48000.0);
        const double burst = i >= 1000 ? 0.8 * std::exp (-(double) (i - 1000) / 3000.0) * std::sin (kTwoPi * 330.0 * (double) (i - 1000) / 48000.0) : 0.0;
        l[i] = (float) (quiet + burst);
    }
    r = l;
    const auto ref = l;
    h.run (l, r);
    auto* fx = static_cast<TransientLooperEffect*> (h.fx.get());
    CHECK (fx->triggerCount() == 1);
    CHECK_NEAR (l[500], ref[500], 1e-6);                 // before the hit: dry
    double e = 0.0;
    for (size_t j = 300; j < 11000; j += 7)
        e = std::max (e, (double) std::abs (l[1000 + 12000 + j] - ref[1000 + j]));
    CHECK (e < 0.02); // the hit (detected within a few samples) is looping
}

// ---------------------------------------------------------------- Slice arranger

TEST_CASE ("Slice arranger: reverse pattern plays the previous region's slices backwards")
{
    Harness h (std::make_unique<SliceArrangerEffect>());
    h.set (SliceArrangerEffect::Type, 1.0f);   // Reverse, pattern 1 = full reverse
    h.set (SliceArrangerEffect::Length, 0.0f); // 1 beat = 24000, 16 slices of 1500
    auto l = chirp (48000);
    auto r = l;
    const auto ref = l;
    h.run (l, r);
    CHECK_NEAR (l[10000], ref[10000], 1e-6); // first region: nothing recorded before it, dry
    double e = 0.0;
    for (int k = 0; k < 16; ++k)
        for (int t = 100; t < 1400; t += 13)
            e = std::max (e, (double) std::abs (l[(size_t) (24000 + k * 1500 + t)] - ref[(size_t) ((15 - k) * 1500 + t)]));
    CHECK (e < 1e-6);
}

TEST_CASE ("Slice arranger: fills roll, pattern edits apply on the next region")
{
    Harness h (std::make_unique<SliceArrangerEffect>());
    h.set (SliceArrangerEffect::Length, 0.0f);
    h.set (SliceArrangerEffect::FillA, 1.0f); // every Fill A slot (always includes slots 14, 15)
    h.set (SliceArrangerEffect::FillAType, 0.0f); // Repeat: loop the first quarter of the slice
    auto* fx = static_cast<SliceArrangerEffect*> (h.fx.get());
    auto bank = std::make_unique<SliceBank> (fx->editableBank());
    for (int k = 0; k < 16; ++k)
        bank->patterns[0].source[(size_t) k] = (uint8_t) k; // straight order
    CHECK (fx->submitBank (std::move (bank)));

    auto l = chirp (48000);
    auto r = l;
    h.run (l, r);
    const size_t slot15 = 24000 + 15 * 1500;
    double e = 0.0;
    for (size_t t = 60; t < 315; t += 5) // 375-sample micro-loop repeats
        e = std::max (e, (double) std::abs (l[slot15 + t] - l[slot15 + 375 + t]));
    CHECK (e < 1e-6);
    fx->collectGarbage();
}

TEST_CASE ("Slice arranger: GUI overview shows the captured region's peaks")
{
    Harness h (std::make_unique<SliceArrangerEffect>());
    h.set (SliceArrangerEffect::Length, 0.0f); // 1 beat = 24000 samples
    auto* fx = static_cast<SliceArrangerEffect*> (h.fx.get());
    // First region: loud first half (0.8), quiet second half (0.2).
    std::vector<float> l (30000), r;
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = (i % 2 == 0 ? 1.0f : -1.0f) * (i < 12000 ? 0.8f : 0.2f);
    r = l;
    CHECK (fx->overviewCount() == 0);
    h.run (l, r);
    CHECK (fx->overviewCount() == 1);
    CHECK_NEAR (fx->overviewPeak (10), 0.8, 1e-6);
    CHECK_NEAR (fx->overviewPeak (SliceArrangerEffect::kOverviewBins - 10), 0.2, 1e-6);
}
