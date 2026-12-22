#include "TestEffects.h"
#include "TestFramework.h"
#include "TestHarness.h"

#include "mod8/effects/DelayEffects.h"
#include "mod8/engine/Engine.h"
#include "mod8/engine/Modulation.h"

#include <cmath>
#include <vector>

using namespace mod8;
using namespace mod8::fx;
using namespace mod8test;

namespace
{
struct ModRig
{
    ModulationEngine mod;
    ModulationSettings s;
    TransportInfo t;
    std::vector<float> l = std::vector<float> (kControlInterval, 0.0f), r = l;
    uint32_t acts[kNumSlots] {};

    ModRig()
    {
        mod.prepare (48000.0);
        t.isPlaying = true;
        t.sampleRate = 48000.0;
        t.bpm = 120.0;
    }
    // Runs `ticks` control ticks, advancing the song position.
    void run (int ticks, float input = 0.0f)
    {
        std::fill (l.begin(), l.end(), input);
        std::fill (r.begin(), r.end(), input);
        for (int k = 0; k < ticks; ++k)
        {
            StereoBlock b;
            b.ch[0] = l.data();
            b.ch[1] = r.data();
            b.numSamples = kControlInterval;
            mod.tick (s, t, b, acts);
            t.ppqAtBlockStart += kControlInterval * t.quartersPerSample();
        }
    }
};

int zeroCrossings (const std::vector<float>& v, size_t from, size_t to)
{
    int n = 0;
    for (size_t i = from + 1; i < to; ++i)
        if ((v[i - 1] < 0.0f) != (v[i] < 0.0f))
            ++n;
    return n;
}
} // namespace

TEST_CASE ("LFO shapes")
{
    LfoSettings s;
    s.wave = LfoWave::Sine;
    CHECK_NEAR (ModulationEngine::shape (s, 0.25, 0, 0), 1.0, 1e-6);
    s.wave = LfoWave::Triangle;
    CHECK_NEAR (ModulationEngine::shape (s, 0.5, 0, 0), 0.0, 1e-6);
    CHECK_NEAR (ModulationEngine::shape (s, 0.75, 0, 0), -1.0, 1e-6);
    s.wave = LfoWave::SawUp;
    CHECK_NEAR (ModulationEngine::shape (s, 0.0, 0, 0), -1.0, 1e-6);
    s.wave = LfoWave::SawDown;
    CHECK_NEAR (ModulationEngine::shape (s, 0.0, 0, 0), 1.0, 1e-6);
    s.wave = LfoWave::Square;
    CHECK (ModulationEngine::shape (s, 0.3, 0, 0) == 1.0f && ModulationEngine::shape (s, 0.7, 0, 0) == -1.0f);
    s.wave = LfoWave::Custom;
    s.numPoints = 3;
    s.points[0] = { 0.0f, -1.0f };
    s.points[1] = { 0.5f, 1.0f };
    s.points[2] = { 1.0f, 0.0f };
    CHECK_NEAR (ModulationEngine::shape (s, 0.25, 0, 0), 0.0, 1e-6);
    CHECK_NEAR (ModulationEngine::shape (s, 0.75, 0, 0), 0.5, 1e-6);
}

TEST_CASE ("LFO: song lock, free rate, rate modulation")
{
    {
        ModRig rig; // default: sine, 1/4, song locked
        rig.t.ppqAtBlockStart = 7.25;
        rig.run (1);
        CHECK_NEAR (rig.mod.sourceValue (0), 1.0, 1e-6); // a quarter into the cycle
    }
    {
        ModRig rig;
        rig.s.lfos[0].sync = false;
        rig.s.lfos[0].hz = 1.0f;
        rig.s.lfos[0].trigger = LfoTrigger::Free;
        rig.run (12000 / kControlInterval); // 0.25 s
        CHECK_NEAR (rig.mod.sourceValue (0), 1.0, 0.01);
    }
    {
        // LFO 2 (square, +1 for its first half) doubles LFO 1's rate.
        ModRig rig;
        rig.s.lfos[0].sync = false;
        rig.s.lfos[0].hz = 1.0f;
        rig.s.lfos[0].trigger = LfoTrigger::Free;
        rig.s.lfos[1].wave = LfoWave::Square;
        rig.s.lfos[1].syncIndex = 0; // 8 bars
        rig.s.assignments[0] = { 1, ModTarget::LfoRate, 0, 0, 0.25f, false }; // +1 octave
        rig.s.numAssignments = 1;
        rig.run (6000 / kControlInterval); // 0.125 s at 2 Hz = a quarter cycle
        CHECK_NEAR (rig.mod.sourceValue (0), 1.0, 0.03);
    }
}

