// Regression tests for the bugs found in the v2 code review (round 21).

#include "TestEffects.h"
#include "TestFramework.h"
#include "TestHarness.h"

#include "mod8/effects/CombEffect.h"
#include "mod8/effects/DelayEffects.h"
#include "mod8/effects/EffectFactory.h"
#include "mod8/effects/GranulizerEffect.h"
#include "mod8/effects/InternalLfo.h"
#include "mod8/effects/StutterEffects.h"
#include "mod8/effects/TonalEffects.h"
#include "mod8/engine/Engine.h"

#include <functional>
#include <limits>
#include <cstring>
#include <string>

using namespace mod8;
using namespace mod8::fx;
using namespace mod8test;

namespace
{
// Engine driver with a movable transport.
struct Player
{
    Engine e;
    EngineSettings s;
    double ppq = 0.0, bpm = 120.0;
    bool playing = true;

    explicit Player (QualityMode m = QualityMode::Live)
    {
        s.autoGain.enabled = false;
        s.limiterEnabled = false;
        e.prepare (48000.0, m);
    }
    void block (float* l, float* r, int n)
    {
        TransportInfo t;
        t.isPlaying = playing;
        t.bpm = bpm;
        t.sampleRate = 48000.0;
        t.ppqAtBlockStart = ppq;
        StereoBlock b;
        b.ch[0] = l;
        b.ch[1] = r;
        b.numSamples = n;
        e.process (b, t, s);
        if (playing)
            ppq += n * t.quartersPerSample();
    }
    // Runs over `sig` in blocks of 256; `at` may act before each block.
    std::vector<float> run (std::vector<float> sig, const std::function<void (size_t)>& at = {})
    {
        std::vector<float> r = sig;
        for (size_t pos = 0; pos < sig.size(); pos += 256)
        {
            if (at)
                at (pos);
            block (sig.data() + pos, r.data() + pos, (int) std::min<size_t> (256, sig.size() - pos));
        }
        return sig;
    }
};

// Passes the input through, with its own type id.
struct PassEffect final : Effect
{
    const char* typeId() const noexcept override { return "test.pass"; }
    const char* displayName() const noexcept override { return "Pass"; }
    std::span<const ParamDesc> params() const noexcept override { return {}; }
    void prepare (const PrepareInfo&) override {}
    void reset() noexcept override {}
    void process (const StereoBlock&, const float*, const ProcessContext&) noexcept override {}
};

double maxStep (const std::vector<float>& v, size_t from, size_t to)
{
    double m = 0.0;
    for (size_t i = from + 1; i < to; ++i)
        m = std::max (m, (double) std::abs (v[i] - v[i - 1]));
    return m;
}

// Strongest frequency near `expected` (within +-2 semitones), by scanning.
double findPitch (const std::vector<float>& v, size_t from, size_t to, double expected)
{
    double best = 0.0, bestF = expected;
    for (double c = -200.0; c <= 200.0; c += 1.0)
    {
        const double f = expected * std::pow (2.0, c / 1200.0);
        double re = 0.0, im = 0.0;
        for (size_t i = from; i < to; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (kTwoPi * (double) (i - from) / (double) (to - from));
            re += w * v[i] * std::cos (kTwoPi * f * (double) i / 48000.0);
            im += w * v[i] * std::sin (kTwoPi * f * (double) i / 48000.0);
        }
        if (re * re + im * im > best)
        {
            best = re * re + im * im;
            bestF = f;
        }
    }
    return bestF;
}

double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }
} // namespace

