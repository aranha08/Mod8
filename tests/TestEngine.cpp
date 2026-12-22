#include "TestEffects.h"
#include "TestFramework.h"

#include "mod8/engine/Engine.h"
#include "mod8/engine/Limiter.h"

#include <cmath>
#include <memory>
#include <random>
#include <vector>

using namespace mod8;
using mod8test::EchoEffect;
using mod8test::GainEffect;

namespace
{
struct Signal
{
    std::vector<float> l, r;
    explicit Signal (size_t n, float value = 0.0f) : l (n, value), r (n, value) {}
    size_t size() const { return l.size(); }
};

// Runs the engine over `sig` in blocks, advancing the transport.
// `perBlock(sampleIndex, settings)` may change settings between blocks.
void run (Engine& e, Signal& sig, EngineSettings& s, TransportInfo t, int blockSize = 512,
          const std::function<void (size_t, EngineSettings&)>& perBlock = {})
{
    for (size_t pos = 0; pos < sig.size(); pos += (size_t) blockSize)
    {
        const int n = (int) std::min<size_t> ((size_t) blockSize, sig.size() - pos);
        if (perBlock)
            perBlock (pos, s);
        StereoBlock b;
        b.ch[0] = sig.l.data() + pos;
        b.ch[1] = sig.r.data() + pos;
        b.numSamples = n;
        e.process (b, t, s);
        if (t.isPlaying)
            t.ppqAtBlockStart += n * t.quartersPerSample();
    }
}

// Slot tests check exact sample values, so the auto gain stage is off.
EngineSettings testSettings()
{
    EngineSettings s;
    s.autoGain.enabled = false;
    return s;
}

TransportInfo playing (double ppq = 0.0)
{
    TransportInfo t;
    t.isPlaying = true;
    t.bpm = 120.0;
    t.sampleRate = 48000.0;
    t.ppqAtBlockStart = ppq;
    return t;
}
} // namespace

TEST_CASE ("Engine: all knobs at 0 is transparent (Live)")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    for (int i = 0; i < kNumSlots; ++i)
        e.setEffect (i, std::make_unique<GainEffect> (-1.0f));
    CHECK (e.getLatencySamples() == 0);

    Signal sig (20000);
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> d (-0.5f, 0.5f);
    for (size_t i = 0; i < sig.size(); ++i)
        sig.l[i] = sig.r[i] = d (rng);
    const Signal ref = sig;

    EngineSettings s = testSettings();
    run (e, sig, s, playing());
    double maxErr = 0.0;
    for (size_t i = 0; i < sig.size(); ++i)
        maxErr = std::max (maxErr, (double) std::abs (sig.l[i] - ref.l[i]));
    CHECK (maxErr < 1e-6);
    for (int i = 0; i < kNumSlots; ++i)
        CHECK (e.getSlot (i).getState() == Slot::State::Off);
}

TEST_CASE ("Engine: Quality latency is constant and dry stays aligned")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Quality);
    const int L = e.getLatencySamples();
    CHECK (L == 8 * 32 + 72);

    // Slots 1 and 2 active with an effect that has its own internal latency,
    // the rest empty. The impulse must still come out at exactly L.
    e.setEffect (0, std::make_unique<GainEffect> (1.0f, 10));
    e.setEffect (1, std::make_unique<GainEffect> (1.0f, 25));

    EngineSettings s = testSettings();
    s.knobs[0] = s.knobs[1] = 0.5f;
    s.slots[0].paramBase[0] = s.slots[1].paramBase[0] = 1.0f; // gain +1
    s.globalMix = 0.5f;                                      // dry and wet must sum coherently

    Signal sig (4000);
    sig.l[1000] = sig.r[1000] = 0.5f;
    run (e, sig, s, playing());

    int peakAt = -1;
    float peak = 0.0f;
    for (size_t i = 0; i < sig.size(); ++i)
        if (std::abs (sig.l[i]) > peak)
        {
            peak = std::abs (sig.l[i]);
            peakAt = (int) i;
        }
    CHECK (peakAt == 1000 + L);
    CHECK_NEAR (peak, 0.5, 1e-5);
}

