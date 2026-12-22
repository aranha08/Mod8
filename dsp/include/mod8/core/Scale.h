#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace mod8
{

// Global song key (root + scale), shared by all tuned effects.
// Per-effect keys may come later (spec, open question).
enum class ScaleType
{
    Chromatic, Major, Minor, Dorian, Phrygian, Lydian, Mixolydian,
    HarmonicMinor, PentatonicMajor, PentatonicMinor, Blues
};
inline constexpr int kNumScales = 11;
inline constexpr const char* kScaleNames[kNumScales] = { "Chromatic", "Major", "Minor", "Dorian", "Phrygian", "Lydian",
                                                         "Mixolydian", "Harmonic Minor", "Pentatonic Major",
                                                         "Pentatonic Minor", "Blues" };
inline constexpr const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

struct Scale
{
    std::array<int, 12> steps {};
    int count = 0;

    static Scale get (ScaleType t) noexcept
    {
        auto make = [] (std::initializer_list<int> s) {
            Scale sc;
            for (int v : s)
                sc.steps[(size_t) sc.count++] = v;
            return sc;
        };
        switch (t)
        {
            case ScaleType::Chromatic:       return make ({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 });
            case ScaleType::Major:           return make ({ 0, 2, 4, 5, 7, 9, 11 });
            case ScaleType::Minor:           return make ({ 0, 2, 3, 5, 7, 8, 10 });
            case ScaleType::Dorian:          return make ({ 0, 2, 3, 5, 7, 9, 10 });
            case ScaleType::Phrygian:        return make ({ 0, 1, 3, 5, 7, 8, 10 });
            case ScaleType::Lydian:          return make ({ 0, 2, 4, 6, 7, 9, 11 });
            case ScaleType::Mixolydian:      return make ({ 0, 2, 4, 5, 7, 9, 10 });
            case ScaleType::HarmonicMinor:   return make ({ 0, 2, 3, 5, 7, 8, 11 });
            case ScaleType::PentatonicMajor: return make ({ 0, 2, 4, 7, 9 });
            case ScaleType::PentatonicMinor: return make ({ 0, 3, 5, 7, 10 });
            case ScaleType::Blues:           return make ({ 0, 3, 5, 6, 7, 10 });
        }
        return make ({ 0 });
    }

    // Semitones above the root for scale degree `degree` (any integer).
    int degreeToSemitones (int degree) const noexcept
    {
        const int octave = (int) std::floor ((double) degree / count);
        const int idx = degree - octave * count;
        return octave * 12 + steps[(size_t) idx];
    }

    // Nearest note of the scale to a MIDI note, given the root (0..11).
    double snap (double midi, int root) const noexcept
    {
        const double rel = midi - root;
        const double octave = std::floor (rel / 12.0);
        double best = midi, bestDist = 1e9;
        for (int o = -1; o <= 1; ++o)
            for (int k = 0; k < count; ++k)
            {
                const double cand = root + (octave + o) * 12.0 + steps[(size_t) k];
                if (std::abs (cand - midi) < bestDist)
                {
                    bestDist = std::abs (cand - midi);
                    best = cand;
                }
            }
        return best;
    }
};

inline double midiToHz (double midi) noexcept { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }

} // namespace mod8