TEST_CASE ("Review: an effect loaded into a slot whose knob is already up starts working")
{
    for (const char* id : { "mod8.stutter.r", "mod8.stutter.q", "mod8.looper", "mod8.granulizer", "mod8.slicearranger" })
    {
        Player p;
        p.e.setEffect (0, std::make_unique<GainEffect> (1.0f));
        p.s.knobs[0] = 0.8f;
        p.s.slots[0].paramBase[0] = 1.0f;
        const auto out = p.run (sine (72000, 200.0, 0.5f), [&] (size_t pos) {
            if (pos == 23808)
            {
                auto fx = createEffect (id);
                for (size_t k = 0; k < fx->params().size(); ++k)
                    p.s.slots[0].paramBase[k] = fx->params()[k].defaultNormalised();
                p.e.setEffect (0, std::move (fx));
            }
        });
        const double level = rms (out, 40000, 72000);
        if (level < 0.1)
            std::printf ("    %s stays silent: rms %.4f\n", id, level);
        CHECK (level > 0.1);
        p.e.collectGarbage();
    }
}

TEST_CASE ("Review: emptying a sounding slot fades instead of clicking")
{
    Player p;
    p.e.setEffect (0, std::make_unique<GainEffect> (-1.0f));
    p.s.knobs[0] = 1.0f; // gain -1: output is -0.5
    const auto out = p.run (std::vector<float> (12000, 0.5f), [&] (size_t pos) {
        if (pos == 6144)
            p.e.setEffect (0, nullptr);
    });
    CHECK_NEAR (out[6000], -0.5, 1e-4);
    CHECK_NEAR (out[11999], 0.5, 1e-4);
    CHECK (maxStep (out, 5000, 12000) < 0.01);
    p.e.collectGarbage();
}

TEST_CASE ("Review: two quick effect changes do not click")
{
    Player p;
    p.e.setEffect (0, std::make_unique<GainEffect> (1.0f));
    p.s.knobs[0] = 1.0f;
    p.s.slots[0].paramBase[0] = 1.0f;
    const auto out = p.run (std::vector<float> (12000, 0.5f), [&] (size_t pos) {
        if (pos == 5120)
        {
            p.e.setEffect (0, std::make_unique<GainEffect> (-1.0f));
            p.s.slots[0].paramBase[0] = 0.0f;
        }
        if (pos == 5632) // half-way through the 20 ms crossfade
        {
            p.e.setEffect (0, std::make_unique<PassEffect>());
            p.s.slots[0].effectId = "test.pass";
        }
    });
    CHECK_NEAR (out[11999], 0.5, 1e-4);
    CHECK (maxStep (out, 4000, 12000) < 0.01);
    p.e.collectGarbage();
}

TEST_CASE ("Review: Key Sync follows a transport jump while waiting")
{
    Player p;
    p.e.setEffect (0, std::make_unique<GainEffect> (0.0f));
    p.s.slots[0].keySync = NoteValue { NoteBase::Bar1, NoteModifier::Straight };
    p.s.slots[0].paramBase[0] = 0.5f; // gain 0
    p.ppq = 0.5;
    std::vector<float> sig (96000, 0.5f);
    const auto out = p.run (sig, [&] (size_t pos) {
        p.s.knobs[0] = 1.0f;
        if (pos == 2560)
            p.ppq = 3.5; // the user jumps: the next bar line is half a beat (12000 samples) away
    });
    size_t onset = 0;
    while (onset < out.size() && out[onset] > 0.25f)
        ++onset;
    CHECK (std::abs ((double) onset - (2560 + 12000)) < 300);
}

TEST_CASE ("Review: Morph Jump never misses a beat line (127 bpm)")
{
    Player p;
    p.bpm = 127.0;
    p.s.morphSettings.glide = false;
    p.s.morphSettings.jumpSync = NoteValue { NoteBase::N1_4, NoteModifier::Straight };
    p.s.morphSettings.stored[0] = p.s.morphSettings.stored[1] = true;
    p.s.morphSettings.snapshots[1].fill (1.0f);
    std::vector<float> l (32, 0.0f), r (32, 0.0f);
    int late = 0;
    int wantedAtBeat = 0;
    p.block (l.data(), r.data(), 32);
    for (int beat = 1; beat <= 400; ++beat)
    {
        wantedAtBeat = beat % 2;
        p.s.morph = wantedAtBeat == 1 ? 1.0f : 0.0f;
        while (p.ppq < beat + 0.01)
            p.block (l.data(), r.data(), 32);
        late += p.e.getGuiMorphJump() == wantedAtBeat ? 0 : 1;
        while (p.ppq < beat + 0.5)
            p.block (l.data(), r.data(), 32);
    }
    if (late > 0)
        std::printf ("    %d of 400 jumps missed their beat\n", late);
    CHECK (late == 0);
}

