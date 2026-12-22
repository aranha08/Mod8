#pragma once

#include "mod8/core/Effect.h"
#include "mod8/effects/BufferSource.h"
#include "mod8/effects/EffectUtils.h"
#include "mod8/effects/SliceRepeater.h"

namespace mod8::fx
{

// Common part of both stutters: capture on activation (Key Sync aligned by
// the slot), optional retrigger on the grid, per-repeat gate, L/R pan
// alternation and semitone-snapped pitch jitter.
class StutterBase : public Effect
{
public:
    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void onActivate (const ProcessContext& ctx) noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    bool usesActivationThreshold() const noexcept override { return true; }
    bool readsHistory() const noexcept override { return true; }

protected:
    struct Common
    {
        float gateWidth, gateTail, panWidth, jitterSemis, jitterChance;
        int retrigger;
        bool chain;
    };

    // Subclass: read params at the start of the block.
    virtual Common readCommon (const float* params) const noexcept = 0;
    // Subclass: called per sample before rendering; may restart the repeat.
    virtual void perSample (const float* params, const ProcessContext& ctx, int i) noexcept { (void) params; (void) ctx; (void) i; }
    // Subclass: length (in samples) of the next repeat.
    virtual double nextLength (const float* params, const ProcessContext& ctx, int i) noexcept = 0;
    // Subclass: reset its own state at (re)capture.
    virtual void onCapture (const ProcessContext& ctx, int i) noexcept { (void) ctx; (void) i; }

    void forceNewRepeat() noexcept { restartRequested = true; }

    double sampleRate = 48000.0;
    Random rng;
    SliceRepeater repeater;
    BufferSource source;

private:
    void capture (const ProcessContext& ctx, int i) noexcept;
    SliceRepeater::Repeat makeRepeat (const Common& c, double length) noexcept;

    bool activatePending = false;
    bool restartRequested = false;
    GridWatch retriggerGrid;
};

// Stutter R: one rate knob stepping through tempo-synced values
// (1 bar .. 1/64, straight/triplet/dotted).
class StutterR final : public StutterBase
{
public:
    enum Param
    {
        RateSetP, Rate, GateWidth, GateTail, PanWidth, JitterSemis, JitterChance, Retrigger, Source, NumParams
    };

    const char* typeId() const noexcept override { return "mod8.stutter.r"; }
    const char* displayName() const noexcept override { return "Stutter R"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;
    void valueText (size_t p, float norm, char* buf, size_t size) const noexcept override;

private:
    Common readCommon (const float* params) const noexcept override;
    double nextLength (const float* params, const ProcessContext& ctx, int i) noexcept override;
};

// Stutter Q: rate swept between a slow and a fast value by a position
// control (the main knob by default) and/or an automatic sweep, with
// Stutter Edit style quantize modes.
class StutterQ final : public StutterBase
{
public:
    enum Param
    {
        RateSetP, RateSlow, RateFast, Position, SweepLength, Quantize, Step, Mode,
        GateWidth, GateTail, PanWidth, JitterSemis, JitterChance, Retrigger, Source, NumParams
    };

    enum class QuantizeMode
    {
        Free, Closest, Walk, Skip, Stagger, Random
    };

    const char* typeId() const noexcept override { return "mod8.stutter.q"; }
    const char* displayName() const noexcept override { return "Stutter Q"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override;
    void valueText (size_t p, float norm, char* buf, size_t size) const noexcept override;

private:
    Common readCommon (const float* params) const noexcept override;
    void perSample (const float* params, const ProcessContext& ctx, int i) noexcept override;
    double nextLength (const float* params, const ProcessContext& ctx, int i) noexcept override;
    void onCapture (const ProcessContext& ctx, int i) noexcept override;

    float position (const float* params, const ProcessContext& ctx, int i) const noexcept;
    void quantizeStep (const float* params, float pos) noexcept;

    double captureIndex = 0.0;   // absolute history index at capture
    double captureQuarter = 0.0; // ppq at capture
    static constexpr double kNoCell = -1.0e300; // (cells are negative in a host's count-in)
    double lastStepCell = kNoCell;
    int k = 0;                   // position in the current rate list
    int patternIndex = 0;
    double freeLength = 0.0;     // Free mode: held continuous length
};

} // namespace mod8::fx
