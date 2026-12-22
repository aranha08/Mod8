#pragma once

#include "mod8/core/Transport.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace mod8::fx
{

inline constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db / 20.0f); }

// Equal-power pan, unity at centre. pan in [-1, 1].
inline void panGains (float pan, float& gl, float& gr) noexcept
{
    const float a = (std::clamp (pan, -1.0f, 1.0f) + 1.0f) * (float) (kPi / 4.0);
    gl = std::cos (a) * 1.41421356f;
    gr = std::sin (a) * 1.41421356f;
}

// Deterministic xorshift RNG (seeded from song position, so renders repeat).
struct Random
{
    uint64_t state = 0x9E3779B97F4A7C15ull;

    void seed (uint64_t s) noexcept { state = s ? s * 0x9E3779B97F4A7C15ull : 0x9E3779B97F4A7C15ull; }
    uint64_t next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    }
    float uniform() noexcept { return (float) (next() >> 40) * (1.0f / 16777216.0f); } // [0, 1)
    float bipolar() noexcept { return uniform() * 2.0f - 1.0f; }
    int range (int lo, int hi) noexcept { return lo + (int) (uniform() * (float) (hi - lo + 1)); }
};

// Rhythmic rates from 1 bar down to 1/128, sorted slow -> fast.
// "bar" entries follow the host time signature.
enum class RateKind : uint8_t
{
    Straight,
    Triplet,
    Dotted
};

struct RateEntry
{
    const char* name;
    double quarters; // in 4/4; Bar entries are recomputed from the signature
    RateKind kind;
    bool isBar;
};

inline constexpr std::array<RateEntry, 21> kRates { {
    { "1 bar", 4.0, RateKind::Straight, true },
    { "1/2.", 3.0, RateKind::Dotted, false },
    { "1/2", 2.0, RateKind::Straight, false },
    { "1/4.", 1.5, RateKind::Dotted, false },
    { "1/2T", 4.0 / 3.0, RateKind::Triplet, false },
    { "1/4", 1.0, RateKind::Straight, false },
    { "1/8.", 0.75, RateKind::Dotted, false },
    { "1/4T", 2.0 / 3.0, RateKind::Triplet, false },
    { "1/8", 0.5, RateKind::Straight, false },
    { "1/16.", 0.375, RateKind::Dotted, false },
    { "1/8T", 1.0 / 3.0, RateKind::Triplet, false },
    { "1/16", 0.25, RateKind::Straight, false },
    { "1/32.", 0.1875, RateKind::Dotted, false },
    { "1/16T", 1.0 / 6.0, RateKind::Triplet, false },
    { "1/32", 0.125, RateKind::Straight, false },
    { "1/64.", 0.09375, RateKind::Dotted, false },
    { "1/32T", 1.0 / 12.0, RateKind::Triplet, false },
    { "1/64", 0.0625, RateKind::Straight, false },
    { "1/128.", 0.046875, RateKind::Dotted, false },
    { "1/64T", 1.0 / 24.0, RateKind::Triplet, false },
    { "1/128", 0.03125, RateKind::Straight, false },
} };

inline constexpr int kRateIndex1_64 = 17;
inline constexpr int kRateIndex1_128 = 20;

// Which rates a rate knob steps through.
enum class RateSet
{
    All,
    Straight,
    Triplet,
    Dotted
};
inline constexpr const char* kRateSetNames[] = { "All", "Straight", "Triplet", "Dotted" };

inline bool rateInSet (const RateEntry& e, RateSet set) noexcept
{
    switch (set)
    {
        case RateSet::All:      return true;
        case RateSet::Straight: return e.kind == RateKind::Straight;
        case RateSet::Triplet:  return e.kind == RateKind::Triplet || e.isBar; // keep a slow anchor
        case RateSet::Dotted:   return e.kind == RateKind::Dotted || e.isBar;
    }
    return true;
}

inline double rateQuarters (int index, const TransportInfo& t) noexcept
{
    const auto& e = kRates[(size_t) std::clamp (index, 0, (int) kRates.size() - 1)];
    return e.isBar ? t.quarterNotesPerBar() : e.quarters;
}

// A filtered, ordered view of kRates between two indices (inclusive).
struct RateList
{
    std::array<int, kRates.size()> idx {};
    int count = 0;

    static RateList make (RateSet set, int slowest, int fastest) noexcept
    {
        RateList l;
        const int lo = std::min (slowest, fastest), hi = std::max (slowest, fastest);
        for (int i = lo; i <= hi; ++i)
            if (rateInSet (kRates[(size_t) i], set))
                l.idx[(size_t) l.count++] = i;
        if (l.count == 0)
            l.idx[(size_t) l.count++] = lo;
        return l;
    }

    // norm 0 = slowest, 1 = fastest.
    int pick (float norm) const noexcept
    {
        const int k = (int) std::lround (std::clamp (norm, 0.0f, 1.0f) * (float) (count - 1));
        return idx[(size_t) k];
    }

    int positionOf (int rateIndex) const noexcept
    {
        for (int k = 0; k < count; ++k)
            if (idx[(size_t) k] >= rateIndex)
                return k;
        return count - 1;
    }
};

// Choice lists shared by several effects.
inline constexpr const char* kRetriggerNames[] = { "Off", "1/4", "1/2", "1 bar", "2 bars" };
inline double retriggerQuarters (int choice, const TransportInfo& t) noexcept
{
    switch (choice)
    {
        case 1: return 1.0;
        case 2: return 2.0;
        case 3: return t.quarterNotesPerBar();
        case 4: return 2.0 * t.quarterNotesPerBar();
        default: return 0.0;
    }
}

// Reports when the song passes a grid line (retrigger). Follows the host
// when it loops or jumps back: landing on a line counts as passing it.
class GridWatch
{
public:
    void reset() noexcept { started = false; }

    bool crossed (double ppq, double grid) noexcept
    {
        const double cell = std::floor (ppq / grid + 1.0e-9);
        bool hit = false;
        if (started)
        {
            const bool jumpedBack = ppq < lastPpq - 0.02;
            hit = cell > lastCell || (jumpedBack && ppq - cell * grid < 0.02);
            if (cell < lastCell && ! jumpedBack)
                return false; // tiny host rounding across a line, not a jump
        }
        started = true;
        lastCell = cell;
        lastPpq = ppq;
        return hit;
    }

private:
    bool started = false;
    double lastCell = 0.0, lastPpq = 0.0;
};

} // namespace mod8::fx
