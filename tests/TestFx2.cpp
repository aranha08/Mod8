#include "TestFramework.h"
#include "TestHarness.h"

#include "mod8/effects/DspBlocks.h"
#include "mod8/effects/PatternDelayEffect.h"
#include "mod8/effects/ReverbEffect.h"
#include "mod8/effects/RhythmEffects.h"

#include <cmath>
#include <random>

using namespace mod8;
using namespace mod8::fx;
using namespace mod8test;

namespace
{
double peakAbs (const std::vector<float>& v, size_t from = 0, size_t to = SIZE_MAX)
{
    double m = 0.0;
    for (size_t i = from; i < std::min (to, v.size()); ++i)
        m = std::max (m, (double) std::abs (v[i]));
    return m;
}

double windowDb (const std::vector<float>& v, size_t from, size_t len)
{
    return 20.0 * std::log10 (rms (v, from, from + len) + 1e-12);
}

int zeroCrossings (const std::vector<float>& v, size_t from, size_t to)
{
    int n = 0;
    for (size_t i = from + 1; i < to; ++i)
        if ((v[i - 1] < 0.0f) != (v[i] < 0.0f))
            ++n;
    return n;
}

// Pattern knob value that selects position `slot` of a 36-entry order.
float patternNorm (int slot) { return ((float) slot + 0.5f) / 36.0f; }
} // namespace

// ---------------------------------------------------------------- DSP blocks

TEST_CASE ("Pitch heads shift by the requested ratio")
{
    SincInterpolator sinc;
    sinc.prepare (16);
    for (double semis : { 12.0, -12.0, 7.0 })
    {
        RingBuffer buf;
        buf.allocate (48000);
        PitchHeads heads;
        heads.setWindow (0.04 * 48000.0);
        const double ratio = std::pow (2.0, semis / 12.0);
        std::vector<float> out (48000);
        for (size_t i = 0; i < out.size(); ++i)
        {
            buf.push ((float) std::sin (kTwoPi * 500.0 * (double) i / 48000.0));
            out[i] = heads.read (buf, sinc, 8.0, ratio);
        }
        const double freq = zeroCrossings (out, 4800, 48000) / 2.0 / (43200.0 / 48000.0);
        std::printf ("    %+.0f st: %.1f Hz (expect %.1f)\n", semis, freq, 500.0 * ratio);
        CHECK (std::abs (freq / (500.0 * ratio) - 1.0) < 0.02);
    }
}

// ---------------------------------------------------------------- Pattern delay

TEST_CASE ("Pattern delay: tap times, decay and every-2nd taps")
{
    for (int every : { 0, 1 })
    {
        Harness h (std::make_unique<PatternDelayEffect>());
        h.set (PatternDelayEffect::TimeMode, 1.0f); // free
        h.set (PatternDelayEffect::TimeMs, 100.0f); // 4800 samples
        h.set (PatternDelayEffect::Pattern, 0.0f);  // Straight
        h.set (PatternDelayEffect::Taps, (float) every);
        std::vector<float> l (45000, 0.0f), r (45000, 0.0f);
        l[100] = r[100] = 1.0f;
        h.run (l, r);

        float prev = 10.0f;
        for (int k = 1; k <= 8; ++k)
        {
            const size_t at = 100 + (size_t) k * 4800;
            const float v = std::max (std::abs (l[at]), std::abs (r[at]));
            const bool shouldPlay = every == 0 || (k % 2 == 1);
            if (shouldPlay)
            {
                CHECK (v > 0.01f);
                CHECK (v < prev); // later taps are quieter (Decay)
                prev = v;
                // Nothing just before or after: the tap lands on the sample.
                CHECK (std::abs (l[at - 2]) < 1e-3f && std::abs (l[at + 2]) < 1e-3f);
            }
            else
            {
                CHECK (v < 1e-4f);
            }
        }
    }
}

