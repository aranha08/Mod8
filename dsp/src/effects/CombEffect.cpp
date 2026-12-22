#include "mod8/effects/CombEffect.h"

#include "mod8/effects/DspBlocks.h"
#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace mod8::fx
{

namespace
{
const char* const kTuneNames[] = { "Hz", "Note" };
const char* const kNoteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

constexpr float kMinFreq = 20.0f, kMaxFreq = 5000.0f;
constexpr int kNoteLo = 24, kNoteHi = 96; // C1 .. C7

std::array<ParamDesc, CombEffect::NumParams> makeParams()
{
    std::array<ParamDesc, CombEffect::NumParams> d {};
    d[CombEffect::TuneMode] = { "tune", "Tune", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kTuneNames };
    d[CombEffect::Frequency] = { "freq", "Frequency", kMinFreq, kMaxFreq, 220.0f, 1.0f, 0, "Hz", nullptr, true };
    d[CombEffect::Note] = { "note", "Note", (float) kNoteLo, (float) kNoteHi, 57.0f, 1.0f, kNoteHi - kNoteLo + 1, "" };
    d[CombEffect::Fine] = { "fine", "Fine", -50.0f, 50.0f, 0.0f, 1.0f, 0, "ct" };
    d[CombEffect::Feedback] = { "feedback", "Feedback", -0.99f, 0.99f, 0.7f, 1.0f, 0, "" };
    d[CombEffect::Drive] = { "drive", "Drive", 0.0f, 24.0f, 0.0f, 1.0f, 0, "dB" };
    d[CombEffect::Damping] = { "damping", "Damping", 0.0f, 1.0f, 0.2f };
    d[CombEffect::Spread] = { "spread", "Stereo Spread", 0.0f, 50.0f, 0.0f, 1.0f, 0, "ct" };
    return d;
}
const auto kParams = makeParams();
} // namespace

std::span<const ParamDesc> CombEffect::params() const noexcept { return { kParams.data(), kParams.size() }; }

float CombEffect::defaultMacroAmount (size_t p) const noexcept { return p == Feedback ? 0.12f : 0.0f; }

void CombEffect::valueText (size_t p, float norm, char* buf, size_t size) const noexcept
{
    if (p == Note)
    {
        const int note = (int) std::lround (kParams[Note].fromNormalised (norm));
        std::snprintf (buf, size, "%s%d", kNoteNames[note % 12], note / 12 - 1);
        return;
    }
    Effect::valueText (p, norm, buf, size);
}

void CombEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    int size = 1;
    while (size < (int) (sampleRate / kMinFreq * 1.1) + 8)
        size <<= 1;
    mask = size - 1;
    for (auto& c : channels)
    {
        c.buf.assign ((size_t) size, 0.0f);
        c.delay.prepare (sampleRate, 0.02);
    }
    reset();
}

void CombEffect::reset() noexcept
{
    for (auto& c : channels)
    {
        std::fill (c.buf.begin(), c.buf.end(), 0.0f);
        c.writePos = 0;
        c.damp = 0.0;
    }
    first = true;
}

float CombEffect::readFrac (const Channel& c, double delay) const noexcept
{
    // 4-point cubic Hermite, reading `delay` samples behind the write head.
    const double pos = (double) c.writePos - delay;
    const double ip = std::floor (pos);
    const float t = (float) (pos - ip);
    const int i0 = (int) ip;
    const float xm1 = c.buf[(size_t) ((i0 - 1) & mask)];
    const float x0 = c.buf[(size_t) (i0 & mask)];
    const float x1 = c.buf[(size_t) ((i0 + 1) & mask)];
    const float x2 = c.buf[(size_t) ((i0 + 2) & mask)];
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

void CombEffect::process (const StereoBlock& io, const float* p, const ProcessContext&) noexcept
{
    const bool noteMode = kParams[TuneMode].toIndex (p[TuneMode]) == 1;
    double freq;
    if (noteMode)
    {
        const double note = std::round (kParams[Note].fromNormalised (p[Note]));
        freq = 440.0 * std::pow (2.0, (note - 69.0 + kParams[Fine].fromNormalised (p[Fine]) / 100.0) / 12.0);
    }
    else
    {
        freq = kParams[Frequency].fromNormalised (p[Frequency]) * std::pow (2.0, kParams[Fine].fromNormalised (p[Fine]) / 1200.0);
    }
    freq = std::clamp (freq, (double) kMinFreq, (double) kMaxFreq);

    const float fb = kParams[Feedback].fromNormalised (p[Feedback]);
    const float driveDb = kParams[Drive].fromNormalised (p[Drive]);
    const bool useDrive = driveDb > 0.01f;
    const float g = dbToGain (driveDb);
    const double dampHz = 20000.0 * std::pow (0.05, (double) kParams[Damping].fromNormalised (p[Damping]));
    const double dampCoef = std::exp (-2.0 * kPi * std::min (dampHz, sampleRate * 0.45) / sampleRate);
    const float spreadCents = kParams[Spread].fromNormalised (p[Spread]);
    const float outGain = std::sqrt (1.0f - std::abs (fb));

    for (int c = 0; c < kNumChannels; ++c)
    {
        Channel& ch = channels[(size_t) c];
        const double cents = (c == 0 ? -0.5 : 0.5) * spreadCents;
        const double f = freq * std::pow (2.0, cents / 1200.0);
        // Negative feedback rings at half the frequency (odd harmonics).
        const double targetDelay = sampleRate / f - onePoleDelay (dampCoef, fb < 0.0f ? 0.5 * f : f, sampleRate);
        if (first)
            ch.delay.reset (targetDelay);

        for (int i = 0; i < io.numSamples; ++i)
        {
            const double d = std::max (4.0, ch.delay.process (targetDelay));
            float v = readFrac (ch, d);
            ch.damp = v + dampCoef * (ch.damp - v); // one-pole low-pass in the loop
            v = (float) ch.damp;
            if (useDrive)
                v = std::tanh (g * v) / g;
            const float y = io.ch[c][i] + fb * v;
            ch.buf[(size_t) ch.writePos] = std::abs (y) < 1e-30f ? 0.0f : y;
            ch.writePos = (ch.writePos + 1) & mask;
            io.ch[c][i] = y * outGain;
        }
    }
    first = false;
}

} // namespace mod8::fx
