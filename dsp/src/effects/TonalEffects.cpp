#include "mod8/effects/TonalEffects.h"

#include "mod8/core/Scale.h"
#include "mod8/effects/EffectUtils.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace mod8::fx
{

namespace
{
const char* const kUnitNames[] = { "Semitones", "Scale Steps", "Fifths", "Octaves" };
const char* const kOctaveNames[] = { "1", "2", "3", "4", "5" };

std::array<ParamDesc, TonalDelay::NumParams> makeTonalParams()
{
    using P = TonalDelay;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::NoteL] = { "noteL", "Note L", -24.0f, 24.0f, 0.0f, 1.0f, 49, "" };
    d[P::NoteR] = { "noteR", "Note R", -24.0f, 24.0f, 4.0f, 1.0f, 49, "" };
    d[P::Unit] = { "unit", "Interval", 0.0f, 3.0f, 1.0f, 1.0f, 4, "", kUnitNames };
    d[P::Octave] = { "octave", "Octave", 1.0f, 5.0f, 3.0f, 1.0f, 5, "", kOctaveNames };
    d[P::Feedback] = { "feedback", "Feedback", 0.0f, 0.99f, 0.85f };
    d[P::Damping] = { "damping", "Damping", 0.0f, 1.0f, 0.3f };
    d[P::Hold] = { "hold", "Hold", 0.0f, 1.0f, 0.0f };
    return d;
}
const auto kTonalParams = makeTonalParams();

const char* const kWaveNames[] = { "Sine", "Triangle", "Pulse", "Saw" };
const char* const kTuneNames[] = { "Hz", "Note", "Follow Input" };
const char* const kChordNames[] = { "Single", "Major", "Minor", "Fifth", "Octaves", "Sus4", "Diminished" };
constexpr int kChords[7][4] = { { 0, -1, -1, -1 }, { 0, 4, 7, 12 }, { 0, 3, 7, 12 }, { 0, 7, 12, -1 },
                                { 0, 12, 24, -1 }, { 0, 5, 7, 12 }, { 0, 3, 6, 9 } };

std::array<ParamDesc, RingModEffect::NumParams> makeRingParams()
{
    using P = RingModEffect;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::Wave] = { "wave", "Wave", 0.0f, 3.0f, 0.0f, 1.0f, 4, "", kWaveNames };
    d[P::Tune] = { "tune", "Tune", 0.0f, 2.0f, 0.0f, 1.0f, 3, "", kTuneNames };
    d[P::Frequency] = { "freq", "Frequency", 20.0f, 5000.0f, 440.0f, 1.0f, 0, "Hz", nullptr, true };
    d[P::Note] = { "note", "Note", 24.0f, 96.0f, 69.0f, 1.0f, 73, "" };
    d[P::FollowInterval] = { "interval", "Follow Interval", -24.0f, 24.0f, 0.0f, 1.0f, 49, "st" };
    d[P::Fine] = { "fine", "Fine", -50.0f, 50.0f, 0.0f, 1.0f, 0, "ct" };
    d[P::Chord] = { "chord", "Chord", 0.0f, 6.0f, 0.0f, 1.0f, 7, "", kChordNames };
    d[P::Shape] = { "shape", "Ring > AM", 0.0f, 1.0f, 0.0f };
    return d;
}
const auto kRingParams = makeRingParams();

const char* const kDelayModeNames[] = { "Tonal", "Sync", "Free" };
constexpr int kSpecSyncFirst = 5; // kRates[5] = 1/4 .. kRates[14] = 1/32
const char* const kSpecSyncNames[] = { "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/32.", "1/16T", "1/32" };
const char* const kRelationNames[] = { "Harmonic", "Third Octave", "Scale" };
const char* const kPanNames[] = { "Off", "Alternate", "Spread" };

std::array<ParamDesc, SpectralBank::NumParams> makeSpectralParams()
{
    using P = SpectralBank;
    std::array<ParamDesc, P::NumParams> d {};
    d[P::DelayMode] = { "delayMode", "Delay Mode", 0.0f, 2.0f, 0.0f, 1.0f, 3, "", kDelayModeNames };
    d[P::DelaySync] = { "delaySync", "Delay Time", 0.0f, 9.0f, 3.0f, 1.0f, 10, "", kSpecSyncNames };
    d[P::DelayMs] = { "delayMs", "Delay (ms)", 1.0f, 1000.0f, 120.0f, 1.0f, 0, "ms", nullptr, true };
    d[P::Frequency] = { "freq", "Frequency", 40.0f, 4000.0f, 110.0f, 1.0f, 0, "Hz", nullptr, true };
    d[P::Relation] = { "relation", "Relation", 0.0f, 2.0f, 0.0f, 1.0f, 3, "", kRelationNames };
    d[P::Resonance] = { "reso", "Resonance", 0.0f, 1.0f, 0.5f };
    d[P::Bands] = { "bands", "Bands", 4.0f, 32.0f, 16.0f, 1.0f, 29, "" };
    d[P::Pan] = { "pan", "Pan", 0.0f, 2.0f, 1.0f, 1.0f, 3, "", kPanNames };
    d[P::Feedback] = { "feedback", "Feedback", 0.0f, 0.95f, 0.5f };
    return d;
}
const auto kSpectralParams = makeSpectralParams();