TEST_CASE ("LFO: retrigger, one-shot, sample & hold, smoothing")
{
    ModRig rig;
    auto& l = rig.s.lfos[0];
    l.wave = LfoWave::SawUp;
    l.sync = false;
    l.hz = 2.0f;
    l.trigger = LfoTrigger::Retrigger;
    l.retriggerSlot = 3;
    l.oneShot = true;
    rig.run (3000 / kControlInterval);
    rig.acts[3] = 1; // slot 4 switches on
    rig.run (1);
    CHECK (rig.mod.sourceValue (0) < -0.95f); // restarted at the bottom of the saw
    rig.run (48000 / kControlInterval);       // 1 s: well past one 0.5 s cycle
    CHECK (rig.mod.sourceValue (0) > 0.99f);  // one-shot holds the end value

    ModRig sh;
    sh.s.lfos[0].wave = LfoWave::SampleHold; // 1/4 = 24000 samples per value
    sh.t.ppqAtBlockStart = 0.01;
    sh.run (1);
    const float a = sh.mod.sourceValue (0);
    sh.run (200);
    CHECK (sh.mod.sourceValue (0) == a);      // held within the cycle
    sh.run (24000 / kControlInterval);
    CHECK (sh.mod.sourceValue (0) != a);      // new value next cycle
}

TEST_CASE ("Envelope follower")
{
    ModRig rig;
    rig.run (4800 / kControlInterval, 0.5f);
    CHECK_NEAR (rig.mod.sourceValue (kEnvelopeSource), 0.0, 0.02); // bipolar: 2*0.5 - 1
    rig.run (48000 / kControlInterval, 0.0f);
    CHECK (rig.mod.sourceValue (kEnvelopeSource) < -0.99f);         // released
}

TEST_CASE ("Engine: LFO drives a parameter at full speed and can switch a slot on")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    e.setEffect (0, std::make_unique<GainEffect> (0.0f));
    EngineSettings s;
    s.knobs[0] = 1.0f;
    s.slots[0].paramBase[0] = 0.5f; // gain 0
    auto& lfo = s.modulation.lfos[0];
    lfo.sync = false;
    lfo.hz = 20.0f; // fast
    lfo.trigger = LfoTrigger::Free;
    s.modulation.assignments[0] = { 0, ModTarget::SlotParam, 0, 0, 0.5f, false }; // gain -1..+1
    s.modulation.numAssignments = 1;

    std::vector<float> l (24000, 0.5f), r (24000, 0.5f);
    TransportInfo t;
    t.isPlaying = true;
    t.sampleRate = 48000.0;
    StereoBlock b;
    b.ch[0] = l.data();
    b.ch[1] = r.data();
    b.numSamples = 24000;
    e.process (b, t, s);
    double maxOut = 0.0, minOut = 0.0;
    for (size_t i = 4800; i < l.size(); ++i)
    {
        maxOut = std::max (maxOut, (double) l[i]);
        minOut = std::min (minOut, (double) l[i]);
    }
    // Full swing reaches +-0.5 even at 20 Hz (not slowed by param smoothing).
    CHECK (maxOut > 0.48 && minOut < -0.48);

    // LFO on the knob: knob at 0, unipolar square switches the slot on/off.
    Engine e2;
    e2.prepare (48000.0, QualityMode::Live);
    e2.setEffect (0, std::make_unique<GainEffect> (-1.0f));
    EngineSettings s2;
    s2.slots[0].paramBase[0] = 0.0f;
    s2.modulation.lfos[0].wave = LfoWave::Square;
    s2.modulation.lfos[0].syncIndex = 8; // 1/4
    s2.modulation.assignments[0] = { 0, ModTarget::Knob, 0, 0, 1.0f, true };
    s2.modulation.numAssignments = 1;
    std::vector<float> l2 (96000, 0.5f), r2 (96000, 0.5f);
    b.ch[0] = l2.data();
    b.ch[1] = r2.data();
    b.numSamples = 96000;
    e2.process (b, t, s2);
    CHECK (e2.getSlot (0).getActivationCount() >= 3);
    CHECK_NEAR (l2[6000], -0.5, 1e-4);  // first half of each beat: on (inverted)
    CHECK_NEAR (l2[18000], 0.5, 1e-4);  // second half: off
}

