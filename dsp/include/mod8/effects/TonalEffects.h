#pragma once

#include "mod8/core/Effect.h"
#include "mod8/core/Smoother.h"
#include "mod8/effects/DspBlocks.h"

#include <array>
#include <vector>

namespace mod8::fx
{

// ---------------------------------------------------------------- Tonal delay

// Short tuned feedback delays (L and R), tuned from the global song key:
// Note L / Note R count steps from the key root in the chosen Interval unit
// (semitones, scale steps, fifths or octaves). Hold freezes the tone.
class TonalDelay final : public Effect
{
public:
    enum Param
    {
        NoteL, NoteR, Unit, Octave, Feedback, Damping, Hold, NumParams
    };

    const char* typeId() const noexcept override { return "mod8.tonaldelay"; }
    const char* displayName() const noexcept override { return "Tonal Delay"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Feedback ? 0.12f : 0.0f; }

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 8.0; }

    // MIDI note the L (0) or R (1) delay is tuned to, for the current settings.
    static double noteFor (int steps, int unit, int octave, int keyRoot, int keyScale) noexcept;

private:
    double sampleRate = 48000.0;
    std::array<RingBuffer, 2> lines;
    std::array<double, 2> damp {};
    std::array<OnePoleSmoother, 2> delay;
    LinearSmoother holdAmount;
    bool first = true;
};

// ---------------------------------------------------------------- Ring mod

// Monophonic pitch tracker (YIN on a ~12 kHz decimated signal).
class PitchTracker
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    void push (float x) noexcept;      // one input sample (mono)
    double pitchHz() const noexcept { return pitch; } // 0 until a pitch was found

private:
    void analyse() noexcept;

    double sampleRate = 48000.0, rate = 12000.0;
    int decimation = 4, decimCount = 0;
    float decimSum = 0.0f;
    std::vector<float> buf;
    int writePos = 0, sinceAnalysis = 0;
    std::vector<float> diff;
    double pitch = 0.0;
};

// Ring modulator: an oscillator (sine, triangle, pulse, saw) multiplies
// the input. Tuned in Hz, as a note, or following the input pitch (plus an
// interval). Chord mode runs several oscillators (e.g. major = 4).
// Shape blends ring modulation into amplitude modulation.
class RingModEffect final : public Effect
{
public:
    enum Param
    {
        Wave, Tune, Frequency, Note, FollowInterval, Fine, Chord, Shape, NumParams
    };
    static constexpr int kMaxVoices = 4;

    const char* typeId() const noexcept override { return "mod8.ringmod"; }
    const char* displayName() const noexcept override { return "Ring Mod"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Frequency ? 0.3f : 0.0f; }
    void valueText (size_t p, float norm, char* buf, size_t size) const noexcept override;

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;

    double trackedPitch() const noexcept { return tracker.pitchHz(); }

private:
    double sampleRate = 48000.0;
    std::array<double, kMaxVoices> phase {};
    PitchTracker tracker;
    OnePoleSmoother freqSmooth;
    double heldFreq = 440.0;
    bool first = true;
};

// ---------------------------------------------------------------- Spectral bank

// Filter bank with up to 32 bands, each with its own delay and band-pass
// (Turnado Spectralizer style). Delay modes: Tonal (each band a resonator
// tuned to its own frequency), Sync / Free (band delays spread from 1/N to
// 1x the delay time). Band frequencies follow a relation from the base
// Frequency: harmonics, third-octaves, or the notes of the global scale.
class SpectralBank final : public Effect
{
public:
    enum Param
    {
        DelayMode, DelaySync, DelayMs, Frequency, Relation, Resonance, Bands, Pan, Feedback, NumParams
    };
    static constexpr int kMaxBands = 32;

    const char* typeId() const noexcept override { return "mod8.spectral"; }
    const char* displayName() const noexcept override { return "Spectral Bank"; }
    std::span<const ParamDesc> params() const noexcept override;
    float defaultMacroAmount (size_t p) const noexcept override { return p == Resonance ? 0.4f : 0.0f; }

    void prepare (const PrepareInfo& info) override;
    void reset() noexcept override;
    void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept override;
    double tailSeconds() const noexcept override { return 6.0; }
    double silenceWindowSeconds() const noexcept override { return silenceWindow; }

    // Frequency of band k for the given settings (for tests and the GUI).
    static double bandFrequency (int k, double base, int relation, int keyRoot, int keyScale) noexcept;

private:
    struct Band
    {
        double ic1 = 0.0, ic2 = 0.0;
    };

    double sampleRate = 48000.0;
    std::array<RingBuffer, 2> shared;                            // Sync / Free
    std::array<std::array<RingBuffer, kMaxBands>, 2> resonators; // Tonal
    std::array<std::array<Band, kMaxBands>, 2> bands {};
    std::array<double, kMaxBands> smoothDelay {}; // samples, < 0 = not set yet
    int lastMode = -1;
    std::array<float, 2> lastOut {};
    double silenceWindow = 0.5;
};

} // namespace mod8::fx