// PolyBLEP correction for band-limited pulse/saw.
double polyBlep (double t, double dt)
{
    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt)
    {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}
} // namespace

// ============================================================ Tonal delay

std::span<const ParamDesc> TonalDelay::params() const noexcept { return { kTonalParams.data(), kTonalParams.size() }; }

double TonalDelay::noteFor (int steps, int unit, int octave, int keyRoot, int keyScale) noexcept
{
    const double base = 12.0 * (octave + 1) + keyRoot; // e.g. octave 3, C -> MIDI 48
    switch (unit)
    {
        case 0: return base + steps;
        case 1: return base + Scale::get ((ScaleType) keyScale).degreeToSemitones (steps);
        case 2: return base + 7.0 * steps;
        default: return base + 12.0 * steps;
    }
}

void TonalDelay::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    for (auto& l : lines)
        l.allocate ((int) (sampleRate / 15.0) + 16);
    for (auto& d : delay)
        d.prepare (sampleRate, 0.02);
    holdAmount.prepare (sampleRate, 0.05);
    reset();
}

void TonalDelay::reset() noexcept
{
    for (auto& l : lines)
        l.clear();
    damp = {};
    holdAmount.setCurrentAndTarget (0.0f);
    first = true;
}

void TonalDelay::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const auto& d = kTonalParams;
    const int unit = d[Unit].toIndex (p[Unit]);
    const int octave = (int) std::lround (d[Octave].fromNormalised (p[Octave]));
    const int stepsLR[2] = { (int) std::lround (d[NoteL].fromNormalised (p[NoteL])),
                             (int) std::lround (d[NoteR].fromNormalised (p[NoteR])) };
    const float fb = d[Feedback].fromNormalised (p[Feedback]);
    const double dampHz = 20000.0 * std::pow (0.04, (double) d[Damping].fromNormalised (p[Damping]));
    const double dampCoef = std::exp (-2.0 * kPi * std::min (dampHz, sampleRate * 0.45) / sampleRate);
    holdAmount.setTarget (d[Hold].fromNormalised (p[Hold]) > 0.5f ? 1.0f : 0.0f);

    double target[2];
    for (int c = 0; c < 2; ++c)
    {
        const double note = noteFor (stepsLR[c], unit, octave, ctx.transport.keyRoot, ctx.transport.keyScale);
        const double hz = std::clamp (midiToHz (note), 20.0, 5000.0);
        // (Hold switches the damping off.)
        target[c] = sampleRate / hz - onePoleDelay (dampCoef * (1.0 - holdAmount.getTarget()), hz, sampleRate);
        if (first)
            delay[(size_t) c].reset (target[c]);
    }
    first = false;

    for (int i = 0; i < io.numSamples; ++i)
    {
        const float hold = holdAmount.next();
        const float loopFb = fb + (1.0f - fb) * hold;      // Hold: no loss
        const float inGain = 1.0f - hold;                  // Hold: no new input
        const float outGain = std::sqrt (1.0f - 0.9f * loopFb);
        for (int c = 0; c < 2; ++c)
        {
            RingBuffer& line = lines[(size_t) c];
            const double dl = std::max (4.0, delay[(size_t) c].process (target[c])) - 1.0;
            double v = line.readHermite (dl);
            const double cf = dampCoef * (1.0 - hold);
            damp[(size_t) c] = v + cf * (damp[(size_t) c] - v);
            v = damp[(size_t) c];
            const float y = io.ch[c][i] * inGain + loopFb * (float) v;
            line.push (y);
            io.ch[c][i] = y * outGain;
        }
    }
}

// ============================================================ Pitch tracker

void PitchTracker::prepare (double sr)
{
    sampleRate = sr;
    decimation = std::max (1, (int) std::lround (sr / 12000.0));
    rate = sr / decimation;
    buf.assign (1024, 0.0f);
    diff.assign (512, 0.0f);
    reset();
}