TEST_CASE ("Engine: modulating Morph never steals a knob the user moved")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    EngineSettings s;
    s.morphSettings.stored[0] = s.morphSettings.stored[1] = true;
    s.morphSettings.snapshots[1].fill (1.0f);
    s.modulation.assignments[0] = { 0, ModTarget::Morph, 0, 0, 0.5f, true };
    s.modulation.numAssignments = 1;
    std::vector<float> l (4800, 0.0f), r (4800, 0.0f);
    TransportInfo t;
    t.isPlaying = true;
    t.sampleRate = 48000.0;
    StereoBlock b;
    b.ch[0] = l.data();
    b.ch[1] = r.data();
    b.numSamples = 4800;

    s.knobs[2] = 0.3f;
    e.process (b, t, s);
    CHECK_NEAR (e.getEffectiveKnobs()[2], 0.3, 1e-6); // knob owner unchanged
    s.morph = 0.2f;                                    // user moves Morph
    e.process (b, t, s);
    CHECK (e.getEffectiveKnobs()[2] > 0.2f);           // Morph (+ modulation) in charge
}

TEST_CASE ("Engine: Morph Jump waits for the beat grid")
{
    Engine e;
    e.prepare (48000.0, QualityMode::Live);
    EngineSettings s;
    s.morphSettings.glide = false;
    s.morphSettings.jumpSync = NoteValue { NoteBase::N1_4, NoteModifier::Straight }; // 24000 samples at 120 bpm
    s.morphSettings.stored[0] = s.morphSettings.stored[1] = true;
    s.morphSettings.snapshots[0].fill (0.2f);
    s.morphSettings.snapshots[1].fill (0.8f);

    TransportInfo t;
    t.isPlaying = true;
    t.bpm = 120.0;
    t.sampleRate = 48000.0;
    std::vector<float> l (480, 0.0f), r (480, 0.0f);
    StereoBlock b;
    b.ch[0] = l.data();
    b.ch[1] = r.data();
    b.numSamples = 480;
    int64_t pos = 0;
    auto block = [&] {
        t.ppqAtBlockStart = (double) pos / 24000.0;
        e.process (b, t, s);
        pos += 480;
    };

    block();         // Morph at 0: the knobs are in charge
    s.morph = 0.1f;  // Morph moves (still the first snapshot)
    block();
    CHECK_NEAR (e.getEffectiveKnobs()[0], 0.2, 1e-6);
    pos = 4800;      // 0.2 beats in: move the fader to the second snapshot
    s.morph = 0.9f;
    block();
    CHECK_NEAR (e.getEffectiveKnobs()[0], 0.2, 1e-6); // still waiting for the beat
    CHECK (e.getGuiMorphJump() == 0);
    while (pos < 24000 - 480)
        block();
    CHECK_NEAR (e.getEffectiveKnobs()[0], 0.2, 1e-6);
    block();                                            // 23520 .. 24000: the beat line is the next sample
    CHECK_NEAR (e.getEffectiveKnobs()[0], 0.2, 1e-6);
    block();                                            // starts on the beat
    CHECK_NEAR (e.getEffectiveKnobs()[0], 0.8, 1e-6);
    CHECK (e.getGuiMorphJump() == 1);

    // Jump grid Off: immediately.
    s.morphSettings.jumpSync = NoteValue {};
    s.morph = 0.1f;
    block();
    CHECK_NEAR (e.getEffectiveKnobs()[0], 0.2, 1e-6);
}

