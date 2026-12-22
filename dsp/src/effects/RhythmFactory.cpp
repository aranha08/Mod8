// Factory content for the three rhythm effects (36 patterns each).

#include "mod8/effects/RhythmEffects.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace mod8::fx
{

namespace
{
void setName (RhythmPattern& p, const char* name) { std::snprintf (p.name, sizeof (p.name), "%s", name); }

// Gate from a string: '1' = on, '0' = off, digits 2-9 = level n/9, '-' = 0.5.
RhythmPattern gate (const char* name, std::string_view steps, float offLevel = 0.0f)
{
    RhythmPattern p;
    setName (p, name);
    p.numSteps = (int) std::min<size_t> (steps.size(), RhythmPattern::kMaxSteps);
    for (int i = 0; i < p.numSteps; ++i)
    {
        const char c = steps[(size_t) i];
        float v = offLevel;
        if (c == '1') v = 1.0f;
        else if (c == '-') v = 0.5f;
        else if (c >= '2' && c <= '9') v = (float) (c - '0') / 9.0f;
        p.values[(size_t) i] = v;
    }
    return p;
}

template <typename F>
RhythmPattern shape (const char* name, int steps, F&& f)
{
    RhythmPattern p;
    setName (p, name);
    p.numSteps = steps;
    for (int i = 0; i < steps; ++i)
        p.values[(size_t) i] = std::clamp (f (i), 0.0f, 1.0f);
    return p;
}

// Fixed pseudo-random sequence (same every time).
float hash01 (int i, int seed)
{
    uint32_t x = (uint32_t) (i * 2654435761u) ^ (uint32_t) (seed * 40503u + 0x9E37u);
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    return (float) (x & 0xFFFF) / 65535.0f;
}

std::array<RhythmPattern, 36> volumePatterns()
{
    return { {
        gate ("Thru", "1111111111111111"),
        gate ("16ths", "1010101010101010"),
        gate ("8ths", "1100110011001100"),
        gate ("Quarters", "1110111011101110"),
        gate ("Offbeat", "0011001100110011"),
        gate ("Trance A", "1011011010110110"),
        gate ("Trance B", "1101101101101010"),
        gate ("3-3-2", "1001001010010010"),
        gate ("Dotted", "1101101101101101"),
        shape ("Sidechain", 16, [] (int i) { return (float) (i % 4) / 3.0f; }),
        shape ("Pump", 16, [] (int i) { const float v[] = { 0.0f, 0.6f, 0.9f, 1.0f }; return v[i % 4]; }),
        shape ("Ramp Up", 16, [] (int i) { return (float) i / 15.0f; }),
        shape ("Ramp Down", 16, [] (int i) { return 1.0f - (float) i / 15.0f; }),
        gate ("Half Bar", "1111111100000000"),
        gate ("Stabs", "1000100010001000"),
        gate ("Skip", "1111001111001010"),
        gate ("Gallop", "1011101110111011"),
        gate ("Rev Gallop", "1101110111011101"),
        gate ("Syncopate", "1001001000100100"),
        gate ("Clave 3-2", "1001001000101000"),
        gate ("Rumba", "1001000100101000"),
        gate ("Pulse 8", "10101101"),
        gate ("Triplet 12", "100100100100"),
        shape ("Swell 32", 32, [] (int i) { return (float) i / 31.0f; }),
        shape ("Fade 32", 32, [] (int i) { return 1.0f - (float) i / 31.0f; }),
        gate ("Accents", "1555155515551555"),
        gate ("Soft Gate", "1313131313131313"),
        gate ("Roll End", "1111111111111010"),
        gate ("Breakdown 32", "11111111111111111100110011001010"),
        shape ("Random A", 16, [] (int i) { return hash01 (i, 1) > 0.45f ? 1.0f : 0.0f; }),
        shape ("Random B", 16, [] (int i) { return hash01 (i, 2) > 0.35f ? 1.0f : 0.0f; }),
        shape ("Random Levels", 16, [] (int i) { return 0.2f + 0.8f * hash01 (i, 3); }),
        gate ("Duck 8ths", "2611261126112611"),
        gate ("Long Short", "111010"),
        gate ("Four", "1011"),
        gate ("First Beat", "1100000000000000"),
    } };
}

std::array<RhythmPattern, 36> filterPatterns()
{
    return { {
        gate ("Open", "1111111111111111"),
        gate ("16th Chop", "1010101010101010", 0.2f),
        gate ("8th Chop", "1100110011001100", 0.2f),
        gate ("Offbeat Open", "0011001100110011", 0.15f),
        shape ("Sweep Up", 16, [] (int i) { return (float) i / 15.0f; }),
        shape ("Sweep Down", 16, [] (int i) { return 1.0f - (float) i / 15.0f; }),
        shape ("Beat Sweeps", 16, [] (int i) { return (float) (i % 4) / 3.0f; }),
        shape ("Beat Closes", 16, [] (int i) { return 1.0f - (float) (i % 4) / 3.0f; }),
        shape ("Rise 32", 32, [] (int i) { return (float) i / 31.0f; }),
        shape ("Fall 32", 32, [] (int i) { return 1.0f - (float) i / 31.0f; }),
        shape ("Wobble 8th", 16, [] (int i) { return 0.5f + 0.5f * std::cos (3.14159265f * (float) i); }),
        shape ("Wobble Beat", 16, [] (int i) { return 0.5f + 0.5f * std::cos (2.0f * 3.14159265f * (float) i / 4.0f); }),
        shape ("Wobble Bar", 16, [] (int i) { return 0.5f + 0.5f * std::cos (2.0f * 3.14159265f * (float) i / 16.0f); }),
        shape ("Triangle", 16, [] (int i) { return 1.0f - std::abs ((float) i - 8.0f) / 8.0f; }),
        gate ("Trance A", "1011011010110110", 0.25f),
        gate ("3-3-2", "1001001010010010", 0.2f),
        gate ("Stabs", "1000100010001000", 0.1f),
        gate ("Accents", "1444144414441444"),
        gate ("Steps Up", "2233445566778899"),
        gate ("Steps Down", "9988776655443322"),
        gate ("Zigzag", "2828282846464646"),
        gate ("Half Open", "1111111133333333"),
        gate ("Closed Half", "3333333311111111"),
        gate ("Gallop", "1011101110111011", 0.25f),
        gate ("Clave 3-2", "1001001000101000", 0.2f),
        shape ("Random A", 16, [] (int i) { return hash01 (i, 11); }),
        shape ("Random B", 16, [] (int i) { return hash01 (i, 12) > 0.5f ? 0.9f : 0.2f; }),
        shape ("Random Slow", 32, [] (int i) { return hash01 (i / 4, 13); }),
        gate ("Pulse 8", "19191199", 0.0f),
        gate ("Triplet 12", "922922922922"),
        gate ("Four", "1393"),
        gate ("Long Short", "933393"),
        gate ("Roll End", "1111111111112468"),
        gate ("Breakdown 32", "33333333333333332468246824682468"),
        shape ("Pump", 16, [] (int i) { const float v[] = { 0.1f, 0.5f, 0.8f, 1.0f }; return v[i % 4]; }),
        gate ("Closed", "2222222222222222"),
    } };
}

// Time patterns: value = how many steps to look back (0 = no change).
RhythmPattern lookback (const char* name, std::initializer_list<int> steps)
{
    RhythmPattern p;
    setName (p, name);
    p.numSteps = (int) steps.size();
    int i = 0;
    for (int v : steps)
        p.values[(size_t) i++] = (float) v;
    return p;
}

template <typename F>
RhythmPattern lookbackFn (const char* name, int steps, F&& f)
{
    RhythmPattern p;
    setName (p, name);
    p.numSteps = steps;
    for (int i = 0; i < steps; ++i)
        p.values[(size_t) i] = (float) f (i);
    return p;
}

std::array<RhythmPattern, 36> timePatterns()
{
    return { {
        lookback ("Thru", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }),
        lookbackFn ("Repeat Beat Start", 16, [] (int i) { return i % 4; }),
        lookbackFn ("Repeat 8th Start", 16, [] (int i) { return i % 2; }),
        lookbackFn ("Half Speed", 16, [] (int i) { return (i + 1) / 2; }),
        lookbackFn ("Backwards Beats", 16, [] (int i) { return 2 * (i % 4); }),
        lookbackFn ("Double Beat", 16, [] (int i) { return (i / 4) % 2 == 1 ? 4 : 0; }),
        lookbackFn ("Repeat Half Bar", 16, [] (int i) { return i >= 8 ? 8 : 0; }),
        lookbackFn ("Roll Last Beat", 16, [] (int i) { return i >= 12 ? i - 12 : 0; }),
        lookbackFn ("Stutter Last 8th", 16, [] (int i) { return i >= 12 ? (i % 2) : 0; }),
        lookback ("Skip Back", { 0, 0, 0, 0, 0, 0, 2, 2, 0, 0, 0, 0, 0, 0, 2, 2 }),
        lookbackFn ("Delay 8th", 16, [] (int) { return 2; }),
        lookbackFn ("Delay Beat", 16, [] (int) { return 4; }),
        lookback ("Shuffle A", { 0, 0, 2, 2, 0, 0, 4, 4, 0, 0, 2, 2, 0, 1, 2, 3 }),
        lookback ("Shuffle B", { 0, 1, 0, 1, 4, 4, 4, 4, 0, 1, 2, 3, 8, 8, 8, 8 }),
        lookback ("Echo Kick", { 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0 }),
        lookbackFn ("Third Speed", 16, [] (int i) { return i - i / 3; }),
        lookbackFn ("Bar Repeat 32", 32, [] (int i) { return i >= 16 ? 16 : 0; }),
        lookbackFn ("Roll 2 Beats 32", 32, [] (int i) { return i >= 24 ? (i % 4) : 0; }),
        lookbackFn ("Build Roll 32", 32, [] (int i) { return i < 16 ? 0 : (i < 24 ? i % 4 : i % 2); }),
        lookbackFn ("Backwards Bar", 16, [] (int i) { return 2 * i > 32 ? 32 : 2 * i; }),
        lookback ("Swap Halves", { 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 4, 4, 12, 12, 12, 12 }),
        lookbackFn ("Hold 3", 12, [] (int i) { return i % 3; }),
        lookbackFn ("Hold 8th 8", 8, [] (int i) { return i % 2; }),
        lookbackFn ("Four Hold", 4, [] (int i) { return i; }),
        lookback ("Glitch A", { 0, 1, 2, 0, 0, 0, 1, 1, 0, 0, 0, 3, 0, 2, 0, 1 }),
        lookback ("Glitch B", { 0, 0, 1, 0, 2, 2, 0, 0, 0, 1, 0, 1, 4, 5, 6, 7 }),
        lookbackFn ("Random A", 16, [] (int i) { const int c[] = { 0, 0, 1, 2, 4 }; return c[(int) (hash01 (i, 21) * 4.99f)]; }),
        lookbackFn ("Random B", 16, [] (int i) { const int c[] = { 0, 1, 2, 3, 8 }; return c[(int) (hash01 (i, 22) * 4.99f)]; }),
        lookback ("Triplet Feel", { 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 2 }),
        lookback ("Late Snare", { 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0 }),
        lookback ("Early Repeat", { 0, 1, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0 }),
        lookbackFn ("Slow Down 32", 32, [] (int i) { return i < 8 ? 0 : (i - 8) / 2; }),
        lookback ("Beat Juggle", { 0, 0, 0, 0, 4, 4, 4, 4, 8, 8, 8, 8, 4, 4, 4, 4 }),
        lookback ("Tape Loop", { 0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 8, 8, 8, 8, 8, 8 }),
        lookback ("Fill", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3 }),
        lookback ("Repeat Last 16th", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1 }),
    } };
}
} // namespace

std::unique_ptr<RhythmBank> makeFactoryBank (RhythmType type)
{
    auto bank = std::make_unique<RhythmBank>();
    switch (type)
    {
        case RhythmType::Volume: bank->patterns = volumePatterns(); break;
        case RhythmType::Filter: bank->patterns = filterPatterns(); break;
        case RhythmType::Time:   bank->patterns = timePatterns(); break;
    }
    for (int i = 0; i < RhythmBank::kNumPatterns; ++i)
        bank->order[(size_t) i] = (uint8_t) i;
    bank->orderLength = RhythmBank::kNumPatterns;
    return bank;
}

} // namespace mod8::fx
