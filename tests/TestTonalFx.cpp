#include "TestFramework.h"
#include "TestHarness.h"

#include "mod8/core/Scale.h"
#include "mod8/effects/PatternFilters.h"
#include "mod8/effects/TonalEffects.h"
#include "mod8/engine/Engine.h"

#include <cmath>
#include <random>

using namespace mod8;
using namespace mod8::fx;
using namespace mod8test;

namespace
{
int crossings (const std::vector<float>& v, size_t from, size_t to)
{
    int n = 0;
    for (size_t i = from + 1; i < to; ++i)
        if ((v[i - 1] < 0.0f) != (v[i] < 0.0f))
            ++n;
    return n;
}

double sineGainDb (Harness& h, double freq)
{
    auto l = sine (48000, freq, 0.2f);
    auto r = l;
    const auto ref = l;
    h.run (l, r);
    return 20.0 * std::log10 (rms (l, 24000, 48000) / rms (ref, 24000, 48000));
}

size_t firstPeakAfter (const std::vector<float>& v, size_t from, size_t to)
{
    size_t best = from;
    for (size_t i = from; i < to; ++i)
        if (std::abs (v[i]) > std::abs (v[best]))
            best = i;
    return best;
}
} // namespace

TEST_CASE ("Scale helpers")
{
    const Scale major = Scale::get (ScaleType::Major);
    CHECK (major.degreeToSemitones (0) == 0);
    CHECK (major.degreeToSemitones (4) == 7);
    CHECK (major.degreeToSemitones (7) == 12);
    CHECK (major.degreeToSemitones (-1) == -1);
    CHECK_NEAR (major.snap (61.0, 0), 60.0, 1e-9); // C# -> C (or D); nearest first
    CHECK_NEAR (Scale::get (ScaleType::Minor).snap (64.0, 9), 64.0, 1e-9); // E is in A minor
}

TEST_CASE ("Tonal delay: tuned from the global key, hold sustains")
{
    // C major, octave 3, scale steps: L = 0 -> C3 (48), R = 4 -> G3 (55).
    CHECK_NEAR (TonalDelay::noteFor (0, 1, 3, 0, 1), 48.0, 1e-9);
    CHECK_NEAR (TonalDelay::noteFor (4, 1, 3, 0, 1), 55.0, 1e-9);
    CHECK_NEAR (TonalDelay::noteFor (2, 3, 3, 2, 1), 74.0, 1e-9); // octaves from D

    // Through the engine: key D -> L delay tuned to D3 = 146.8 Hz.
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    auto fx = std::make_unique<TonalDelay>();
    EngineSettings s;
    for (size_t p = 0; p < fx->params().size(); ++p)
        s.slots[0].paramBase[p] = fx->params()[p].defaultNormalised();
    e.setEffect (0, std::move (fx));
    s.knobs[0] = 1.0f;
    s.keyRoot = 2;
    std::vector<float> l (4000, 0.0f), r (4000, 0.0f);
    l[1000] = 1.0f;
    TransportInfo t;
    t.isPlaying = true;
    t.sampleRate = 48000.0;
    StereoBlock b;
    b.ch[0] = l.data();
    b.ch[1] = r.data();
    b.numSamples = 4000;
    e.process (b, t, s);
    const size_t echo = firstPeakAfter (l, 1100, 1600);
    std::printf ("    key D: first echo after %zu samples (expect %.1f)\n", echo - 1000, 48000.0 / midiToHz (50.0));
    CHECK (std::abs ((double) (echo - 1000) - 48000.0 / midiToHz (50.0)) < 2.0);

    Harness h (std::make_unique<TonalDelay>());
    auto in = sine (48000 * 3, 130.81, 0.3f);
    for (size_t i = 24000; i < in.size(); ++i)
        in[i] = 0.0f;
    // Hold from 0.4 s on: the tone keeps sounding after the input stops.
    std::vector<float> a (in.begin(), in.begin() + 19200), ar = a;
    h.run (a, ar);
    h.set (TonalDelay::Hold, 1.0f);
    std::vector<float> rest (in.begin() + 19200, in.end()), rr = rest;
    h.run (rest, rr);
    const double early = rms (rest, 9600, 24000), late = rms (rest, 96000, 120000);
    std::printf ("    hold: %.3f early, %.3f after 2 s\n", early, late);
    CHECK (late > 0.5 * early);
}

