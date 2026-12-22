#include "TestFramework.h"

#include "mod8/core/CapturedSlice.h"
#include "mod8/core/HistoryBuffer.h"
#include "mod8/core/KeySync.h"
#include "mod8/core/Parameters.h"
#include "mod8/core/TransformCurve.h"
#include "mod8/engine/Morph.h"

#include <cmath>
#include <random>
#include <vector>

using namespace mod8;

namespace
{
constexpr double kPi = 3.14159265358979323846;

void writeSignal (HistoryBuffer& h, int64_t total, const std::function<float (int64_t)>& f)
{
    std::vector<float> l (kMaxBlockSize), r (kMaxBlockSize);
    int64_t done = 0;
    while (done < total)
    {
        const int n = (int) std::min<int64_t> (kMaxBlockSize, total - done);
        for (int i = 0; i < n; ++i)
        {
            l[(size_t) i] = f (done + i);
            r[(size_t) i] = -l[(size_t) i];
        }
        StereoBlock b;
        b.ch[0] = l.data();
        b.ch[1] = r.data();
        b.numSamples = n;
        h.write (b);
        done += n;
    }
}

double sincError (QualityMode mode, double freq, int band, const char* speedNote)
{
    HistoryBuffer h;
    h.prepare (48000.0, mode);
    const double w = 2.0 * kPi * freq / 48000.0;
    writeSignal (h, 20000, [w] (int64_t i) { return (float) std::sin (w * (double) i); });

    std::mt19937 rng (1);
    std::uniform_real_distribution<double> pos (1000.0, 18000.0);
    double maxErr = 0.0;
    for (int k = 0; k < 2000; ++k)
    {
        const double p = pos (rng);
        const double expected = std::sin (w * p);
        maxErr = std::max (maxErr, std::abs (h.readInterpolated (0, p, band) - expected));
        maxErr = std::max (maxErr, std::abs (h.readInterpolated (1, p, band) + expected));
    }
    std::printf ("    sinc %s %.0f Hz band %d (%s): max error %.2f dB\n",
                 mode == QualityMode::Quality ? "Quality" : "Live", freq, band, speedNote, 20.0 * std::log10 (maxErr));
    return maxErr;
}
} // namespace

TEST_CASE ("Sinc interpolation accuracy")
{
    // Quality (32 taps) must be essentially transparent in the audible band.
    CHECK (sincError (QualityMode::Quality, 1000.0, 0, "1x") < 1.0e-4);   // < -80 dB
    CHECK (sincError (QualityMode::Quality, 10000.0, 0, "1x") < 1.0e-3);  // < -60 dB
    CHECK (sincError (QualityMode::Live, 1000.0, 0, "1x") < 1.0e-3);
    // Anti-alias bands keep low content intact.
    CHECK (sincError (QualityMode::Quality, 1000.0, 1, "2x") < 1.0e-3);
    CHECK (sincError (QualityMode::Quality, 1000.0, 2, "4x") < 2.0e-2);
}

TEST_CASE ("Sinc integer positions are exact")
{
    HistoryBuffer h;
    h.prepare (48000.0, QualityMode::Quality);
    writeSignal (h, 5000, [] (int64_t i) { return (float) std::sin (0.37 * (double) i); });
    for (int64_t i = 100; i < 4900; i += 37)
        CHECK (h.readInterpolated (0, (double) i, 0) == h.raw (0, i));
}

TEST_CASE ("Sinc never reads the future")
{
    HistoryBuffer h;
    h.prepare (48000.0, QualityMode::Quality);
    writeSignal (h, 4000, [] (int64_t) { return 1.0f; });
    // Reading half a sample before "now" must not see the (zero) future.
    const float v = h.readInterpolated (0, (double) h.newestIndex() - 0.5, 0);
    CHECK_NEAR (v, 1.0, 1.0e-4);
}

TEST_CASE ("History buffer: clear is O(1) and keeps raw audio")
{
    HistoryBuffer h;
    h.prepare (48000.0, QualityMode::Live);
    writeSignal (h, 10000, [] (int64_t i) { return (float) (i % 100) * 0.01f; });

    CHECK (h.hasRecorded (0, 10000));
    CHECK_NEAR (h.valid (0, 1234), 0.34, 1e-6);

    h.clear();
    CHECK (! h.hasRecorded (9000, 10));
    CHECK (h.valid (0, 1234) == 0.0f);
    CHECK_NEAR (h.raw (0, 1234), 0.34, 1e-6); // captured slices can still play out

    writeSignal (h, 500, [] (int64_t) { return 0.5f; });
    CHECK (h.hasRecorded (10000, 500));
    CHECK (! h.hasRecorded (9999, 2));
}