TEST_CASE ("Pattern delay: synced time follows the tempo")
{
    Harness h (std::make_unique<PatternDelayEffect>()); // default sync 1/8 = 12000 at 120 BPM
    std::vector<float> l (30000, 0.0f), r (30000, 0.0f);
    l[0] = r[0] = 1.0f;
    h.run (l, r);
    size_t peak = 1000;
    for (size_t i = 1000; i < 20000; ++i)
        if (std::abs (l[i]) + std::abs (r[i]) > std::abs (l[peak]) + std::abs (r[peak]))
            peak = i;
    CHECK (peak == 12000);
}

TEST_CASE ("Pattern delay: pitched patterns with max feedback stay bounded")
{
    for (int pattern : { 2, 4, 14, 15 })
    {
        Harness h (std::make_unique<PatternDelayEffect>());
        h.set (PatternDelayEffect::Pattern, (float) pattern);
        h.set (PatternDelayEffect::Amount, 1.0f);
        h.set (PatternDelayEffect::Feedback, 0.9f);
        h.set (PatternDelayEffect::Decay, 1.0f);
        auto l = chirp (96000 * 2);
        auto r = l;
        h.run (l, r);
        const double p = peakAbs (l);
        CHECK (std::isfinite (p) && p < 20.0);
    }
}

// ---------------------------------------------------------------- Reverb

namespace
{
// Seconds for the impulse response to fall 30 dB below its early level.
double measureT30 (int mode, float decaySeconds)
{
    Harness h (std::make_unique<ReverbEffect>());
    h.set (ReverbEffect::Mode, (float) mode);
    h.set (ReverbEffect::Decay, decaySeconds);
    h.set (ReverbEffect::PreDelay, 0.0f);
    h.set (ReverbEffect::LowCut, 20.0f);
    h.set (ReverbEffect::HighCut, 20000.0f);
    h.set (ReverbEffect::Damping, 0.0f);
    const size_t n = (size_t) (48000.0 * (decaySeconds * 1.2 + 0.5));
    std::vector<float> l (n, 0.0f), r (n, 0.0f);
    l[0] = r[0] = 1.0f;
    h.run (l, r);

    const size_t win = 2400; // 50 ms
    const double ref = windowDb (l, 4800, win);
    for (size_t at = 4800; at + win < n; at += win / 4)
        if (windowDb (l, at, win) < ref - 30.0)
            return (double) (at - 4800) / 48000.0;
    return 1e9;
}
} // namespace

TEST_CASE ("Reverb: decay time follows the Decay control in every mode")
{
    for (int mode = 0; mode < 6; ++mode)
    {
        for (float decay : { 0.8f, 3.0f })
        {
            const double t30 = measureT30 (mode, decay);
            // -30 dB is half the RT60 (Damping 0, no high cut).
            const double rt = 2.0 * t30;
            std::printf ("    mode %d, decay %.1f s: measured RT60 %.2f s\n", mode, decay, rt);
            CHECK (rt > decay * 0.7 && rt < decay * 1.3);
        }
    }
}

TEST_CASE ("Reverb: 20 s decay, freeze holds and ignores new input")
{
    Harness h (std::make_unique<ReverbEffect>());
    h.set (ReverbEffect::Decay, 20.0f);
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> d (-0.3f, 0.3f);

    std::vector<float> l (48000), r (48000);
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = r[i] = d (rng);
    h.run (l, r); // 1 s of noise

    h.set (ReverbEffect::Freeze, 1.0f);
    std::vector<float> l2 (48000 * 5), r2 (48000 * 5);
    for (size_t i = 0; i < l2.size(); ++i)
        l2[i] = r2[i] = i < 48000 * 2 ? d (rng) * 3.0f : 0.0f; // louder input must be ignored
    h.run (l2, r2);

    const double early = windowDb (l2, 12000, 24000);
    const double late = windowDb (l2, 48000 * 4, 24000);
    std::printf ("    frozen level: %.1f dB after 0.25 s, %.1f dB after 4 s\n", early, late);
    CHECK (std::abs (late - early) < 3.0);
}

