#pragma once

#include "mod8/core/Effect.h"

#include <array>

namespace mod8::fx
{

// Vowel (formant) filter: three band-pass formants per vowel, morphing
// between Vowel A and Vowel B. Shift moves all formants (+-12 st).
class VowelFilter final : public Effect
{
public:
    enum Param
    {
        VowelA, VowelB, Morph, Resonance, Shift, NumParams
    };
    enum class Vowel
    {
        A, E, I, O, U
    };

    const char* typeId() const noexcept override { return "mod8.vowel"; }
    const char* displayName() const noexcept override { return "Vowel Filter"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Morph ? 1.0f : 0.0f; }

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;

private:
    struct Svf
    {
        double ic1 = 0.0, ic2 = 0.0;
    };
    double sampleRate = 48000.0;
    std::array<std::array<Svf, 3>, 2> formants {};
    std::array<double, 3> lastFreq {};
};

// A breakpoint of a filter sweep pattern.
struct SweepPoint
{
    float x;    // 0..1 through the pattern
    float y;    // cutoff, 0 (20 Hz) .. 1 (20 kHz), log
    int type;   // 0 LP, 1 HP, 2 BP for the segment starting here
};

struct SweepPattern
{
    const char* name;
    int numPoints;
    std::array<SweepPoint, 10> points;
};

// Filter Pattern (Turnado style): one of 16 preset sweeps runs from the
// moment the effect switches on. Speed: centre = the sweep completes once
// per Length; slower = only part of it; faster = several cycles, repeated
// (Repeat), mirrored (Ping Pong) or locked to the song (Synced). Range
// scales the sweep around the middle of the spectrum.
class FilterPattern final : public Effect
{
public:
    enum Param
    {
        Pattern, Length, Speed, SpeedMode, Range, Resonance, NumParams
    };
    static constexpr int kNumPatterns = 16;
    static const std::array<SweepPattern, kNumPatterns>& patterns() noexcept;
    // Cutoff (0..1) and type at a pattern position.
    static void evaluate (const SweepPattern& p, double x, float& y, int& type) noexcept;

    const char* typeId() const noexcept override { return "mod8.filterpattern"; }
    const char* displayName() const noexcept override { return "Filter Pattern"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Range ? 0.3f : 0.0f; }

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void onActivate (const ProcessContext&) noexcept override { elapsed = 0.0; }
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;

    double lastPosition() const noexcept { return position; }

private:
    struct Svf
    {
        double ic1 = 0.0, ic2 = 0.0;
    };
    double sampleRate = 48000.0;
    double elapsed = 0.0, position = 0.0;
    std::array<Svf, 2> svf {};
    std::array<float, 3> typeMix { 1.0f, 0.0f, 0.0f }; // LP / HP / BP weights (smoothed)
    double logCutoff = -1.0;
};

} // namespace mod8::fx