// ---------------------------------------------------------------- Delays

TEST_CASE ("Pitch dub delay: timing, ping-pong, input gate, pitch")
{
    {
        Harness h (std::make_unique<PitchDubDelay>());
        h.set (PitchDubDelay::TimeMode, 1.0f);
        h.set (PitchDubDelay::TimeLms, 100.0f); // 4800
        h.set (PitchDubDelay::FilterType, 0.0f);
        h.set (PitchDubDelay::Feedback, 0.9f);
        h.set (PitchDubDelay::PingPong, 1.0f);
        std::vector<float> l (12000, 0.0f), r (12000, 0.0f);
        l[100] = 0.5f; // left only
        h.run (l, r);
        CHECK_NEAR (l[4900], 0.25, 1e-4); // ping-pong takes the mono sum
        CHECK (std::abs (r[4900]) < 1e-6f);
        CHECK (std::abs (r[9700]) > 0.1f);  // second echo crossed to the right
        CHECK (std::abs (l[9700]) < 1e-4f);
    }
    {
        Harness h (std::make_unique<PitchDubDelay>());
        h.set (PitchDubDelay::TimeMode, 1.0f);
        h.set (PitchDubDelay::TimeLms, 100.0f);
        h.set (PitchDubDelay::FilterType, 0.0f);
        h.set (PitchDubDelay::Feedback, 0.0f);
        h.set (PitchDubDelay::InputGate, 1.0f); // 1/4 once
        auto l = sine (60000, 300.0, 0.5f);
        auto r = l;
        h.run (l, r);
        CHECK (rms (l, 6000, 24000) > 0.3);                // first beat echoes
        CHECK (rms (l, 24000 + 4800 + 1500, 60000) < 1e-4); // then the gate is shut
    }
    {
        Harness h (std::make_unique<PitchDubDelay>());
        h.set (PitchDubDelay::TimeMode, 1.0f);
        h.set (PitchDubDelay::TimeLms, 100.0f);
        h.set (PitchDubDelay::FilterType, 0.0f);
        h.set (PitchDubDelay::Feedback, 0.0f);
        h.set (PitchDubDelay::Pitch, 12.0f);
        auto l = sine (48000, 500.0, 0.5f);
        auto r = l;
        h.run (l, r);
        const double hz = zeroCrossings (l, 12000, 48000) / 2.0 / (36000.0 / 48000.0);
        std::printf ("    +12 st echo of 500 Hz: %.1f Hz\n", hz);
        CHECK (std::abs (hz - 1000.0) < 15.0);
    }
    {
        Harness h (std::make_unique<PitchDubDelay>());
        h.set (PitchDubDelay::Feedback, 1.0f);
        h.set (PitchDubDelay::Pitch, 7.0f);
        h.set (PitchDubDelay::Resonance, 1.0f);
        h.set (PitchDubDelay::FilterFollow, 1.0f);
        auto l = chirp (96000 * 2);
        auto r = l;
        h.run (l, r);
        double p = 0.0;
        for (float v : l)
            p = std::max (p, (double) std::abs (v));
        CHECK (std::isfinite (p) && p < 20.0);
    }
}

TEST_CASE ("Reverse delay plays each chunk backwards")
{
    Harness h (std::make_unique<ReverseDelay>());
    h.set (ReverseDelay::TimeMode, 1.0f);
    h.set (ReverseDelay::TimeLms, 100.0f); // 4800-sample chunks
    h.set (ReverseDelay::Fade, 0.05f);
    h.set (ReverseDelay::Feedback, 0.0f);
    auto l = chirp (20000);
    auto r = l;
    const auto ref = l;
    h.run (l, r);
    double e = 0.0;
    for (size_t t = 500; t < 4300; t += 3)
        e = std::max (e, (double) std::abs (l[2 * 4800 + t] - ref[2 * 4800 - 1 - t]));
    CHECK (e < 1e-6);
}