void PitchTracker::reset() noexcept
{
    std::fill (buf.begin(), buf.end(), 0.0f);
    writePos = sinceAnalysis = decimCount = 0;
    decimSum = 0.0f;
    pitch = 0.0;
}

void PitchTracker::push (float x) noexcept
{
    decimSum += x;
    if (++decimCount < decimation)
        return;
    buf[(size_t) writePos] = decimSum / (float) decimation;
    writePos = (writePos + 1) & 1023;
    decimSum = 0.0f;
    decimCount = 0;
    if (++sinceAnalysis >= 128)
    {
        sinceAnalysis = 0;
        analyse();
    }
}

void PitchTracker::analyse() noexcept
{
    constexpr int window = 384;
    const int minLag = std::max (2, (int) (rate / 1000.0));
    const int maxLag = std::min (480, (int) (rate / 50.0));
    auto at = [this] (int back) { return buf[(size_t) ((writePos - 1 - back) & 1023)]; };

    double energy = 0.0;
    for (int j = 0; j < window; ++j)
        energy += (double) at (j) * at (j);
    if (energy / window < 1e-6)
        return; // too quiet: keep the last pitch

    // YIN: difference function, cumulative-mean normalised.
    double running = 0.0;
    int best = -1;
    for (int tau = 1; tau <= maxLag; ++tau)
    {
        double s = 0.0;
        for (int j = 0; j < window; ++j)
        {
            const double dd = at (j) - at (j + tau);
            s += dd * dd;
        }
        running += s;
        diff[(size_t) tau] = (float) (s * tau / std::max (running, 1e-12));
        if (best < 0 && tau >= minLag && diff[(size_t) tau] < 0.15f)
        {
            // Walk to the local minimum.
            while (tau + 1 <= maxLag)
            {
                double s2 = 0.0;
                for (int j = 0; j < window; ++j)
                {
                    const double dd = at (j) - at (j + tau + 1);
                    s2 += dd * dd;
                }
                running += s2;
                diff[(size_t) tau + 1] = (float) (s2 * (tau + 1) / std::max (running, 1e-12));
                if (diff[(size_t) tau + 1] >= diff[(size_t) tau])
                    break;
                ++tau;
            }
            best = tau;
            break;
        }
    }
    if (best <= 0 || best >= maxLag)
        return;

    // Parabolic refinement.
    double refined = best;
    const double a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
    const double den = a - 2.0 * b + c;
    if (std::abs (den) > 1e-12)
        refined += 0.5 * (a - c) / den;
    pitch = rate / refined;
}

// ============================================================ Ring mod

std::span<const ParamDesc> RingModEffect::params() const noexcept { return { kRingParams.data(), kRingParams.size() }; }

void RingModEffect::valueText (size_t p, float norm, char* buf, size_t size) const noexcept
{
    if (p == Note)
    {
        const int n = (int) std::lround (kRingParams[Note].fromNormalised (norm));
        std::snprintf (buf, size, "%s%d", kNoteNames[n % 12], n / 12 - 1);
        return;
    }
    Effect::valueText (p, norm, buf, size);
}

void RingModEffect::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    tracker.prepare (sampleRate);
    freqSmooth.prepare (sampleRate, 0.02);
    reset();
}

void RingModEffect::reset() noexcept
{
    phase.fill (0.0);
    tracker.reset();
    heldFreq = 440.0;
    first = true;
}

