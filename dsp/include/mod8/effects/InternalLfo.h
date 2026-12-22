#pragma once

#include "mod8/core/Parameters.h"
#include "mod8/core/Transport.h"
#include "mod8/effects/EffectUtils.h"
#include "mod8/engine/Modulation.h"

#include <cmath>

namespace mod8::fx
{

// Built-in sweep LFO for modulation effects (flanger, phaser, chorus).
// Synced rates are locked to the song position while the host plays, so
// sweeps line up with the music; free rates (Hz) run continuously.
class InternalLfo
{
public:
    enum class Wave
    {
        Sine, Triangle, SawUp, SawDown, Random
    };
    static constexpr const char* kWaveNames[] = { "Sine", "Triangle", "Saw Up", "Saw Down", "Random" };
    static constexpr const char* kModeNames[] = { "Sync", "Free" };

    static const char* const* syncNames() noexcept
    {
        static const char* names[kLfoSyncRates.size()] = {};
        if (names[0] == nullptr)
            for (size_t i = 0; i < kLfoSyncRates.size(); ++i)
                names[i] = kLfoSyncRates[i].name;
        return names;
    }

    // Parameter descriptions an effect can copy into its table.
    static ParamDesc modeDesc() { return { "rateMode", "Rate Mode", 0.0f, 1.0f, 0.0f, 1.0f, 2, "", kModeNames }; }
    static ParamDesc syncDesc (float defaultIndex)
    {
        return { "rateSync", "Rate", 0.0f, (float) (kLfoSyncRates.size() - 1), defaultIndex, 1.0f, (int) kLfoSyncRates.size(), "", syncNames() };
    }
    static ParamDesc hzDesc (float def) { return { "rateHz", "Rate (Hz)", 0.01f, 20.0f, def, 1.0f, 0, "Hz", nullptr, true }; }
    static ParamDesc waveDesc() { return { "wave", "Wave", 0.0f, 4.0f, 0.0f, 1.0f, 5, "", kWaveNames }; }

    void reset (uint64_t seed = 1) noexcept
    {
        freePhase = 0.0;
        rng.seed (seed);
        randA = rng.bipolar();
        randB = rng.bipolar();
        lastCycle = 0.0;
    }

    // Sets up the rate for this block. Call once per block.
    void configure (bool sync, int syncIndex, float hz, const TransportInfo& t, double sampleRate) noexcept
    {
        const auto& r = kLfoSyncRates[(size_t) std::clamp (syncIndex, 0, (int) kLfoSyncRates.size() - 1)];
        periodQuarters = r.bars ? r.quarters * t.quarterNotesPerBar() : r.quarters;
        songLocked = sync && t.isPlaying;
        if (sync)
            increment = 1.0 / (periodQuarters * t.samplesPerQuarter());
        else
            increment = std::clamp ((double) hz, 0.01, 40.0) / sampleRate;
        transport = t;
    }

    // Phase (cycles) at sample i of the block, then advances free phase.
    double phaseAt (int i) noexcept
    {
        double cycles;
        if (songLocked)
            cycles = transport.ppqAt (i) / periodQuarters;
        else
            cycles = freePhase;
        freePhase += increment;

        // New random targets on each cycle.
        const double c = std::floor (cycles);
        if (c != lastCycle)
        {
            lastCycle = c;
            randA = randB;
            randB = rng.bipolar();
        }
        return cycles;
    }

    // Bipolar value -1..1 at a phase (cycles), with an extra offset.
    float value (Wave w, double cycles, double offset = 0.0) const noexcept
    {
        double p = cycles + offset;
        p -= std::floor (p);
        switch (w)
        {
            case Wave::Sine:     return (float) std::sin (2.0 * kPi * p);
            case Wave::Triangle: return (float) (p < 0.25 ? 4.0 * p : (p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0));
            case Wave::SawUp:    return (float) (2.0 * p - 1.0);
            case Wave::SawDown:  return (float) (1.0 - 2.0 * p);
            case Wave::Random:
            {
                const float s = (float) (0.5 - 0.5 * std::cos (kPi * p));
                return randA + s * (randB - randA);
            }
        }
        return 0.0f;
    }

private:
    TransportInfo transport;
    double periodQuarters = 1.0, increment = 0.0, freePhase = 0.0, lastCycle = 0.0;
    bool songLocked = false;
    Random rng;
    float randA = 0.0f, randB = 0.0f;
};

} // namespace mod8::fx