TEST_CASE ("Engine: parallel routing keeps unity gain and latency")
{
    for (auto mode : { QualityMode::Live, QualityMode::Quality })
    {
        Engine e;
        e.prepare (48000.0, mode);
        const int L = e.getLatencySamples();
        for (int i = 0; i < 3; ++i)
            e.setEffect (i, std::make_unique<GainEffect> (1.0f, 7));

        EngineSettings s = testSettings();
        s.routing.parallelWithPrevious[1] = true; // slots 1,2,3 in parallel
        s.routing.parallelWithPrevious[2] = true;
        for (int i = 0; i < 3; ++i)
        {
            s.knobs[(size_t) i] = 0.5f;
            s.slots[(size_t) i].paramBase[0] = 1.0f;
        }

        Signal sig (6000);
        sig.l[3000] = sig.r[3000] = 0.25f;
        run (e, sig, s, playing());
        CHECK_NEAR (sig.l[(size_t) (3000 + L)], 0.25, 1e-5);
        double rest = 0.0;
        for (size_t i = 2000; i < sig.size(); ++i)
            if ((int) i != 3000 + L)
                rest = std::max (rest, (double) std::abs (sig.l[i]));
        CHECK (rest < 1e-6);
    }
}

TEST_CASE ("Engine: routing change while playing fades through dry (no click)")
{
    for (auto mode : { QualityMode::Live, QualityMode::Quality })
    {
        Engine e;
        e.prepare (48000.0, mode);
        e.setEffect (0, std::make_unique<GainEffect> (1.0f));
        e.setEffect (1, std::make_unique<GainEffect> (1.0f));

        // Two slots at gain 0.5: serial = 0.25 x input, parallel = 0 (input + two differences of -0.5).
        EngineSettings s = testSettings();
        for (int i = 0; i < 2; ++i)
        {
            s.knobs[(size_t) i] = 1.0f;
            s.slots[(size_t) i].paramBase[0] = 0.75f;
        }
        Signal sig (24000, 0.5f);
        run (e, sig, s, playing(), 256, [] (size_t pos, EngineSettings& st) {
            st.routing.parallelWithPrevious[1] = pos >= 8000;
        });

        CHECK_NEAR (sig.l[7900], 0.125, 1e-5);
        CHECK_NEAR (sig.l[23999], 0.0, 1e-5);
        double maxStep = 0.0, maxValue = 0.0;
        for (size_t i = 1000; i < sig.size(); ++i)
        {
            maxStep = std::max (maxStep, (double) std::abs (sig.l[i] - sig.l[i - 1]));
            maxValue = std::max (maxValue, (double) sig.l[i]);
        }
        CHECK (maxStep < 0.003);           // 10 ms ramps, no jump of 0.125
        CHECK_NEAR (maxValue, 0.5, 1e-3); // passes through the dry signal at the switch point
        CHECK (! e.isRoutingFading());
    }
}

TEST_CASE ("Engine: solo lets the other slots pass through, fading both ways")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    e.setEffect (0, std::make_unique<GainEffect> (1.0f));
    e.setEffect (1, std::make_unique<GainEffect> (1.0f));
    EngineSettings s = testSettings();
    for (int i = 0; i < 2; ++i)
    {
        s.knobs[(size_t) i] = 1.0f;
        s.slots[(size_t) i].paramBase[0] = 0.75f; // gain 0.5
    }
    Signal sig (30000, 0.5f);
    run (e, sig, s, playing(), 256, [] (size_t pos, EngineSettings& st) { st.solo[0] = pos >= 8000 && pos < 20000; });

    CHECK_NEAR (sig.l[7900], 0.125, 1e-5);  // both slots
    CHECK_NEAR (sig.l[19000], 0.25, 1e-5);  // only slot 1 (slot 2 passes through)
    CHECK_NEAR (sig.l[29999], 0.125, 1e-5); // solo off: both again, the effect never stopped
    CHECK (e.getSlot (1).getState() == Slot::State::Active);
    double maxStep = 0.0;
    for (size_t i = 1000; i < sig.size(); ++i)
        maxStep = std::max (maxStep, (double) std::abs (sig.l[i] - sig.l[i - 1]));
    CHECK (maxStep < 0.001);
}