TEST_CASE ("Reverb: shimmer at maximum stays bounded, width 0 is mono")
{
    Harness h (std::make_unique<ReverbEffect>());
    h.set (ReverbEffect::Mode, 5.0f);
    h.set (ReverbEffect::ShimmerAmount, 1.0f);
    h.set (ReverbEffect::ShimmerInterval, 5.0f); // +24
    h.set (ReverbEffect::Decay, 20.0f);
    h.set (ReverbEffect::Width, 0.0f);
    auto l = chirp (48000 * 8);
    auto r = sine (48000 * 8, 330.0, 0.5f);
    h.run (l, r);
    const double p = peakAbs (l);
    std::printf ("    shimmer +24, 20 s decay: peak %.2f\n", p);
    CHECK (std::isfinite (p) && p < 3.0);
    double diff = 0.0;
    for (size_t i = 0; i < l.size(); i += 13)
        diff = std::max (diff, (double) std::abs (l[i] - r[i]));
    CHECK (diff < 1e-6);
}

// ---------------------------------------------------------------- Rhythm

TEST_CASE ("Rhythm volume: steps, swing and hard/smooth edges")
{
    auto run = [] (float swing, float smooth) {
        Harness h (std::make_unique<RhythmVolume>());
        h.setNorm (RhythmBase::Pattern, patternNorm (1)); // "16ths": on/off
        h.set (RhythmBase::Swing, swing);
        h.set (RhythmBase::Smooth, smooth);
        std::vector<float> l (48000, 0.5f), r (48000, 0.5f);
        h.run (l, r);
        return l;
    };
    // 1/16 at 120 BPM = 6000 samples per step.
    const auto hard = run (0.0f, 0.0f);
    CHECK_NEAR (hard[3000], 0.5, 1e-4);
    CHECK (std::abs (hard[9000]) < 1e-4);
    CHECK (std::abs (hard[6000 + 400]) < 0.01); // 1 ms edge, done after ~8 ms

    const auto smooth = run (0.0f, 1.0f);
    CHECK (smooth[6000 + 400] > 0.1f); // smooth edge still falling

    const auto swung = run (1.0f, 0.0f);
    CHECK_NEAR (swung[8000], 0.5, 1e-3); // 2nd step starts at 1.5 steps = 9000
    CHECK (std::abs (swung[11000]) < 1e-3);
}

TEST_CASE ("Rhythm: pattern changes land on the next step, order is rearrangeable")
{
    Harness h (std::make_unique<RhythmVolume>());
    h.setNorm (RhythmBase::Pattern, patternNorm (0)); // Thru
    std::vector<float> a (8000, 0.5f), ar (8000, 0.5f);
    h.run (a, ar);
    h.setNorm (RhythmBase::Pattern, patternNorm (1)); // 16ths, requested mid step 1
    std::vector<float> b (40000, 0.5f), br (40000, 0.5f);
    h.run (b, br);
    CHECK_NEAR (b[10000 - 8000], 0.5, 1e-4);     // rest of step 1 still Thru
    CHECK (std::abs (b[21000 - 8000]) < 1e-4);   // step 3 of 16ths is off

    auto* fx = static_cast<RhythmVolume*> (h.fx.get());
    auto bank = makeFactoryBank (RhythmType::Volume);
    bank->order[0] = 5;
    bank->order[1] = 1;
    bank->order[2] = 5; // repeats allowed
    bank->orderLength = 3;
    CHECK (fx->submitBank (std::move (bank)));
    h.setNorm (RhythmBase::Pattern, 0.5f); // middle of a 3-entry order -> pattern 1
    std::vector<float> c (12000, 0.5f), cr (12000, 0.5f);
    h.run (c, cr);
    CHECK (fx->currentPatternIndex() == 1);
    h.setNorm (RhythmBase::Pattern, 0.0f);
    h.run (c, cr);
    CHECK (fx->currentPatternIndex() == 5);
    fx->collectGarbage();
}

TEST_CASE ("Rhythm filter: closed vs open")
{
    auto gain = [] (int slot, double freq) {
        Harness h (std::make_unique<RhythmFilter>());
        h.setNorm (RhythmBase::Pattern, patternNorm (slot));
        auto l = sine (48000, freq, 0.25f);
        auto r = l;
        const auto ref = l;
        h.run (l, r);
        return 20.0 * std::log10 (rms (l, 24000, 48000) / rms (ref, 24000, 48000));
    };
    const double open = gain (0, 100.0);
    const double closed = gain (35, 100.0); // "Closed": band around 1 kHz
    std::printf ("    100 Hz: open %.1f dB, closed %.1f dB\n", open, closed);
    CHECK (std::abs (open) < 0.5);
    CHECK (closed < -12.0);
}

