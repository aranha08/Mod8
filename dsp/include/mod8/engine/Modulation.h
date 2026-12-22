#pragma once

#include "mod8/core/AudioBlock.h"
#include "mod8/core/Constants.h"
#include "mod8/core/TransformCurve.h"
#include "mod8/core/Transport.h"

#include <array>
#include <cstdint>

namespace mod8
{

// ---------------------------------------------------------------- settings

inline constexpr int kNumLfos = 8;
inline constexpr int kNumModSources = kNumLfos + 1; // + envelope follower
inline constexpr int kEnvelopeSource = kNumLfos;
inline constexpr int kMaxModAssignments = 128;
inline constexpr int kMaxLfoPoints = 32;

enum class LfoWave
{
    Sine, Triangle, SawUp, SawDown, Square, SampleHold, SmoothRandom, Custom
};

enum class LfoTrigger
{
    Free,      // runs continuously
    Song,      // phase locked to the host song position (sync rates)
    Retrigger  // restarts when a chosen slot switches on
};

// Tempo-synced LFO periods, longest first.
struct LfoSyncRate
{
    const char* name;
    double quarters; // bars: multiplied by the time signature at runtime
    bool bars;
};
inline constexpr std::array<LfoSyncRate, 17> kLfoSyncRates { {
    { "8 bars", 8.0, true }, { "4 bars", 4.0, true }, { "2 bars", 2.0, true }, { "1 bar", 1.0, true },
    { "1/2.", 3.0, false }, { "1/2", 2.0, false }, { "1/2T", 4.0 / 3.0, false },
    { "1/4.", 1.5, false }, { "1/4", 1.0, false }, { "1/4T", 2.0 / 3.0, false },
    { "1/8.", 0.75, false }, { "1/8", 0.5, false }, { "1/8T", 1.0 / 3.0, false },
    { "1/16.", 0.375, false }, { "1/16", 0.25, false }, { "1/16T", 1.0 / 6.0, false },
    { "1/32", 0.125, false },
} };

struct LfoSettings
{
    LfoWave wave = LfoWave::Sine;
    bool sync = true;
    int syncIndex = 8;        // kLfoSyncRates, default 1/4
    float hz = 1.0f;          // free rate, 0.01 .. 40 Hz
    float phase = 0.0f;       // start / offset, 0..1
    LfoTrigger trigger = LfoTrigger::Song;
    int retriggerSlot = 0;    // 0..7, for LfoTrigger::Retrigger
    bool oneShot = false;     // run one cycle, then hold (Free / Retrigger)
    float amount = 1.0f;      // output level 0..1
    float smooth = 0.0f;      // output slew 0..1 (0 .. 100 ms)
    int numPoints = 0;        // custom shape (x ascending 0..1, y -1..1)
    std::array<CurvePoint, kMaxLfoPoints> points {};
};

struct EnvelopeSettings
{
    float attackMs = 10.0f;
    float releaseMs = 150.0f;
    float gainDb = 0.0f;
    float amount = 1.0f;
    bool useSidechain = false; // follow the sidechain input instead of the plugin input
};

enum class ModTarget
{
    SlotParam,  // slot, param
    Knob,       // slot (main knob)
    Morph,
    LfoRate,    // slot = LFO index; +-4 octaves at full depth
    LfoAmount   // slot = LFO index
};

struct ModAssignment
{
    int source = 0;     // 0..7 LFOs, 8 = envelope follower
    ModTarget target = ModTarget::SlotParam;
    int slot = 0;
    int param = 0;
    float depth = 0.0f; // -1..1, in normalised units of the target
    bool unipolar = false;
    int effect = -1;    // plugin layer: the effect a SlotParam mapping was made for (not used here)
};

struct ModulationSettings
{
    std::array<LfoSettings, kNumLfos> lfos {};
    EnvelopeSettings envelope;
    std::array<ModAssignment, kMaxModAssignments> assignments {};
    int numAssignments = 0;
};

// ---------------------------------------------------------------- engine

// Evaluated once per control tick (kControlInterval samples).
class ModulationEngine
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    // `input` is the plugin input for this tick (envelope follower).
    // `activations[k]` counts how often slot k has switched on.
    void tick (const ModulationSettings& s, const TransportInfo& t, const StereoBlock& input,
               const uint32_t activations[kNumSlots]) noexcept;

    // Results of the last tick.
    const float* slotOffsets (int slot) const noexcept { return slotMod[(size_t) slot].data(); }
    float knobOffset (int slot) const noexcept { return knobMod[(size_t) slot]; }
    float morphOffset() const noexcept { return morphMod; }
    // Bipolar source value -1..1 (after amount), for the GUI.
    float sourceValue (int source) const noexcept { return bipolar[(size_t) source]; }

    // One LFO cycle shape at phase 0..1 (for tests and the GUI preview).
    static float shape (const LfoSettings& s, double phase, float randomA, float randomB) noexcept;

private:
    struct LfoState
    {
        double phase = 0.0;      // 0..1 within the cycle, phase offset included
        double cycles = 0.0;     // running phase in cycles, without the offset
        double cell = 0.0;       // the cycle the random values belong to
        double run = 0.0;        // cycles since the last (re)trigger (one-shot)
        float randA = 0.0f, randB = 0.0f;
        float out = 0.0f;        // after smoothing
        bool holding = false;    // one-shot finished
        uint32_t seenActivations = 0;
    };

    float nextRandom() noexcept;
    void advanceLfo (int k, const LfoSettings& s, const TransportInfo& t, double rateScale) noexcept;

    double sampleRate = 48000.0;
    std::array<LfoState, kNumLfos> lfos {};
    double envelope = 0.0;
    uint64_t rng = 0x1234567887654321ull;

    std::array<float, kNumModSources> bipolar {}, unipolar {};
    std::array<std::array<float, kMaxParamsPerEffect>, kNumSlots> slotMod {};
    std::array<float, kNumSlots> knobMod {};
    float morphMod = 0.0f;
    std::array<float, kNumLfos> lfoRateMod {}, lfoAmountMod {}; // applied next tick
};

} // namespace mod8