TEST_CASE ("Slot: Key Sync delays activation to the grid")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    e.setEffect (0, std::make_unique<GainEffect> (-1.0f));

    EngineSettings s = testSettings();
    s.knobs[0] = 0.7f;
    s.slots[0].paramBase[0] = 0.0f; // gain -1
    s.slots[0].keySync = { NoteBase::N1_4, NoteModifier::Straight };

    Signal sig (30000, 0.5f);
    run (e, sig, s, playing (0.1), 512);

    // Next quarter after ppq 0.1 at 120 BPM / 48 kHz is 21600 samples away.
    CHECK_NEAR (sig.l[21599], 0.5, 1e-6);
    CHECK (sig.l[21610] < 0.5f);                 // fade has begun
    CHECK_NEAR (sig.l[21600 + 241], -0.5, 1e-5); // 5 ms fade complete
}

TEST_CASE ("Slot: Key Sync also delays the stop")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    e.setEffect (0, std::make_unique<GainEffect> (-1.0f));

    EngineSettings s = testSettings();
    s.slots[0].paramBase[0] = 0.0f;
    s.slots[0].keySync = { NoteBase::N1_4, NoteModifier::Straight };

    Signal sig (60000, 0.5f);
    // On from the start (ppq 0 is on the grid), knob to 0 at sample 30000
    // (ppq 1.25) -> stop must wait until ppq 2.0 = sample 48000.
    run (e, sig, s, playing (0.0), 500, [] (size_t pos, EngineSettings& st) { st.knobs[0] = pos < 30000 ? 0.7f : 0.0f; });

    CHECK_NEAR (sig.l[1000], -0.5, 1e-5);
    CHECK_NEAR (sig.l[47999], -0.5, 1e-5);
    CHECK_NEAR (sig.l[48000 + 241], 0.5, 1e-5);
}

TEST_CASE ("Slot: activation threshold")
{
    struct ThresholdGain : GainEffect
    {
        ThresholdGain() : GainEffect (-1.0f) {}
        bool usesActivationThreshold() const noexcept override { return true; }
    };

    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    e.setEffect (0, std::make_unique<ThresholdGain>());

    EngineSettings s = testSettings();
    s.slots[0].paramBase[0] = 0.0f;
    s.slots[0].activationThreshold = 0.3f;
    s.knobs[0] = 0.2f; // below threshold

    Signal sig (4000, 0.5f);
    run (e, sig, s, playing());
    CHECK_NEAR (sig.l[3999], 0.5, 1e-6);

    s.knobs[0] = 0.4f;
    Signal sig2 (4000, 0.5f);
    run (e, sig2, s, playing());
    CHECK_NEAR (sig2.l[3999], -0.5, 1e-5);
}

TEST_CASE ("Slot: effect swap while active crossfades without clicks")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    e.setEffect (0, std::make_unique<GainEffect> (1.0f));

    EngineSettings s = testSettings();
    s.knobs[0] = 1.0f;
    s.slots[0].paramBase[0] = 1.0f; // +1

    Signal sig (20000, 0.5f);
    bool swapped = false;
    run (e, sig, s, playing(), 256, [&] (size_t pos, EngineSettings& st) {
        if (pos >= 8000 && ! swapped)
        {
            e.setEffect (0, std::make_unique<GainEffect> (-1.0f));
            st.slots[0].paramBase[0] = 0.0f; // new effect: -1
            swapped = true;
        }
    });

    CHECK_NEAR (sig.l[7999], 0.5, 1e-6);
    CHECK_NEAR (sig.l[19999], -0.5, 1e-5);
    double maxStep = 0.0;
    for (size_t i = 1; i < sig.size(); ++i)
        maxStep = std::max (maxStep, (double) std::abs (sig.l[i] - sig.l[i - 1]));
    // A 20 ms crossfade from +0.5 to -0.5 moves ~1/960 per sample.
    CHECK (maxStep < 0.003);

    e.collectGarbage(); // old effect deleted on this thread
}

