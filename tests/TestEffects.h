#pragma once

// Tiny effects used only by the tests.

#include "mod8/core/Effect.h"

#include <array>
#include <vector>

namespace mod8test
{

// Multiplies by a gain in [-1, 1] (norm 0 -> -1, 0.5 -> 0, 1 -> +1).
class GainEffect : public mod8::Effect
{
public:
    explicit GainEffect (float defaultGain = 1.0f, int latency = 0)
        : fixedLatency (latency)
    {
        desc[0] = { "gain", "Gain", -1.0f, 1.0f, defaultGain };
    }

    const char* typeId() const noexcept override { return "test.gain"; }
    const char* displayName() const noexcept override { return "Test Gain"; }
    std::span<const mod8::ParamDesc> params() const noexcept override { return { desc.data(), desc.size() }; }

    void prepare (const mod8::PrepareInfo& info) override
    {
        latency = info.quality == mod8::QualityMode::Quality ? std::min (fixedLatency, info.qualityLatencyBudget) : 0;
        line.assign (4096, 0.0f);
        line2.assign (4096, 0.0f);
    }
    void reset() noexcept override
    {
        std::fill (line.begin(), line.end(), 0.0f);
        std::fill (line2.begin(), line2.end(), 0.0f);
        activations = 0;
    }
    void process (const mod8::StereoBlock& io, const float* p, const mod8::ProcessContext&) noexcept override
    {
        const float g = desc[0].fromNormalised (p[0]);
        for (int i = 0; i < io.numSamples; ++i)
        {
            float l = io.ch[0][i], r = io.ch[1][i];
            if (latency > 0)
            {
                line[(size_t) (w & 4095)] = l;
                line2[(size_t) (w & 4095)] = r;
                l = line[(size_t) ((w - latency) & 4095)];
                r = line2[(size_t) ((w - latency) & 4095)];
                ++w;
            }
            io.ch[0][i] = l * g;
            io.ch[1][i] = r * g;
        }
    }
    void onActivate (const mod8::ProcessContext&) noexcept override { ++activations; }
    int latencySamples() const noexcept override { return latency; }

    int activations = 0;

private:
    std::array<mod8::ParamDesc, 1> desc;
    int fixedLatency = 0, latency = 0;
    std::vector<float> line, line2;
    long long w = 0;
};

// 100 ms feedback echo, fully wet, with a 3 s declared tail.
class EchoEffect : public mod8::Effect
{
public:
    EchoEffect() { desc[0] = { "fb", "Feedback", 0.0f, 0.9f, 0.5f }; }

    const char* typeId() const noexcept override { return "test.echo"; }
    const char* displayName() const noexcept override { return "Test Echo"; }
    std::span<const mod8::ParamDesc> params() const noexcept override { return { desc.data(), desc.size() }; }

    void prepare (const mod8::PrepareInfo& info) override
    {
        delay = (int) (info.sampleRate * 0.1);
        buf.assign ((size_t) delay, 0.0f);
    }
    void reset() noexcept override
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        pos = 0;
    }
    void process (const mod8::StereoBlock& io, const float* p, const mod8::ProcessContext&) noexcept override
    {
        const float fb = desc[0].fromNormalised (p[0]);
        for (int i = 0; i < io.numSamples; ++i)
        {
            const float in = 0.5f * (io.ch[0][i] + io.ch[1][i]);
            const float out = buf[(size_t) pos];
            buf[(size_t) pos] = in + out * fb;
            pos = (pos + 1) % delay;
            io.ch[0][i] = io.ch[1][i] = out;
        }
    }
    double tailSeconds() const noexcept override { return 3.0; }
    double silenceWindowSeconds() const noexcept override { return 0.15; }

private:
    std::array<mod8::ParamDesc, 1> desc;
    std::vector<float> buf;
    int delay = 1, pos = 0;
};

} // namespace mod8test