TEST_CASE ("Pitch tracker and ring mod")
{
    PitchTracker tr;
    tr.prepare (48000.0);
    for (int i = 0; i < 24000; ++i)
        tr.push (0.4f * (float) std::sin (kTwoPi * 220.0 * i / 48000.0));
    std::printf ("    tracked 220 Hz as %.2f Hz\n", tr.pitchHz());
    CHECK (std::abs (tr.pitchHz() - 220.0) < 2.0);

    {
        Harness h (std::make_unique<RingModEffect>());
        h.set (RingModEffect::Frequency, 1000.0f);
        std::vector<float> l (48000, 0.5f), r (48000, 0.5f);
        h.run (l, r);
        const double hz = crossings (l, 4800, 48000) / 2.0 / 0.9;
        CHECK (std::abs (hz - 1000.0) < 5.0); // DC in -> the oscillator itself
        h.set (RingModEffect::Shape, 1.0f);   // AM: never below zero for a positive input
        std::vector<float> l2 (4800, 0.5f), r2 (4800, 0.5f);
        h.run (l2, r2);
        float mn = 1.0f;
        for (size_t i = 1000; i < l2.size(); ++i)
            mn = std::min (mn, l2[i]);
        CHECK (mn > -1e-3f);
    }
    {
        // Follow: osc = input pitch + 12 st -> 220 Hz in gives 220 and 660 Hz out.
        Harness h (std::make_unique<RingModEffect>());
        h.set (RingModEffect::Tune, 2.0f);
        h.set (RingModEffect::FollowInterval, 12.0f);
        h.set (RingModEffect::Chord, 1.0f); // and the chord mode stays bounded
        auto l = sine (48000, 220.0, 0.5f);
        auto r = l;
        h.run (l, r);
        auto* fx = static_cast<RingModEffect*> (h.fx.get());
        CHECK (std::abs (fx->trackedPitch() - 220.0) < 2.0);
        double p = 0.0;
        for (float v : l)
            p = std::max (p, (double) std::abs (v));
        CHECK (std::isfinite (p) && p <= 0.51);
    }
}

TEST_CASE ("Vowel filter: formants follow the vowel")
{
    auto gainAt = [] (int vowel, double freq) {
        Harness h (std::make_unique<VowelFilter>());
        h.set (VowelFilter::VowelA, (float) vowel);
        return sineGainDb (h, freq);
    };
    const double aAt730 = gainAt (0, 730.0), aAt270 = gainAt (0, 270.0);
    const double iAt270 = gainAt (2, 270.0), iAt730 = gainAt (2, 730.0);
    std::printf ("    A: 730 Hz %.1f / 270 Hz %.1f dB;  I: 270 Hz %.1f / 730 Hz %.1f dB\n", aAt730, aAt270, iAt270, iAt730);
    CHECK (aAt730 > aAt270 + 10.0);
    CHECK (iAt270 > iAt730 + 10.0);
}

TEST_CASE ("Filter pattern: sweep runs once per length, modes stay in range")
{
    Harness h (std::make_unique<FilterPattern>()); // LP Open, 1 bar = 96000, Repeat
    h.set (FilterPattern::SpeedMode, 0.0f);         // Once
    h.set (FilterPattern::Range, 1.0f);
    auto* fx = static_cast<FilterPattern*> (h.fx.get());
    auto l = sine (48000, 5000.0, 0.2f);
    auto r = l;
    h.run (l, r);
    CHECK_NEAR (fx->lastPosition(), 0.5, 0.01);
    const double start = rms (l, 0, 4800), mid = rms (l, 43200, 48000);
    CHECK (mid > 4.0 * start); // the low-pass has opened
    std::vector<float> l2 (96000, 0.0f), r2 (96000, 0.0f);
    h.run (l2, r2);
    CHECK_NEAR (fx->lastPosition(), 1.0, 1e-9); // Once: holds at the end

    for (int mode = 1; mode < 4; ++mode)
    {
        Harness hm (std::make_unique<FilterPattern>());
        hm.set (FilterPattern::SpeedMode, (float) mode);
        hm.set (FilterPattern::Speed, 1.0f);
        hm.set (FilterPattern::Pattern, 13.0f);
        hm.set (FilterPattern::Resonance, 1.0f);
        auto lm = chirp (96000);
        auto rm = lm;
        hm.run (lm, rm);
        auto* f2 = static_cast<FilterPattern*> (hm.fx.get());
        CHECK (f2->lastPosition() >= 0.0 && f2->lastPosition() <= 1.0);
        double p = 0.0;
        for (float v : lm)
            p = std::max (p, (double) std::abs (v));
        CHECK (std::isfinite (p) && p < 5.0);
    }
}

TEST_CASE ("Spectral bank: band frequencies, all modes stable")
{
    CHECK_NEAR (SpectralBank::bandFrequency (3, 110.0, 0, 0, 1), 440.0, 1e-9);
    CHECK_NEAR (SpectralBank::bandFrequency (3, 110.0, 1, 0, 1), 220.0, 1e-9);
    // Scale relation, A minor: every band is a note of A minor.
    const Scale am = Scale::get (ScaleType::Minor);
    for (int k = 0; k < 16; ++k)
    {
        const double midi = 12.0 * std::log2 (SpectralBank::bandFrequency (k, 110.0, 2, 9, 2) / 440.0) + 69.0;
        CHECK_NEAR (am.snap (midi, 9), midi, 1e-6);
    }

    for (int mode = 0; mode < 3; ++mode)
    {
        for (int pan = 0; pan < 3; ++pan)
        {
            Harness h (std::make_unique<SpectralBank>());
            h.set (SpectralBank::DelayMode, (float) mode);
            h.set (SpectralBank::Pan, (float) pan);
            h.set (SpectralBank::Bands, 32.0f);
            h.set (SpectralBank::Resonance, 1.0f);
            h.set (SpectralBank::Feedback, 0.95f);
            auto l = chirp (96000);
            auto r = l;
            h.run (l, r);
            double p = 0.0;
            for (float v : l)
                p = std::max (p, (double) std::abs (v));
            if (! (p < 10.0))
                std::printf ("    mode %d pan %d: peak %.2f\n", mode, pan, p);
            CHECK (std::isfinite (p) && p < 10.0);
            CHECK (rms (l, 48000, 96000) > 1e-3);
        }
    }
}
