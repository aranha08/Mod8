#pragma once

#include "mod8/core/Biquad.h"
#include "mod8/core/Effect.h"
#include "mod8/core/BankExchange.h"
#include "mod8/effects/BufferSource.h"

#include <array>
#include <cstdint>
#include <memory>

namespace mod8::fx
{

// ---------------------------------------------------------------- patterns

struct RhythmPattern
{
    static constexpr int kMaxSteps = 64;
    char name[24] = {};
    int numSteps = 16;                      // 4, 8, 16, 32 or free (1..64)
    std::array<float, kMaxSteps> values {}; // volume/filter: 0..1, time: look-back in steps
};

// 36 patterns plus the order the main knob steps through them.
// The order may repeat patterns and may be shorter than 36.
struct RhythmBank
{
    static constexpr int kNumPatterns = 36;
    std::array<RhythmPattern, kNumPatterns> patterns {};
    std::array<uint8_t, kNumPatterns> order {};
    int orderLength = kNumPatterns;
};

enum class RhythmType
{
    Volume, Filter, Time
};

// Factory content for each type.
std::unique_ptr<RhythmBank> makeFactoryBank (RhythmType type);

// ---------------------------------------------------------------- effects

// Shared engine: host-synced step clock with swing, pattern selection from
// the main knob through the bank's order, switching on the next step or bar,
// hard/smooth transitions, and lock-free bank updates from the GUI.
class RhythmBase : public Effect
{
public:
    // Common parameters (each subclass appends its own after these).
    enum CommonParam
    {
        Pattern, StepSize, Switch, Smooth, Swing, NumCommon
    };

    explicit RhythmBase (RhythmType type);

    // ----- message thread -----
    // Replace the patterns/order. Returns false if the hand-over is full.
    bool submitBank (std::unique_ptr<RhythmBank> bank) noexcept;
    // Delete banks the audio thread has released.
    void collectGarbage() noexcept;
    // The bank as last submitted (for the GUI; message thread only).
    const RhythmBank& editableBank() const noexcept { return bank.latest(); }

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void onActivate (const ProcessContext& ctx) noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Pattern ? 1.0f : 0.0f; }
    void valueText (size_t p, float norm, char* buf, size_t size) const noexcept override;

    int currentPatternIndex() const noexcept { return current; }

protected:
    struct StepInfo
    {
        int64_t step;      // global step counter
        double stepLength; // samples
    };

    // Called by subclasses once per sample: advances the clock, handles
    // pattern switching and returns the current pattern value.
    float tick (const float* params, const ProcessContext& ctx, int i, StepInfo& info) noexcept;
    bool isSmooth (const float* params) const noexcept;
    const RhythmPattern& pattern() const noexcept { return bank.active().patterns[(size_t) current]; }

    double sampleRate = 48000.0;

private:
    int targetPattern (const float* params) const noexcept;

    BankExchange<RhythmBank> bank;

    int current = 0;
    bool switchPending = true;
    int64_t lastStep = INT64_MIN;
    int64_t lastBar = INT64_MIN;
    double freeSamples = 0.0; // clock when the transport is stopped
};

class RhythmVolume final : public RhythmBase
{
public:
    enum Param
    {
        Depth = NumCommon, NumParams
    };
    RhythmVolume() : RhythmBase (RhythmType::Volume) {}
    const char* typeId() const noexcept override { return "mod8.rhythm.volume"; }
    const char* displayName() const noexcept override { return "Rhythm Volume"; }
    std::span<const ParamDesc> params() const noexcept override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;

private:
    double gain = 1.0;
};

class RhythmFilter final : public RhythmBase
{
public:
    enum Param
    {
        Depth = NumCommon, HighPassMax, LowPassMin, Resonance, NumParams
    };
    RhythmFilter() : RhythmBase (RhythmType::Filter) {}
    const char* typeId() const noexcept override { return "mod8.rhythm.filter"; }
    const char* displayName() const noexcept override { return "Rhythm Filter"; }
    std::span<const ParamDesc> params() const noexcept override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;

private:
    struct Svf
    {
        double ic1 = 0.0, ic2 = 0.0;
    };
    double amount = 1.0;
    std::array<Svf, 2> hp {}, lp {};
};

// Plays audio from up to 8 beats ago, per step (MRhythmizer-style time
// sequences). Reads the global history buffer; passes the dry input where
// the buffer does not hold that audio yet.
class RhythmTime final : public RhythmBase
{
public:
    enum Param
    {
        Source = NumCommon, NumParams
    };
    RhythmTime() : RhythmBase (RhythmType::Time) {}
    const char* typeId() const noexcept override { return "mod8.rhythm.time"; }
    const char* displayName() const noexcept override { return "Rhythm Time"; }
    std::span<const ParamDesc> params() const noexcept override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    bool readsHistory() const noexcept override { return true; }
    void prepare (const PrepareInfo& info) override;

    static constexpr double kMaxLookbackQuarters = 8.0;

private:
    BufferSource source;
    int64_t currentLag = 0, previousLag = 0; // samples
    int fadeLeft = 0, fadeLength = 1;
};

} // namespace mod8::fx
