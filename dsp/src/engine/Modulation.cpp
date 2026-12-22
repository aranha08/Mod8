#include "mod8/engine/Modulation.h"

#include <algorithm>
#include <cmath>

namespace mod8
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
}

void ModulationEngine::prepare (double sr)
{
    sampleRate = sr;
    reset();
}

void ModulationEngine::reset() noexcept
{
    for (auto& l : lfos)
    {
        l = {};
        l.randA = nextRandom();
        l.randB = nextRandom();
    }
    envelope = 0.0;
    bipolar.fill (0.0f);
    unipolar.fill (0.0f);
    for (auto& s : slotMod)
        s.fill (0.0f);
    knobMod.fill (0.0f);
    morphMod = 0.0f;
    lfoRateMod.fill (0.0f);
    lfoAmountMod.fill (0.0f);
}

float ModulationEngine::nextRandom() noexcept
{
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return (float) ((double) (rng >> 11) * (2.0 / 9007199254740992.0) - 1.0); // -1..1
}

float ModulationEngine::shape (const LfoSettings& s, double phase, float randomA, float randomB) noexcept
{
    const double p = phase - std::floor (phase);
    switch (s.wave)
    {
        case LfoWave::Sine:      return (float) std::sin (2.0 * kPi * p);
        case LfoWave::Triangle:  return (float) (p < 0.25 ? 4.0 * p : (p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0));
        case LfoWave::SawUp:     return (float) (2.0 * p - 1.0);
        case LfoWave::SawDown:   return (float) (1.0 - 2.0 * p);
        case LfoWave::Square:    return p < 0.5 ? 1.0f : -1.0f;
        case LfoWave::SampleHold: return randomA;
        case LfoWave::SmoothRandom:
        {
            const float w = (float) (0.5 - 0.5 * std::cos (kPi * p));
            return randomA + w * (randomB - randomA);
        }
        case LfoWave::Custom:
        {
            if (s.numPoints <= 0)
                return 0.0f;
            const auto& pts = s.points;
            const int n = std::min (s.numPoints, kMaxLfoPoints);
            if (p <= pts[0].x)
                return pts[0].y;
            for (int i = 1; i < n; ++i)
                if (p <= pts[(size_t) i].x)
                {
                    const auto& a = pts[(size_t) i - 1];
                    const auto& b = pts[(size_t) i];
                    const double w = b.x > a.x ? (p - a.x) / (b.x - a.x) : 1.0;
                    return (float) (a.y + (b.y - a.y) * w);
                }
            return pts[(size_t) n - 1].y;
        }
    }
    return 0.0f;
}

void ModulationEngine::advanceLfo (int k, const LfoSettings& s, const TransportInfo& t, double rateScale) noexcept
{
    LfoState& st = lfos[(size_t) k];
    const double n = kControlInterval;

    double periodSamples;
    if (s.sync)
    {
        const auto& r = kLfoSyncRates[(size_t) std::clamp (s.syncIndex, 0, (int) kLfoSyncRates.size() - 1)];
        const double q = r.bars ? r.quarters * t.quarterNotesPerBar() : r.quarters;
        periodSamples = q * t.samplesPerQuarter();
    }
    else
    {
        periodSamples = sampleRate / std::clamp ((double) s.hz, 0.01, 40.0);
    }
    const double inc = n / periodSamples * rateScale;
    if (! s.oneShot)
    {
        st.holding = false; // one-shot switched off: run on
        st.run = 0.0;
    }

    const bool songLocked = s.trigger == LfoTrigger::Song && s.sync && t.isPlaying && std::abs (rateScale - 1.0) < 1e-6;
    if (songLocked)
    {
        // Phase follows the song position exactly (stays in time when the
        // host jumps or loops).
        const auto& r = kLfoSyncRates[(size_t) std::clamp (s.syncIndex, 0, (int) kLfoSyncRates.size() - 1)];
        const double q = r.bars ? r.quarters * t.quarterNotesPerBar() : r.quarters;
        st.cycles = t.ppqAtBlockStart / q;
        st.holding = false;
    }
    else if (! st.holding)
    {
        st.cycles += inc;
        st.run += inc;
    }

    // Random waves: new value on every boundary of the cycle that is heard
    // (phase offset included, or Smooth Random would jump).
    const double cell = std::floor (st.cycles + s.phase);
    if (cell != st.cell)
    {
        st.cell = cell;
        st.randA = st.randB;
        st.randB = nextRandom();
        if (s.wave == LfoWave::SampleHold)
            st.randA = st.randB;
    }

    if (s.oneShot && s.trigger != LfoTrigger::Song && st.run >= 1.0)
    {
        st.cycles -= st.run - (1.0 - 1e-9); // hold the end of the cycle
        st.run = 1.0 - 1e-9;
        st.holding = true;
    }
    st.phase = st.cycles + s.phase - std::floor (st.cycles + s.phase);
}

