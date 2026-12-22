#pragma once

#include <algorithm>
#include <cmath>

namespace mod8
{

// Linear ramp towards a target over a fixed time. Used for parameters,
// gains and crossfades. Reaches the target exactly (no asymptotic tail).
class LinearSmoother
{
public:
    void prepare (double sampleRate, double rampSeconds) noexcept
    {
        rampLength = std::max (1, (int) std::lround (sampleRate * rampSeconds));
        stepsLeft = 0;
    }

    void setRampLengthSamples (int samples) noexcept { rampLength = std::max (1, samples); }

    void setCurrentAndTarget (float v) noexcept
    {
        current = target = v;
        stepsLeft = 0;
    }

    void setTarget (float v) noexcept
    {
        if (v == target)
            return;
        target = v;
        stepsLeft = rampLength;
        step = (target - current) / (float) stepsLeft;
    }

    float next() noexcept
    {
        if (stepsLeft > 0)
        {
            current += step;
            if (--stepsLeft == 0)
                current = target;
        }
        return current;
    }

    // Advance n samples at once (control-rate use).
    float skip (int n) noexcept
    {
        if (stepsLeft <= 0)
            return current;
        if (n >= stepsLeft)
        {
            current = target;
            stepsLeft = 0;
        }
        else
        {
            current += step * (float) n;
            stepsLeft -= n;
        }
        return current;
    }

    bool isSmoothing() const noexcept { return stepsLeft > 0; }
    float getCurrent() const noexcept { return current; }
    float getTarget() const noexcept { return target; }

private:
    float current = 0.0f, target = 0.0f, step = 0.0f;
    int rampLength = 1, stepsLeft = 0;
};

// One-pole lowpass smoother (64-bit state), for values that must never jump
// even when the target changes continuously (e.g. delay times).
class OnePoleSmoother
{
public:
    void prepare (double sampleRate, double timeConstantSeconds) noexcept
    {
        coef = timeConstantSeconds <= 0.0 ? 0.0 : std::exp (-1.0 / (sampleRate * timeConstantSeconds));
    }

    void reset (double v) noexcept { state = v; }
    double process (double target) noexcept { return state = target + coef * (state - target); }
    double getCurrent() const noexcept { return state; }

private:
    double coef = 0.0, state = 0.0;
};

} // namespace mod8
