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
        randomSeed = seed;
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
            freePhase = transport.ppqAt (i) / periodQuarters; // carries on from here when the song stops
        cycles = freePhase;
        freePhase += increment;
        return cycles;
    }

    // Bipolar value -1..1 at a phase (cycles), with an extra offset.
    float value (Wave w, double cycles, double offset = 0.0) const noexcept
    {
        double p = cycles + offset;
        const double cycle = std::floor (p);
        p -= cycle;
        switch (w)
        {
            case Wave::Sine:     return (float) std::sin (2.0 * kPi * p);
            case Wave::Triangle: return (float) (p < 0.25 ? 4.0 * p : (p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0));
            case Wave::SawUp:    return (float) (2.0 * p - 1.0);
            case Wave::SawDown:  return (float) (1.0 - 2.0 * p);
            case Wave::Random:
            {
                // One fixed random value per cycle, so every voice and
                // channel moves smoothly whatever its phase offset.
                const float s = (float) (0.5 - 0.5 * std::cos (kPi * p));
                const float a = randomAt ((int64_t) cycle), b = randomAt ((int64_t) cycle + 1);
                return a + s * (b - a);
            }
        }
        return 0.0f;
    }

private:
    float randomAt (int64_t cycle) const noexcept
    {
        uint64_t x = (uint64_t) cycle * 0x9E3779B97F4A7C15ull + randomSeed * 0xD1B54A32D192ED03ull;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        x ^= x >> 31;
        return (float) (x >> 40) * (1.0f / 8388608.0f) - 1.0f; // -1..1
    }

    TransportInfo transport;
    double periodQuarters = 1.0, increment = 0.0, freePhase = 0.0;
    bool songLocked = false;
    uint64_t randomSeed = 1;
};

} // namespace mod8::fx
