#pragma once

#include "mod8/core/Constants.h"
#include "mod8/core/NoteValue.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace mod8
{

// The Morph knob: steps through the stored snapshots of the 8 main knob
// positions (positions only, per spec). Round 19: the fader spans only the
// snapshots that are stored, in number order; empty ones are skipped. With
// nothing stored the Morph has no effect.
struct MorphSettings
{
    std::array<std::array<float, kNumSlots>, kNumMorphSnapshots> snapshots {};
    std::array<bool, kNumMorphSnapshots> stored {};
    bool glide = true;   // false = jump to the nearest snapshot
    NoteValue jumpSync;  // Jump mode: wait for this grid (Off = immediately)

    // Indices of the stored snapshots, in order; returns how many.
    int storedList (int list[kNumMorphSnapshots]) const noexcept
    {
        int n = 0;
        for (int i = 0; i < kNumMorphSnapshots; ++i)
            if (stored[(size_t) i])
                list[n++] = i;
        return n;
    }
};

struct Morph
{
    // Where the fader is: between stored snapshots `a` and `b` (indices into
    // `snapshots`) at fraction t. Returns false if nothing is stored.
    static bool position (float morph, const MorphSettings& m, int& a, int& b, float& t) noexcept
    {
        int list[kNumMorphSnapshots];
        const int n = m.storedList (list);
        if (n == 0)
            return false;
        if (n == 1)
        {
            a = b = list[0];
            t = 0.0f;
            return true;
        }
        const float x = std::clamp (morph, 0.0f, 1.0f) * (float) (n - 1);
        const int i = std::min ((int) x, n - 2);
        a = list[i];
        b = list[i + 1];
        t = x - (float) i;
        return true;
    }

    // The snapshot Jump mode lands on (nearest stored), or -1.
    static int jumpTarget (float morph, const MorphSettings& m) noexcept
    {
        int a = -1, b = -1;
        float t = 0.0f;
        if (! position (morph, m, a, b, t))
            return -1;
        return t < 0.5f ? a : b;
    }

    // Glide: interpolated; Jump: the nearest stored snapshot. Returns false
    // (and leaves `out` alone) if nothing is stored.
    static bool evaluate (float morph, const MorphSettings& m, float out[kNumSlots]) noexcept
    {
        int a = -1, b = -1;
        float t = 0.0f;
        if (! position (morph, m, a, b, t))
            return false;
        if (! m.glide)
            return evaluateSnapshot (t < 0.5f ? a : b, m, out);
        const auto& sa = m.snapshots[(size_t) a];
        const auto& sb = m.snapshots[(size_t) b];
        for (int k = 0; k < kNumSlots; ++k)
            out[k] = sa[(size_t) k] + t * (sb[(size_t) k] - sa[(size_t) k]);
        return true;
    }

    // The fader value that lands exactly on stored snapshot `index`, or -1.
    static float faderFor (int index, const MorphSettings& m) noexcept
    {
        int list[kNumMorphSnapshots];
        const int n = m.storedList (list);
        for (int i = 0; i < n; ++i)
            if (list[i] == index)
                return n > 1 ? (float) i / (float) (n - 1) : 0.0f;
        return -1.0f;
    }

    static bool evaluateSnapshot (int index, const MorphSettings& m, float out[kNumSlots]) noexcept
    {
        if (index < 0 || index >= kNumMorphSnapshots || ! m.stored[(size_t) index])
            return false;
        const auto& s = m.snapshots[(size_t) index];
        std::copy (s.begin(), s.end(), out);
        return true;
    }
};

// Decides, per knob, whether the host knob value or the Morph output is in
// charge: whichever moved last wins. Lives on the audio thread.
class KnobArbiter
{
public:
    void reset (const float knobs[kNumSlots], float morph) noexcept
    {
        std::copy (knobs, knobs + kNumSlots, lastKnobs.begin());
        std::copy (knobs, knobs + kNumSlots, effective.begin());
        lastMorph = morph;
        fromMorph.fill (false);
        initialised = true;
    }

    const float* update (const float knobs[kNumSlots], float morph, const MorphSettings& m) noexcept
    {
        return update (knobs, morph, morph, m);
    }

    // `morph` is the user/host Morph value (decides who is in charge),
    // `morphModulated` the value after modulation (decides where Morph is).
    // Modulating Morph never steals a knob the user moved.
    // `jumpIndex` (Jump mode with a grid): the snapshot the engine has
    // switched to so far; -1 = follow the fader directly.
    const float* update (const float knobs[kNumSlots], float morph, float morphModulated, const MorphSettings& m,
                         int jumpIndex = -1) noexcept
    {
        if (! initialised)
            reset (knobs, morph);

        if (std::abs (morph - lastMorph) > 1.0e-6f)
        {
            fromMorph.fill (true);
            lastMorph = morph;
        }
        for (int k = 0; k < kNumSlots; ++k)
        {
            if (std::abs (knobs[k] - lastKnobs[(size_t) k]) > 1.0e-6f)
            {
                fromMorph[(size_t) k] = false;
                lastKnobs[(size_t) k] = knobs[k];
            }
        }

        float morphed[kNumSlots];
        const bool haveMorph = (! m.glide && jumpIndex >= 0) ? Morph::evaluateSnapshot (jumpIndex, m, morphed)
                                                             : Morph::evaluate (std::clamp (morphModulated, 0.0f, 1.0f), m, morphed);
        for (int k = 0; k < kNumSlots; ++k)
            effective[(size_t) k] = (fromMorph[(size_t) k] && haveMorph) ? morphed[k] : knobs[k];
        return effective.data();
    }

    const float* get() const noexcept { return effective.data(); }

    // Which knobs the Morph controls (bit k = knob k). Saved with the
    // project, so it reopens with the same one in charge (round 21).
    uint32_t morphOwnedMask() const noexcept
    {
        uint32_t m = 0;
        for (int k = 0; k < kNumSlots; ++k)
            if (fromMorph[(size_t) k])
                m |= 1u << k;
        return m;
    }
    void setMorphOwnedMask (uint32_t mask, const float knobs[kNumSlots], float morph) noexcept
    {
        reset (knobs, morph);
        for (int k = 0; k < kNumSlots; ++k)
            fromMorph[(size_t) k] = ((mask >> k) & 1u) != 0;
    }

private:
    std::array<float, kNumSlots> lastKnobs {}, effective {};
    std::array<bool, kNumSlots> fromMorph {};
    float lastMorph = 0.0f;
    bool initialised = false;
};

} // namespace mod8