TEST_CASE ("History buffer: length follows tempo and bars")
{
    HistoryBuffer h;
    h.prepare (48000.0, QualityMode::Live);
    TransportInfo t;
    t.bpm = 120.0;
    t.sampleRate = 48000.0;
    h.setLengthBars (2);
    CHECK (h.lengthSamples (t) == 2 * 4 * 24000);
    h.setLengthBars (8);
    t.bpm = 40.0;
    CHECK (h.lengthSamples (t) == 8 * 4 * 72000); // the maximum case fits
}

TEST_CASE ("Captured slice survives history overwrite")
{
    HistoryBuffer h;
    h.prepare (44100.0, QualityMode::Live);
    auto f = [] (int64_t i) { return (float) std::sin (0.001 * (double) i) * 0.5f; };
    writeSignal (h, 300000, f);

    CapturedSlice slice;
    slice.allocate (250000);
    slice.capture (h, 10000, 250000);
    CHECK (! slice.isFullyCopied());
    CHECK_NEAR (slice.sample (0, 200000), f (210000), 1e-7); // readable before copy finishes

    // Keep recording far past the buffer capacity while servicing.
    std::vector<float> l (kMaxBlockSize), r (kMaxBlockSize);
    int64_t written = 300000;
    while (written < 300000 + h.capacity() + 100000)
    {
        for (int i = 0; i < kMaxBlockSize; ++i)
            l[(size_t) i] = r[(size_t) i] = 0.0f;
        StereoBlock b;
        b.ch[0] = l.data();
        b.ch[1] = r.data();
        b.numSamples = kMaxBlockSize;
        h.write (b);
        written += kMaxBlockSize;
        slice.service (h);
    }
    CHECK (slice.isFullyCopied());
    double maxErr = 0.0;
    for (int64_t i = 0; i < 250000; i += 97)
        maxErr = std::max (maxErr, (double) std::abs (slice.sample (0, i) - f (10000 + i)));
    CHECK (maxErr < 1e-7);
    CHECK_NEAR (slice.sampleWrapped (0, 250000 + 5), f (10005), 1e-7);
}

TEST_CASE ("Key Sync grid")
{
    TransportInfo t;
    t.isPlaying = true;
    t.bpm = 120.0;
    t.sampleRate = 48000.0;
    t.ppqAtBlockStart = 0.1;

    NoteValue quarter { NoteBase::N1_4, NoteModifier::Straight };
    CHECK (KeySync::samplesToNextGrid (t, quarter, 0) == 21600);
    CHECK (KeySync::samplesToNextGrid (t, quarter, 100) == 21500);

    NoteValue off;
    CHECK (KeySync::samplesToNextGrid (t, off, 0) == 0);

    NoteValue bar { NoteBase::Bar1, NoteModifier::Straight };
    CHECK (KeySync::samplesToNextGrid (t, bar, 0) == (int64_t) std::llround (3.9 * 24000));

    NoteValue eighthTriplet { NoteBase::N1_8, NoteModifier::Triplet };
    // 1/8 triplet = 1/3 quarter: next line after 0.1 is 0.3333..
    CHECK (KeySync::samplesToNextGrid (t, eighthTriplet, 0) == (int64_t) std::llround ((1.0 / 3.0 - 0.1) * 24000));

    t.ppqAtBlockStart = 2.0; // exactly on the grid
    CHECK (KeySync::samplesToNextGrid (t, quarter, 0) == 0);

    t.isPlaying = false;
    t.ppqAtBlockStart = 0.1;
    CHECK (KeySync::samplesToNextGrid (t, quarter, 0) == 0);

    // Index round trip for host parameters.
    for (int i = 0; i < NoteValue::kNumChoices; ++i)
        CHECK (NoteValue::fromIndex (i).toIndex() == i);
}

