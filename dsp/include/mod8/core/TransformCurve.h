#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace mod8
{

// Shapes how a main knob (macro) movement maps onto a parameter.
// Input and output are both in [0, 1].
enum class CurveType
{
    Linear,
    Exponential,  // slow start, fast end. shape = strength
    Logarithmic,  // fast start, slow end. shape = strength
    SCurve,       // slow at both ends. shape = steepness
    Steps,        // shape maps to 2..16 steps
    DelayedStart, // stays 0 until the knob passes `shape`
    EarlyFinish,  // reaches 1 when the knob reaches `shape`
    Custom        // piecewise-linear user points
};

struct CurvePoint
{
    float x = 0.0f, y = 0.0f;
};

struct TransformCurve
{
    static constexpr int kMaxPoints = 16;

    CurveType type = CurveType::Linear;
    float shape = 0.5f; // meaning depends on type, always 0..1
    int numPoints = 0;
    std::array<CurvePoint, kMaxPoints> points {};

    static int stepsForShape (float shape) noexcept
    {
        return 2 + (int) std::lround (std::clamp (shape, 0.0f, 1.0f) * 14.0f);
    }

    float apply (float x) const noexcept
    {
        x = std::clamp (x, 0.0f, 1.0f);
        const float s = std::clamp (shape, 0.0f, 1.0f);

        switch (type)
        {
            case CurveType::Linear:
                return x;

            case CurveType::Exponential:
            {
                const float k = 0.5f + s * 9.5f;
                return (std::exp (k * x) - 1.0f) / (std::exp (k) - 1.0f);
            }

            case CurveType::Logarithmic:
            {
                const float k = 0.5f + s * 9.5f;
                return std::log1p (x * (std::exp (k) - 1.0f)) / k;
            }

            case CurveType::SCurve:
            {
                // Blend between linear and a steep sigmoid normalised to 0..1.
                const float k = 1.0f + s * 11.0f;
                const float lo = std::tanh (-k * 0.5f), hi = std::tanh (k * 0.5f);
                return (std::tanh (k * (x - 0.5f)) - lo) / (hi - lo);
            }

            case CurveType::Steps:
            {
                const int n = stepsForShape (s);
                const float idx = std::min (std::floor (x * (float) n), (float) (n - 1));
                return idx / (float) (n - 1);
            }

            case CurveType::DelayedStart:
                if (s >= 1.0f)
                    return x >= 1.0f ? 1.0f : 0.0f;
                return x <= s ? 0.0f : (x - s) / (1.0f - s);

            case CurveType::EarlyFinish:
                if (s <= 0.0f)
                    return x > 0.0f ? 1.0f : 0.0f;
                return std::min (x / s, 1.0f);

            case CurveType::Custom:
                return applyCustom (x);
        }
        return x;
    }

private:
    float applyCustom (float x) const noexcept
    {
        if (numPoints <= 0)
            return x;
        if (x <= points[0].x)
            return points[0].y;
        for (int i = 1; i < numPoints; ++i)
        {
            const auto& a = points[(size_t) i - 1];
            const auto& b = points[(size_t) i];
            if (x <= b.x)
            {
                const float w = b.x > a.x ? (x - a.x) / (b.x - a.x) : 1.0f;
                return a.y + (b.y - a.y) * w;
            }
        }
        return points[(size_t) numPoints - 1].y;
    }
};

// One macro assignment: how a slot's main knob drives one parameter.
// amount in [-1, 1]: 0 = no influence, +1 = knob sweeps the parameter from
// its base value up by the full range, -1 = down by the full range.
struct MacroAssignment
{
    float amount = 0.0f;
    TransformCurve curve;

    bool isActive() const noexcept { return amount != 0.0f; }
    float offset (float knob) const noexcept { return amount * curve.apply (knob); }
};

} // namespace mod8