TEST_CASE ("Review: stutter retrigger does not click")
{
    Harness h (std::make_unique<StutterR>());
    h.setNorm (StutterR::Rate, 3.0f / 17.0f);  // 1/4. : the beat falls in the middle of a repeat
    h.set (StutterR::Retrigger, 1.0f);         // every beat
    auto l = sine (120000, 137.5, 0.5f); // at a peak on beats 2 and 4
    auto r = l;
    h.run (l, r);
    // The sine itself moves 0.009 per sample; 1 ms fades add up to ~0.02.
    double worst = 0.0;
    for (int beat = 1; beat < 5; ++beat)
        worst = std::max (worst, maxStep (l, (size_t) beat * 24000 - 20, (size_t) beat * 24000 + 100));
    if (worst > 0.04)
        std::printf ("    step at a retrigger: %.3f\n", worst);
    CHECK (worst < 0.04);
}

TEST_CASE ("Review: stutter repeats stay in time at odd tempos")
{
    Harness h (std::make_unique<StutterR>());
    h.transport.bpm = 127.0;
    h.setNorm (StutterR::Rate, 1.0f); // 1/64
    const double len = 0.0625 * h.transport.samplesPerQuarter();
    std::vector<float> l (180000, 0.0f), r;
    l[100] = 1.0f;
    r = l;
    h.run (l, r);
    // Repeat n should play the impulse at 100 + n * len.
    const int n = 100;
    const double expected = 100.0 + n * len;
    size_t peak = 0;
    float best = 0.0f;
    for (size_t i = (size_t) (expected - len / 2); i < (size_t) (expected + len / 2); ++i)
        if (std::abs (l[i]) > best)
        {
            best = std::abs (l[i]);
            peak = i;
        }
    if (std::abs ((double) peak - expected) > 2.0)
        std::printf ("    repeat %d is %.1f samples off\n", n, (double) peak - expected);
    CHECK (std::abs ((double) peak - expected) <= 2.0);
}

TEST_CASE ("Review: LFO one-shot can be switched off again; smooth random is smooth with a phase offset")
{
    ModulationEngine m;
    m.prepare (48000.0);
    ModulationSettings s;
    s.lfos[0].trigger = LfoTrigger::Free;
    s.lfos[0].sync = false;
    s.lfos[0].hz = 10.0f;
    s.lfos[0].oneShot = true;
    TransportInfo t;
    std::vector<float> z (kControlInterval, 0.0f);
    StereoBlock in;
    in.ch[0] = in.ch[1] = z.data();
    in.numSamples = kControlInterval;
    const uint32_t act[kNumSlots] = {};
    for (int i = 0; i < 400; ++i) // 266 ms: finished
        m.tick (s, t, in, act);
    s.lfos[0].oneShot = false;
    float lo = 1.0f, hi = -1.0f;
    for (int i = 0; i < 400; ++i)
    {
        m.tick (s, t, in, act);
        lo = std::min (lo, m.sourceValue (0));
        hi = std::max (hi, m.sourceValue (0));
    }
    CHECK (hi - lo > 1.5f);

    s.lfos[1].trigger = LfoTrigger::Free;
    s.lfos[1].sync = false;
    s.lfos[1].hz = 2.0f;
    s.lfos[1].wave = LfoWave::SmoothRandom;
    s.lfos[1].phase = 0.3f;
    float last = 0.0f, step = 0.0f;
    for (int i = 0; i < 4000; ++i)
    {
        m.tick (s, t, in, act);
        if (i > 0)
            step = std::max (step, std::abs (m.sourceValue (1) - last));
        last = m.sourceValue (1);
    }
    CHECK (step < 0.02f);
}