TEST_CASE ("Slot: many effect changes without audio keep only the latest (no queue overflow)")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    Effect* last = nullptr;
    for (int i = 0; i < 100; ++i) // e.g. browsing presets while the host is not processing
    {
        auto fx = std::make_unique<GainEffect> (i % 2 == 0 ? 1.0f : -1.0f);
        last = fx.get();
        e.setEffect (0, std::move (fx));
    }
    e.setEffect (1, std::make_unique<GainEffect> (1.0f));
    e.setEffect (1, nullptr); // "empty the slot" is a request too

    EngineSettings s = testSettings();
    Signal sig (512, 0.5f);
    run (e, sig, s, playing());
    CHECK (e.getSlot (0).getEffect() == last);
    CHECK (e.getSlot (1).getEffect() == nullptr);
    e.collectGarbage();
}

TEST_CASE ("Slot: Cut vs RingOut tails")
{
    for (auto mode : { TailMode::Cut, TailMode::RingOut })
    {
        Engine e;
        e.prepare (48000.0, QualityMode::Live);
        e.setEffect (0, std::make_unique<EchoEffect>());

        EngineSettings s = testSettings();
        s.slots[0].paramBase[0] = 0.5f;
        s.slots[0].tailMode = mode;

        Signal sig (48000);
        sig.l[100] = sig.r[100] = 0.5f; // one hit
        run (e, sig, s, playing(), 480, [] (size_t pos, EngineSettings& st) { st.knobs[0] = pos < 9600 ? 1.0f : 0.0f; });

        // Echoes at 100 + n * 4800. Knob off at 9600 (after 2 echoes).
        const float echo3 = std::abs (sig.l[100 + 3 * 4800]);
        if (mode == TailMode::Cut)
            CHECK (echo3 < 1e-6f);
        else
            CHECK (echo3 > 0.01f);
    }
}

TEST_CASE ("Engine: host stop switches effects off")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    e.setEffect (0, std::make_unique<GainEffect> (-1.0f));

    EngineSettings s = testSettings();
    s.knobs[0] = 1.0f;
    s.slots[0].paramBase[0] = 0.0f;

    Signal a (4800, 0.5f);
    run (e, a, s, playing());
    CHECK (e.getSlot (0).getState() == Slot::State::Active);

    TransportInfo stopped = playing();
    stopped.isPlaying = false;
    Signal b (4800, 0.5f);
    run (e, b, s, stopped);
    CHECK (e.getSlot (0).getState() == Slot::State::Off);
    CHECK_NEAR (b.l[4799], 0.5, 1e-6);
}

TEST_CASE ("Limiter never exceeds the threshold")
{
    for (int lookahead : { 0, 72 })
    {
        Limiter lim;
        lim.prepare (48000.0, lookahead);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> d (-4.0f, 4.0f);
        std::vector<float> l (2048), r (2048);
        float maxOut = 0.0f;
        for (int block = 0; block < 50; ++block)
        {
            for (size_t i = 0; i < l.size(); ++i)
            {
                // Bursts and silence, to exercise attack and release.
                const float env = (block % 3 == 0) ? 0.05f : 1.0f;
                l[i] = d (rng) * env;
                r[i] = d (rng) * env;
            }
            StereoBlock b;
            b.ch[0] = l.data();
            b.ch[1] = r.data();
            b.numSamples = (int) l.size();
            lim.process (b, true, -1.0f, 50.0f);
            for (size_t i = 0; i < l.size(); ++i)
                maxOut = std::max ({ maxOut, std::abs (l[i]), std::abs (r[i]) });
        }
        CHECK (maxOut <= std::pow (10.0f, -1.0f / 20.0f) + 1e-6f);
    }
}