void RingModEffect::process (const StereoBlock& io, const float* p, const ProcessContext&) noexcept
{
    const auto& d = kRingParams;
    const int wave = d[Wave].toIndex (p[Wave]);
    const int tune = d[Tune].toIndex (p[Tune]);
    const double fine = d[Fine].fromNormalised (p[Fine]) / 100.0;
    const int chord = d[Chord].toIndex (p[Chord]);
    const float shape = d[Shape].fromNormalised (p[Shape]);

    int nVoices = 0;
    double ratios[kMaxVoices];
    for (int v = 0; v < kMaxVoices; ++v)
        if (kChords[chord][v] >= 0)
            ratios[nVoices++] = std::pow (2.0, kChords[chord][v] / 12.0);

    double fixedTarget = 0.0;
    if (tune == 0)
        fixedTarget = d[Frequency].fromNormalised (p[Frequency]) * std::pow (2.0, fine / 12.0);
    else if (tune == 1)
        fixedTarget = midiToHz (std::round (d[Note].fromNormalised (p[Note])) + fine);
    const double followRatio = std::pow (2.0, (d[FollowInterval].fromNormalised (p[FollowInterval]) + fine) / 12.0);

    for (int i = 0; i < io.numSamples; ++i)
    {
        double target = fixedTarget;
        if (tune == 2) // the pitch tracker only runs when it is needed
        {
            tracker.push (0.5f * (io.ch[0][i] + io.ch[1][i]));
            if (tracker.pitchHz() > 0.0)
                heldFreq = tracker.pitchHz();
            target = heldFreq * followRatio;
        }
        target = std::clamp (target, 1.0, sampleRate * 0.25);
        if (first)
        {
            freqSmooth.reset (target);
            first = false;
        }
        const double f = freqSmooth.process (target);

        double m = 0.0;
        for (int v = 0; v < nVoices; ++v)
        {
            const double dt = std::min (0.5, f * ratios[v] / sampleRate);
            double& ph = phase[(size_t) v];
            double o;
            switch (wave)
            {
                case 0: o = std::sin (2.0 * kPi * ph); break;
                case 1: o = ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph; break;
                case 2:
                {
                    o = ph < 0.5 ? 1.0 : -1.0;
                    o += polyBlep (ph, dt);
                    double ph2 = ph + 0.5;
                    ph2 -= std::floor (ph2);
                    o -= polyBlep (ph2, dt);
                    break;
                }
                default: o = 2.0 * ph - 1.0 - polyBlep (ph, dt); break;
            }
            m += o;
            ph += dt;
            ph -= std::floor (ph);
        }
        m /= nVoices;

        // Ring (x * m) blended into AM (x * (1 + m) / 2).
        const float g = (float) ((1.0 - shape) * m + shape * 0.5 * (1.0 + m));
        io.ch[0][i] *= g;
        io.ch[1][i] *= g;
    }
}

// ============================================================ Spectral bank

std::span<const ParamDesc> SpectralBank::params() const noexcept { return { kSpectralParams.data(), kSpectralParams.size() }; }

double SpectralBank::bandFrequency (int k, double base, int relation, int keyRoot, int keyScale) noexcept
{
    switch (relation)
    {
        case 0: return base * (k + 1);                      // harmonics
        case 1: return base * std::pow (2.0, k / 3.0);      // third-octaves
        default:                                            // notes of the song scale
        {
            const Scale sc = Scale::get ((ScaleType) keyScale);
            const double baseMidi = sc.snap (12.0 * std::log2 (base / 440.0) + 69.0, keyRoot);
            // Degree 0 = the snapped base note; walk up the scale from there.
            int baseDegree = 0;
            const double rel = baseMidi - keyRoot;
            const int octave = (int) std::floor (rel / 12.0);
            const int inOct = (int) std::lround (rel - octave * 12.0);
            for (int i = 0; i < sc.count; ++i)
                if (sc.steps[(size_t) i] == inOct)
                    baseDegree = i;
            const double midi = keyRoot + octave * 12.0 + sc.degreeToSemitones (baseDegree + k);
            return midiToHz (midi);
        }
    }
}

void SpectralBank::prepare (const PrepareInfo& info)
{
    sampleRate = info.sampleRate;
    for (auto& l : shared)
        l.allocate ((int) (sampleRate * 1.6) + 16); // 1/4 at 40 BPM (1.5 s)
    for (auto& side : resonators)
        for (auto& l : side)
            l.allocate ((int) (sampleRate / 30.0) + 16);
    reset();
}

void SpectralBank::reset() noexcept
{
    for (auto& l : shared)
        l.clear();
    for (auto& side : resonators)
        for (auto& l : side)
            l.clear();
    for (auto& side : bands)
        for (auto& b : side)
            b = {};
    smoothDelay.fill (-1.0);
    lastOut = {};
}

