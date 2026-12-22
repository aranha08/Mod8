#include "TestFramework.h"
#include "TestHarness.h"

#include "mod8/effects/DistortionEffect.h"

#include <cmath>

using namespace mod8;
using namespace mod8::fx;
using namespace mod8test;

namespace
{
using Curve = DistortionEffect::CurveType;

// Level (dB re full scale sine) of one frequency, Goertzel over [from, to).
double toneDb (const std::vector<float>& v, size_t from, size_t to, double freq)
{
    const double w = kTwoPi * freq / 48000.0, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = from; i < to; ++i)
    {
        const double s0 = v[i] + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
    return 10.0 * std::log10 (power / ((to - from) * (to - from) / 4.0) + 1e-30);
}

std::vector<float> distort (Curve curve, float driveDb, float bias, double freq, QualityMode mode = QualityMode::Live)
{
    Harness h (std::make_unique<DistortionEffect>(), mode);
    h.set (DistortionEffect::Curve, (float) curve);
    h.set (DistortionEffect::Drive, driveDb);
    h.set (DistortionEffect::Bias, bias);
    auto l = sine (48000, freq, 0.5f);
    auto r = l;
    h.run (l, r);
    return l;
}
} // namespace

TEST_CASE ("Distortion: every curve is bounded and passes silence as silence")
{
    for (int c = 0; c < DistortionEffect::kNumCurves; ++c)
    {
        for (float x = -50.0f; x <= 50.0f; x += 0.37f)
            CHECK (std::abs (DistortionEffect::shape ((Curve) c, x)) <= 1.0001f);
        CHECK (std::abs (DistortionEffect::shape ((Curve) c, 0.0f)) < 1e-6f);

        Harness h (std::make_unique<DistortionEffect>());
        h.set (DistortionEffect::Curve, (float) c);
        h.set (DistortionEffect::Drive, 48.0f);
        h.set (DistortionEffect::Bias, 0.7f);
        std::vector<float> l (24000, 0.0f), r (24000, 0.0f);
        h.run (l, r);
        double peak = 0.0;
        for (float v : l)
            peak = std::max (peak, (double) std::abs (v));
        CHECK (peak < 1e-4); // bias does not leave a DC offset or a thump
    }
}

TEST_CASE ("Distortion: symmetric curves make odd harmonics only, asymmetry and bias add even ones")
{
    // 1 kHz in: 2 kHz = even harmonic, 3 kHz = odd.
    for (Curve c : { Curve::SoftClip, Curve::HardClip, Curve::Tape, Curve::SineFold })
    {
        const auto y = distort (c, 18.0f, 0.0f, 1000.0);
        const double h2 = toneDb (y, 24000, 48000, 2000.0), h3 = toneDb (y, 24000, 48000, 3000.0);
        CHECK (h2 < -90.0);
        CHECK (h3 > -40.0);
    }
    for (Curve c : { Curve::Tube, Curve::Diode, Curve::Asymmetric, Curve::RectifyFull, Curve::Fuzz })
    {
        const auto y = distort (c, 18.0f, 0.0f, 1000.0);
        const double h2 = toneDb (y, 24000, 48000, 2000.0);
        if (h2 <= -40.0)
            std::printf ("    curve %d: 2nd harmonic only %.1f dB\n", (int) c, h2);
        CHECK (h2 > -40.0);
    }
    const auto biased = distort (Curve::SoftClip, 18.0f, 0.6f, 1000.0);
    const double h2 = toneDb (biased, 24000, 48000, 2000.0);
    std::printf ("    soft clip + bias: 2nd harmonic %.1f dB\n", h2);
    CHECK (h2 > -40.0);
}

TEST_CASE ("Distortion: 2x oversampling in Quality reduces aliasing")
{
    // A 7 kHz hard-clipped sine: the 5th harmonic (35 kHz) aliases to 13 kHz at 48 kHz.
    const auto live = distort (Curve::HardClip, 24.0f, 0.0f, 7000.0, QualityMode::Live);
    const auto quality = distort (Curve::HardClip, 24.0f, 0.0f, 7000.0, QualityMode::Quality);
    const double aliasLive = toneDb (live, 24000, 48000, 13000.0);
    const double aliasQuality = toneDb (quality, 24000, 48000, 13000.0);
    std::printf ("    alias at 13 kHz: Live %.1f dB, Quality %.1f dB\n", aliasLive, aliasQuality);
    CHECK (aliasQuality < aliasLive - 20.0);
}