void ModulationEngine::tick (const ModulationSettings& s, const TransportInfo& t, const StereoBlock& input,
                             const uint32_t activations[kNumSlots]) noexcept
{
    // ---- LFOs
    for (int k = 0; k < kNumLfos; ++k)
    {
        const LfoSettings& ls = s.lfos[(size_t) k];
        LfoState& st = lfos[(size_t) k];

        if (ls.trigger == LfoTrigger::Retrigger)
        {
            const uint32_t a = activations[std::clamp (ls.retriggerSlot, 0, kNumSlots - 1)];
            if (a != st.seenActivations)
            {
                st.seenActivations = a;
                st.cycles = 0.0;
                st.cell = std::floor ((double) ls.phase);
                st.run = 0.0;
                st.holding = false;
                st.randA = nextRandom();
                st.randB = nextRandom();
            }
        }
        else
        {
            st.seenActivations = activations[std::clamp (ls.retriggerSlot, 0, kNumSlots - 1)];
        }

        const double rateScale = std::pow (2.0, 4.0 * std::clamp (lfoRateMod[(size_t) k], -1.0f, 1.0f));
        advanceLfo (k, ls, t, rateScale);

        float v = shape (ls, st.phase, st.randA, st.randB);
        if (ls.smooth > 0.0f)
        {
            const double tau = ls.smooth * 0.1 * sampleRate;
            const float c = (float) std::exp (-kControlInterval / tau);
            st.out = v + c * (st.out - v);
        }
        else
        {
            st.out = v;
        }

        const float amount = std::clamp (ls.amount + lfoAmountMod[(size_t) k], 0.0f, 1.0f);
        bipolar[(size_t) k] = st.out * amount;
        unipolar[(size_t) k] = (st.out * 0.5f + 0.5f) * amount;
    }

    // ---- Envelope follower (peak, attack/release)
    {
        const EnvelopeSettings& e = s.envelope;
        const double att = std::exp (-1.0 / (std::max (0.1f, e.attackMs) * 0.001 * sampleRate));
        const double rel = std::exp (-1.0 / (std::max (1.0f, e.releaseMs) * 0.001 * sampleRate));
        for (int i = 0; i < input.numSamples; ++i)
        {
            double x = std::max (std::abs ((double) input.ch[0][i]), std::abs ((double) input.ch[1][i]));
            if (! (x < 1.0e6)) // NaN / infinity (the sidechain comes straight from the host)
                x = 0.0;
            const double c = x > envelope ? att : rel;
            envelope = x + c * (envelope - x);
        }
        const float level = std::clamp ((float) envelope * std::pow (10.0f, e.gainDb / 20.0f), 0.0f, 1.0f) * e.amount;
        unipolar[kEnvelopeSource] = level;
        bipolar[kEnvelopeSource] = 2.0f * level - e.amount;
    }

    // ---- Matrix
    for (auto& sm : slotMod)
        sm.fill (0.0f);
    knobMod.fill (0.0f);
    morphMod = 0.0f;
    lfoRateMod.fill (0.0f);
    lfoAmountMod.fill (0.0f);

    const int n = std::clamp (s.numAssignments, 0, kMaxModAssignments);
    for (int a = 0; a < n; ++a)
    {
        const ModAssignment& m = s.assignments[(size_t) a];
        if (m.source < 0 || m.source >= kNumModSources || m.depth == 0.0f)
            continue;
        const float v = (m.unipolar ? unipolar : bipolar)[(size_t) m.source] * m.depth;
        const int slot = std::clamp (m.slot, 0, kNumSlots - 1);
        switch (m.target)
        {
            case ModTarget::SlotParam:
                if (m.param >= 0 && m.param < kMaxParamsPerEffect)
                    slotMod[(size_t) slot][(size_t) m.param] += v;
                break;
            case ModTarget::Knob:      knobMod[(size_t) slot] += v; break;
            case ModTarget::Morph:     morphMod += v; break;
            // LFO -> LFO: takes effect on the next tick (no feedback loops).
            case ModTarget::LfoRate:   lfoRateMod[(size_t) std::min (slot, kNumLfos - 1)] += v; break;
            case ModTarget::LfoAmount: lfoAmountMod[(size_t) std::min (slot, kNumLfos - 1)] += v; break;
        }
    }
}

} // namespace mod8