TEST_CASE ("Review: the built-in random sweep has no jumps on the offset (right) channel")
{
    InternalLfo lfo;
    lfo.reset (7);
    TransportInfo t;
    lfo.configure (false, 0, 2.0f, t, 48000.0);
    float last = 0.0f, step = 0.0f;
    for (int i = 0; i < 480000; ++i)
    {
        const float v = lfo.value (InternalLfo::Wave::Random, lfo.phaseAt (0), 0.25);
        if (i > 0)
            step = std::max (step, std::abs (v - last));
        last = v;
    }
    CHECK (step < 0.001f);
}

TEST_CASE ("Review: dub delay ping-pong bounces a mono sound")
{
    Harness h (std::make_unique<PitchDubDelay>());
    h.set (PitchDubDelay::TimeMode, 1.0f);
    h.set (PitchDubDelay::TimeLms, 100.0f);
    h.set (PitchDubDelay::FilterType, 0.0f);
    h.set (PitchDubDelay::Feedback, 0.9f);
    h.set (PitchDubDelay::PingPong, 1.0f);
    std::vector<float> l (12000, 0.0f), r (12000, 0.0f);
    l[100] = r[100] = 0.5f;
    h.run (l, r);
    CHECK (std::abs (l[4900]) > 0.3f && std::abs (r[4900]) < 1e-3f);
    CHECK (std::abs (r[9700]) > 0.2f && std::abs (l[9700]) < 1e-3f);
}

TEST_CASE ("Review: dub delay at very slow tempos clamps instead of reading garbage")
{
    Harness h (std::make_unique<PitchDubDelay>());
    h.transport.bpm = 20.0; // 1 bar = 12 s, more than the 9 s line
    h.set (PitchDubDelay::TimeL, 0.0f);
    h.set (PitchDubDelay::FilterType, 0.0f);
    h.set (PitchDubDelay::Feedback, 0.0f);
    std::vector<float> l (480000, 0.0f), r (480000, 0.0f);
    l[100] = r[100] = 0.5f;
    h.run (l, r);
    size_t peak = 0;
    for (size_t i = 0; i < l.size(); ++i)
        if (std::abs (l[i]) > std::abs (l[peak]))
            peak = i;
    CHECK (std::abs (l[peak]) > 0.4f);
    CHECK (peak > 400000); // about 9 s, the longest the line holds
}

TEST_CASE ("Review: granulizer with heavily overlapping grains keeps its level and does not click")
{
    Harness h (std::make_unique<GranulizerEffect>());
    h.set (GranulizerEffect::GrainSize, 400.0f);
    h.set (GranulizerEffect::Distance, 5.0f);
    auto l = sine (144000, 110.0, 0.5f);
    auto r = l;
    h.run (l, r);
    const double step = maxStep (l, 48000, 144000);
    if (step > 0.02)
        std::printf ("    largest step %.3f\n", step);
    CHECK (step < 0.02);
    const double level = rms (l, 48000, 144000); // the input is 0.354
    if (level < 0.25)
        std::printf ("    level drops to %.3f\n", level);
    CHECK (level > 0.25);
}

TEST_CASE ("Review: comb and tonal delay stay in tune with damping")
{
    {
        Harness h (std::make_unique<CombEffect>());
        h.set (CombEffect::TuneMode, 1.0f);
        h.set (CombEffect::Note, 84.0f); // 1046.5 Hz
        h.set (CombEffect::Feedback, 0.97f);
        h.set (CombEffect::Damping, 0.4f);
        std::vector<float> l (24000, 0.0f), r;
        l[10] = 1.0f;
        r = l;
        h.run (l, r);
        const double c = cents (findPitch (l, 200, 9000, 1046.502), 1046.502);
        std::printf ("    comb C6, damping 40%%: %+.0f cents\n", c);
        CHECK (std::abs (c) < 8.0);
    }
    {
        Harness h (std::make_unique<TonalDelay>());
        h.set (TonalDelay::NoteL, 0.0f);
        h.set (TonalDelay::NoteR, 0.0f);
        h.set (TonalDelay::Octave, 5.0f); // C5 = 72 -> 523 Hz
        h.set (TonalDelay::Feedback, 0.97f);
        h.set (TonalDelay::Damping, 0.5f);
        std::vector<float> l (24000, 0.0f), r;
        l[10] = 1.0f;
        r = l;
        h.run (l, r);
        const double c = cents (findPitch (l, 200, 12000, 523.251), 523.251);
        std::printf ("    tonal delay C5, damping 50%%: %+.0f cents\n", c);
        CHECK (std::abs (c) < 8.0);
    }
}