TEST_CASE ("Transform curves map 0->0 and 1->1")
{
    const CurveType types[] = { CurveType::Linear, CurveType::Exponential, CurveType::Logarithmic,
                                CurveType::SCurve, CurveType::Steps, CurveType::DelayedStart, CurveType::EarlyFinish };
    for (auto type : types)
    {
        for (float shape : { 0.0f, 0.3f, 0.7f, 1.0f })
        {
            TransformCurve c;
            c.type = type;
            c.shape = shape;
            CHECK_NEAR (c.apply (0.0f), 0.0, 1e-5);
            CHECK_NEAR (c.apply (1.0f), 1.0, 1e-5);
            // Monotonic non-decreasing.
            float prev = 0.0f;
            for (int i = 0; i <= 100; ++i)
            {
                const float y = c.apply ((float) i / 100.0f);
                CHECK (y >= prev - 1e-6f);
                prev = y;
            }
        }
    }

    TransformCurve steps;
    steps.type = CurveType::Steps;
    steps.shape = 0.0f; // 2 steps
    CHECK (steps.apply (0.49f) == 0.0f);
    CHECK (steps.apply (0.51f) == 1.0f);

    TransformCurve delayed;
    delayed.type = CurveType::DelayedStart;
    delayed.shape = 0.5f;
    CHECK (delayed.apply (0.4f) == 0.0f);
    CHECK_NEAR (delayed.apply (0.75f), 0.5, 1e-6);

    MacroAssignment m;
    m.amount = -0.5f;
    CHECK_NEAR (m.offset (1.0f), -0.5, 1e-6);
}

TEST_CASE ("Parameter normalisation")
{
    ParamDesc freq { "f", "Freq", 20.0f, 20000.0f, 1000.0f, 3.0f };
    CHECK_NEAR (freq.fromNormalised (freq.toNormalised (1000.0f)), 1000.0, 0.01);
    CHECK_NEAR (freq.fromNormalised (0.0f), 20.0, 1e-4);
    CHECK_NEAR (freq.fromNormalised (1.0f), 20000.0, 0.01);

    ParamDesc choice { "c", "Mode", 0.0f, 3.0f, 0.0f, 1.0f, 4 };
    CHECK (choice.toIndex (0.0f) == 0);
    CHECK (choice.toIndex (0.34f) == 1);
    CHECK (choice.toIndex (1.0f) == 3);
}

TEST_CASE ("Morph glide and jump")
{
    MorphSettings m;
    float out[kNumSlots] = {};
    CHECK (! Morph::evaluate (0.5f, m, out)); // nothing stored: no effect

    // Stored: 2, 7 and 12 (the fader skips the empty ones).
    for (int k = 0; k < kNumSlots; ++k)
    {
        m.snapshots[2][(size_t) k] = 0.0f;
        m.snapshots[7][(size_t) k] = 1.0f;
        m.snapshots[12][(size_t) k] = (float) k / 10.0f;
        m.snapshots[9][(size_t) k] = 0.77f; // not stored: ignored
    }
    m.stored[2] = m.stored[7] = m.stored[12] = true;
    int a = -1, b = -1;
    float t = 0.0f;
    CHECK (Morph::position (0.75f, m, a, b, t) && a == 7 && b == 12);
    CHECK_NEAR (t, 0.5, 1e-6);
    CHECK (Morph::jumpTarget (0.2f, m) == 2 && Morph::jumpTarget (0.3f, m) == 7);

    Morph::evaluate (0.25f, m, out);
    CHECK_NEAR (out[3], 0.5, 1e-6);
    Morph::evaluate (0.75f, m, out);
    CHECK_NEAR (out[3], 0.65, 1e-6);
    Morph::evaluate (1.0f, m, out);
    CHECK_NEAR (out[3], 0.3, 1e-6);

    m.glide = false;
    Morph::evaluate (0.2f, m, out);
    CHECK_NEAR (out[3], 0.0, 1e-6);
    Morph::evaluate (0.3f, m, out);
    CHECK_NEAR (out[3], 1.0, 1e-6);

    // Arbiter: whichever moved last wins.
    m.glide = true;
    KnobArbiter arb;
    float knobs[kNumSlots] = {};
    arb.update (knobs, 0.0f, m);
    const float* eff = arb.update (knobs, 0.25f, m); // morph moves
    CHECK_NEAR (eff[2], 0.5, 1e-6);
    knobs[2] = 0.9f;                                  // knob 3 moves
    eff = arb.update (knobs, 0.25f, m);
    CHECK_NEAR (eff[2], 0.9, 1e-6);

    // With only one stored snapshot, the whole fader is that snapshot.
    MorphSettings one;
    one.snapshots[5].fill (0.4f);
    one.stored[5] = true;
    CHECK (Morph::evaluate (0.0f, one, out) && out[0] == 0.4f);
    CHECK (Morph::evaluate (1.0f, one, out) && out[7] == 0.4f);
    CHECK_NEAR (eff[1], 0.5, 1e-6);                  // others still from morph
}
