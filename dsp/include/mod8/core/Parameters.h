#pragma once

#include <algorithm>
#include <cmath>

namespace mod8
{

// Static description of one effect parameter.
//
// The engine works in the normalised domain [0, 1] (macro, morph and LFO
// offsets are added there), and effects convert to real units with
// fromNormalised().
struct ParamDesc
{
    const char* id = "";
    const char* name = "";
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultValue = 0.0f;
    // Skew exponent: value = min + (max - min) * norm^skew. 1 = linear.
    // Use > 1 for frequencies/times so the low end gets more resolution.
    float skew = 1.0f;
    // 0 = continuous. Otherwise number of discrete steps (choice/int).
    int numSteps = 0;
    const char* unit = "";
    // Names for choice parameters (numSteps entries), or nullptr.
    const char* const* choiceNames = nullptr;
    // Logarithmic mapping (frequencies): value = min * (max/min)^norm.
    // Requires min > 0. Overrides skew.
    bool logScale = false;

    float fromNormalised (float norm) const noexcept
    {
        norm = std::clamp (norm, 0.0f, 1.0f);
        if (numSteps > 1)
        {
            const float step = std::round (norm * (float) (numSteps - 1));
            return minValue + (maxValue - minValue) * step / (float) (numSteps - 1);
        }
        if (logScale)
            return minValue * std::pow (maxValue / minValue, norm);
        const float shaped = skew == 1.0f ? norm : std::pow (norm, skew);
        return minValue + (maxValue - minValue) * shaped;
    }

    float toNormalised (float value) const noexcept
    {
        if (maxValue == minValue)
            return 0.0f;
        if (logScale && numSteps <= 1)
            return std::clamp (std::log (std::max (value, minValue) / minValue) / std::log (maxValue / minValue), 0.0f, 1.0f);
        float norm = std::clamp ((value - minValue) / (maxValue - minValue), 0.0f, 1.0f);
        if (numSteps > 1)
            return std::round (norm * (float) (numSteps - 1)) / (float) (numSteps - 1);
        return skew == 1.0f ? norm : std::pow (norm, 1.0f / skew);
    }

    float defaultNormalised() const noexcept { return toNormalised (defaultValue); }
    bool isDiscrete() const noexcept { return numSteps > 1; }
    int toIndex (float norm) const noexcept { return (int) std::lround (fromNormalised (norm) - minValue); }
};

} // namespace mod8