TEST_CASE ("Rhythm time: look-back steps, dry where nothing is recorded")
{
    {
        Harness h (std::make_unique<RhythmTime>());
        h.setNorm (RhythmBase::Pattern, patternNorm (11)); // "Delay Beat": 4 steps = 24000
        auto l = chirp (96000);
        auto r = l;
        const auto ref = l;
        h.run (l, r);
        CHECK_NEAR (l[10000], ref[10000], 1e-6); // not recorded yet -> dry
        double e = 0.0;
        for (size_t t = 30000; t < 96000; t += 7)
            e = std::max (e, (double) std::abs (l[t] - ref[t - 24000]));
        CHECK (e < 1e-6);
    }
    {
        Harness h (std::make_unique<RhythmTime>());
        h.setNorm (RhythmBase::Pattern, patternNorm (1)); // "Repeat Beat Start"
        auto l = chirp (48000);
        auto r = l;
        const auto ref = l;
        h.run (l, r);
        // Every step of a beat replays the first 16th of that beat.
        CHECK_NEAR (l[6000 + 3000], ref[3000], 1e-6);
        CHECK_NEAR (l[18000 + 3000], ref[3000], 1e-6);
        CHECK_NEAR (l[24000 + 6000 + 1000], ref[24000 + 1000], 1e-6);
    }
}

// ---------------------------------------------------------------- Round 7 changes

#include "TestEffects.h"
#include "mod8/effects/StutterEffects.h"
#include "mod8/engine/Engine.h"

TEST_CASE ("Buffer source: Plugin In ignores upstream slots, Chain hears them")
{
    for (int chain : { 0, 1 })
    {
        Engine e;
        e.prepare (48000.0, QualityMode::Live);
        e.setEffect (0, std::make_unique<mod8test::GainEffect> (-1.0f)); // slot 1 inverts
        auto stutter = std::make_unique<StutterR>();
        EngineSettings s;
        for (size_t p = 0; p < stutter->params().size(); ++p)
            s.slots[1].paramBase[p] = stutter->params()[p].defaultNormalised();
        s.slots[1].paramBase[StutterR::Rate] = 5.0f / 17.0f; // 1/4
        s.slots[1].paramBase[StutterR::Source] = (float) chain;
        e.setEffect (1, std::move (stutter));
        s.slots[0].paramBase[0] = 0.0f; // gain -1
        s.knobs[0] = s.knobs[1] = 1.0f;

        auto l = chirp (72000);
        auto r = l;
        const auto ref = l;
        TransportInfo t;
        t.isPlaying = true;
        t.sampleRate = 48000.0;
        for (size_t pos = 0; pos < l.size(); pos += 480)
        {
            StereoBlock b;
            b.ch[0] = l.data() + pos;
            b.ch[1] = r.data() + pos;
            b.numSamples = 480;
            e.process (b, t, s);
            t.ppqAtBlockStart += 480 * t.quartersPerSample();
        }
        const float sign = chain ? -1.0f : 1.0f;
        double err = 0.0;
        for (size_t i = 24000 + 500; i < 48000 - 500; i += 7)
            err = std::max (err, (double) std::abs (l[i] - sign * ref[i - 24000]));
        std::printf ("    source %s: max error vs %s input %.2g\n", chain ? "Chain" : "Plugin In",
                     chain ? "inverted" : "plain", err);
        CHECK (err < 1e-4);
    }
}

TEST_CASE ("Reverb: shimmer controls only act in Shimmer mode")
{
    std::vector<float> outs[2];
    for (int k = 0; k < 2; ++k)
    {
        Harness h (std::make_unique<ReverbEffect>());
        h.set (ReverbEffect::Mode, 2.0f); // Hall
        h.set (ReverbEffect::ShimmerAmount, k == 0 ? 0.0f : 1.0f);
        auto l = chirp (48000);
        auto r = l;
        h.run (l, r);
        outs[k] = l;
    }
    CHECK (outs[0] == outs[1]);
}