void SpectralBank::process (const StereoBlock& io, const float* p, const ProcessContext& ctx) noexcept
{
    const auto& d = kSpectralParams;
    const int mode = d[DelayMode].toIndex (p[DelayMode]);
    const double base = d[Frequency].fromNormalised (p[Frequency]);
    const int relation = d[Relation].toIndex (p[Relation]);
    const double q = 2.0 + 38.0 * d[Resonance].fromNormalised (p[Resonance]);
    const int nBands = (int) std::lround (d[Bands].fromNormalised (p[Bands]));
    const int pan = d[Pan].toIndex (p[Pan]);
    const float fb = d[Feedback].fromNormalised (p[Feedback]);

    double delayTime;
    if (mode == 1)
        delayTime = rateQuarters (kSpecSyncFirst + d[DelaySync].toIndex (p[DelaySync]), ctx.transport) * ctx.transport.samplesPerQuarter();
    else
        delayTime = d[DelayMs].fromNormalised (p[DelayMs]) * 0.001 * sampleRate;
    delayTime = std::min (delayTime, sampleRate * 1.5);
    silenceWindow = std::max (0.3, 2.0 * delayTime / sampleRate);

    // Per-band coefficients, delays, pans for this block.
    double a1[kMaxBands], a2[kMaxBands], a3[kMaxBands], kk[kMaxBands], dly[kMaxBands];
    float gl[kMaxBands], gr[kMaxBands];
    bool on[kMaxBands];
    for (int b = 0; b < kMaxBands; ++b)
    {
        const double f = bandFrequency (b, base, relation, ctx.transport.keyRoot, ctx.transport.keyScale);
        on[b] = b < nBands && f < sampleRate * 0.45 && f > 20.0;
        if (! on[b])
            continue;
        const double g = std::tan (kPi * f / sampleRate);
        kk[b] = 1.0 / q;
        a1[b] = 1.0 / (1.0 + g * (g + kk[b]));
        a2[b] = g * a1[b];
        a3[b] = g * a2[b];
        dly[b] = mode == 0 ? std::max (4.0, sampleRate / f) : std::max (1.0, delayTime * (b + 1) / nBands);
        float panPos = 0.0f;
        if (pan == 1) panPos = (b % 2 == 0) ? -0.8f : 0.8f;
        if (pan == 2) panPos = nBands > 1 ? -1.0f + 2.0f * (float) b / (float) (nBands - 1) : 0.0f;
        panGains (panPos, gl[b], gr[b]);
    }
    if (mode != lastMode)
    {
        smoothDelay.fill (-1.0); // different kind of delay: start there
        lastMode = mode;
    }
    for (int b = 0; b < kMaxBands; ++b)
        if (on[b] && smoothDelay[(size_t) b] < 0.0)
            smoothDelay[(size_t) b] = dly[b];
    const double glide = std::exp (-1.0 / (0.02 * sampleRate)); // no zipper when a time or pitch moves

    const float norm = 1.0f / std::sqrt ((float) std::max (1, nBands));

    for (int i = 0; i < io.numSamples; ++i)
    {
        float out[2] = { 0.0f, 0.0f };
        for (int b = 0; b < kMaxBands; ++b)
            if (on[b])
            {
                double& sd = smoothDelay[(size_t) b];
                sd = dly[b] + glide * (sd - dly[b]);
            }
        for (int c = 0; c < 2; ++c)
        {
            const float x = io.ch[c][i];
            if (mode != 0)
                shared[(size_t) c].push (x + std::tanh (fb * lastOut[(size_t) c]));

            float sumL = 0.0f, sumR = 0.0f;
            for (int b = 0; b < kMaxBands; ++b)
            {
                if (! on[b])
                    continue;
                Band& st = bands[(size_t) c][(size_t) b];
                double in;
                if (mode == 0)
                {
                    // Tonal: each band is a resonator tuned to its frequency.
                    RingBuffer& res = resonators[(size_t) c][(size_t) b];
                    in = x + fb * res.readHermite (smoothDelay[(size_t) b] - 1.0);
                }
                else
                {
                    in = shared[(size_t) c].readHermite (smoothDelay[(size_t) b]);
                }
                const double v3 = in - st.ic2;
                const double v1 = a1[b] * st.ic1 + a2[b] * v3;
                const double v2 = st.ic2 + a2[b] * st.ic1 + a3[b] * v3;
                st.ic1 = 2.0 * v1 - st.ic1;
                st.ic2 = 2.0 * v2 - st.ic2;
                const float y = (float) (v1 * kk[b]); // unity-peak band-pass
                if (mode == 0)
                    resonators[(size_t) c][(size_t) b].push (y);
                // Each input channel is spread by the band's pan.
                sumL += y * gl[b] * (c == 0 ? 1.0f : 0.0f);
                sumR += y * gr[b] * (c == 1 ? 1.0f : 0.0f);
                if (pan != 0)
                {
                    // Cross-feed so panned bands of one side reach the other.
                    sumL += y * gl[b] * (c == 1 ? 1.0f : 0.0f);
                    sumR += y * gr[b] * (c == 0 ? 1.0f : 0.0f);
                }
            }
            out[0] += sumL;
            out[1] += sumR;
        }
        const float scale = norm * (pan != 0 ? 0.5f : 1.0f);
        io.ch[0][i] = out[0] * scale;
        io.ch[1][i] = out[1] * scale;
        lastOut[0] = io.ch[0][i];
        lastOut[1] = io.ch[1][i];
    }
}

} // namespace mod8::fx