TEST_CASE ("Review: a bad sample (NaN) from the host does not kill the plugin")
{
    Player p;
    p.e.setEffect (0, createEffect ("mod8.reverb"));
    for (size_t k = 0; k < 12; ++k)
        p.s.slots[0].paramBase[k] = createEffect ("mod8.reverb")->params()[k].defaultNormalised();
    p.s.knobs[0] = 0.5f;
    auto sig = sine (96000, 200.0, 0.3f);
    sig[20000] = std::numeric_limits<float>::quiet_NaN();
    sig[20001] = std::numeric_limits<float>::infinity();
    const auto out = p.run (sig);
    bool finite = true;
    for (float v : out)
        finite = finite && std::isfinite (v);
    CHECK (finite);
    CHECK (rms (out, 60000, 96000) > 0.02);
}

TEST_CASE ("Review: flanger and chorus saw sweeps do not click")
{
    for (const char* id : { "mod8.flanger", "mod8.chorus" })
    {
        Harness h (createEffect (id));
        const auto ps = h.fx->params();
        for (size_t k = 0; k < ps.size(); ++k)
        {
            const std::string name = ps[k].id;
            if (name == "wave") h.set ((int) k, 2.0f); // saw up
            if (name == "rateMode") h.set ((int) k, 1.0f);
            if (name == "rateHz") h.set ((int) k, 2.0f);
            if (name == "depth") h.set ((int) k, 1.0f);
            if (name == "feedback") h.set ((int) k, 0.0f);
        }
        auto l = sine (96000, 150.0, 0.5f);
        auto r = l;
        h.run (l, r);
        // The input moves at most 0.01 per sample; a jump of the delay time shows as 0.1 and more.
        const double step = std::max (maxStep (l, 4800, 96000), maxStep (r, 4800, 96000));
        if (step > 0.05)
            std::printf ("    %s: step %.3f\n", id, step);
        CHECK (step < 0.05);
    }
}

TEST_CASE ("Review: the shared buffer length sets how far back Granulizer Position reaches")
{
    for (int bars : { 1, 4 })
    {
        Harness h (std::make_unique<GranulizerEffect>());
        h.history.setLengthBars (bars);
        h.set (GranulizerEffect::Mode, 1.0f);
        h.set (GranulizerEffect::Amount, 1.0f);
        h.set (GranulizerEffect::GrainSize, 40.0f);
        h.set (GranulizerEffect::Distance, 10.0f);
        // A burst of 0.25 s at the start is heard again `bars` bars (2 s each) later.
        const size_t n = 48000 * 10;
        std::vector<float> l (n, 0.0f);
        const auto burst = sine (12000, 300.0, 0.5f);
        std::copy (burst.begin(), burst.end(), l.begin());
        auto r = l;
        h.run (l, r);
        const size_t at = (size_t) bars * 96000;
        CHECK (rms (l, at + 3000, at + 10000) > 0.1);
        CHECK (rms (l, at + 20000, at + 40000) < 0.01);
    }
}

TEST_CASE ("Review: large values are shown as 4.08 kHz, not 4.08e+03 Hz")
{
    for (const auto& info : availableEffects())
    {
        const auto fx = createEffect (info.typeId);
        for (size_t p = 0; p < fx->params().size(); ++p)
            for (int i = 0; i <= 50; ++i)
            {
                char text[64] = {};
                fx->valueText (p, (float) i / 50.0f, text, sizeof (text));
                CHECK (std::strstr (text, "e+") == nullptr);
            }
    }
}