TEST_CASE ("Limiter lookahead: gain reaches target before the peak (no clipping needed)")
{
    Limiter lim;
    lim.prepare (48000.0, 72);
    std::vector<float> l (4096, 0.0f), r (4096, 0.0f);
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = r[i] = 0.5f * (float) std::sin (0.05 * (double) i);
    l[2000] = r[2000] = 2.0f; // single spike
    StereoBlock b;
    b.ch[0] = l.data();
    b.ch[1] = r.data();
    b.numSamples = 4096;
    lim.process (b, true, 0.0f, 50.0f);
    CHECK (std::abs (l[2000 + 72]) <= 1.0f + 1e-6f);
    // Shortly before the spike the gain is already reduced (lookahead works).
    CHECK (std::abs (l[2000 + 72 - 1]) < std::abs (0.5f * (float) std::sin (0.05 * 1999.0)) + 1e-6f);
}

namespace
{
double rmsDb (const std::vector<float>& x, size_t from, size_t to)
{
    double sum = 0.0;
    for (size_t i = from; i < to; ++i)
        sum += (double) x[i] * x[i];
    return 10.0 * std::log10 (sum / (double) (to - from));
}

// Runs a 440 Hz tone through slot 1 holding a gain effect, AGC on.
// Returns output level minus input level (dB) over the last second.
double agcRun (float effectGain, float amount, float maxBoost, Engine** keep = nullptr)
{
    static Engine e;
    e.prepare (48000.0, QualityMode::Live);
    e.setEffect (0, std::make_unique<GainEffect> (1.0f));

    EngineSettings s;
    s.knobs[0] = 1.0f;
    s.slots[0].paramBase[0] = (effectGain + 1.0f) * 0.5f;
    s.autoGain.enabled = true;
    s.autoGain.amount = amount;
    s.autoGain.maxBoostDb = maxBoost;

    Signal sig (48000 * 4);
    for (size_t i = 0; i < sig.size(); ++i)
        sig.l[i] = sig.r[i] = 0.3f * (float) std::sin (2.0 * 3.14159265358979 * 440.0 * (double) i / 48000.0);
    const Signal ref = sig;
    run (e, sig, s, playing());
    if (keep != nullptr)
        *keep = &e;
    return rmsDb (sig.l, 48000 * 3, sig.size()) - rmsDb (ref.l, 48000 * 3, sig.size());
}
} // namespace

TEST_CASE ("Auto gain matches output loudness to input")
{
    const double diff = agcRun (0.5f, 1.0f, 12.0f); // effect makes it 6 dB quieter
    std::printf ("    -6 dB effect, AGC 100%%: output vs input %.3f dB\n", diff);
    CHECK (std::abs (diff) < 0.25);
}

TEST_CASE ("Auto gain amount and boost limit")
{
    const double half = agcRun (0.25f, 0.5f, 12.0f); // -12 dB, half compensated
    std::printf ("    -12 dB effect, AGC 50%%: %.3f dB (expect -6)\n", half);
    CHECK (std::abs (half + 6.0) < 0.3);

    const double limited = agcRun (0.05f, 1.0f, 12.0f); // -26 dB, boost capped at +12
    std::printf ("    -26 dB effect, max boost 12: %.3f dB (expect -14)\n", limited);
    CHECK (std::abs (limited + 14.0) < 0.3);
}

TEST_CASE ("Auto gain freezes on silent input (no pumping of gaps and tails)")
{
    Engine* e = nullptr;
    agcRun (0.5f, 1.0f, 12.0f, &e);
    const float before = e->getAutoGainDb();

    EngineSettings s;
    s.autoGain.enabled = true;
    s.knobs[0] = 1.0f;
    s.slots[0].paramBase[0] = 0.75f;
    Signal silence (48000 * 2);
    run (*e, silence, s, playing (8.0));
    CHECK_NEAR (e->getAutoGainDb(), before, 0.05);
    CHECK (before > 5.5f && before < 6.5f);
}
