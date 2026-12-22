#pragma once

#include "mod8/core/AudioBlock.h"
#include "mod8/core/Constants.h"
#include "mod8/core/HistoryBuffer.h"
#include "mod8/core/Parameters.h"
#include "mod8/core/Transport.h"

#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <span>

namespace mod8
{

// Everything an effect may look at while processing one control block.
struct ProcessContext
{
    TransportInfo transport;        // at the start of this control block
    const HistoryBuffer* history = nullptr;
    QualityMode quality = QualityMode::Live;
    double sampleRate = 48000.0;
    int64_t blockStartIndex = 0;    // absolute history index of sample 0
    float knob = 0.0f;              // the slot's main knob after morph, 0..1
};

struct PrepareInfo
{
    double sampleRate = 48000.0;
    int maxBlockSize = kMaxBlockSize;
    QualityMode quality = QualityMode::Live;
    // Latency the effect may use in Quality mode (the slot pads the rest).
    int qualityLatencyBudget = 0;
};

// Base class of every Mod8 effect.
//
// Threading: constructed and prepare()d on the message thread, then handed
// to the audio thread. process() must not allocate, lock or do I/O.
//
// process() gets the slot's input and must replace it with the fully WET
// signal; the slot does the dry/wet mix, latency alignment and fades.
class Effect
{
public:
    virtual ~Effect() = default;

    virtual const char* typeId() const noexcept = 0;
    virtual const char* displayName() const noexcept = 0;
    virtual std::span<const ParamDesc> params() const noexcept = 0;

    virtual void prepare (const PrepareInfo& info) = 0;
    virtual void reset() noexcept = 0;

    // `params` holds params().size() normalised values (base + macro + mods),
    // already smoothed at control rate. Real units via ParamDesc::fromNormalised.
    virtual void process (const StereoBlock& io, const float* params, const ProcessContext& ctx) noexcept = 0;

    // Called (possibly Key-Synced) when the slot switches the effect on/off.
    virtual void onActivate (const ProcessContext&) noexcept {}
    virtual void onDeactivate() noexcept {}

    // Fixed internal latency in samples for the prepared mode. Must not
    // exceed PrepareInfo::qualityLatencyBudget in Quality mode, and must be
    // 0 in Live mode.
    virtual int latencySamples() const noexcept { return 0; }

    // Longest tail after input stops (delays/reverbs). Used for ring-out.
    virtual double tailSeconds() const noexcept { return 0.0; }

    // How long the output may be silent while a tail is still coming (e.g.
    // the gap between echoes). Ring-out only ends after this much silence.
    virtual double silenceWindowSeconds() const noexcept { return 0.05; }

    // Effects for which "slightly on" is meaningless (loopers, freezes) use
    // the slot's activation threshold.
    virtual bool usesActivationThreshold() const noexcept { return false; }

    // Effects that read the history buffer instead of their input set this.
    // When the buffer does not yet hold enough audio they should pass the
    // input through (spec: pass the dry signal).
    virtual bool readsHistory() const noexcept { return false; }

    // Suggested macro (main knob) amount per parameter when the effect is
    // loaded into a slot, -1..1. The user can change every mapping.
    virtual float defaultMacroAmount (size_t /*paramIndex*/) const noexcept { return 0.0f; }

    // GUI: parameters shown in the Edit page's collapsible "Advanced"
    // section (the rest are "Main"). Default: everything after the first 6.
    virtual bool isAdvancedParam (size_t paramIndex) const noexcept { return paramIndex >= 6; }

    // Text for a parameter value (for the GUI and host). Writes into `buf`.
    virtual void valueText (size_t paramIndex, float norm, char* buf, size_t bufSize) const noexcept;
};

inline void Effect::valueText (size_t paramIndex, float norm, char* buf, size_t bufSize) const noexcept
{
    const auto ps = params();
    if (paramIndex >= ps.size() || bufSize == 0)
        return;
    const auto& d = ps[paramIndex];
    if (d.choiceNames != nullptr && d.isDiscrete())
        std::snprintf (buf, bufSize, "%s", d.choiceNames[d.toIndex (norm)]);
    else if (d.unit[0] == '\0' && d.minValue == 0.0f && d.maxValue == 1.0f)
        std::snprintf (buf, bufSize, "%d%%", (int) std::lround (d.fromNormalised (norm) * 100.0f));
    else
    {
        // Three digits, never "4.08e+03": "4.08 kHz", "1500 ms".
        const double v = d.fromNormalised (norm);
        const bool large = std::abs (v) >= 999.5;
        const char* gap = d.unit[0] == '\0' ? "" : " ";
        if (large && std::strcmp (d.unit, "Hz") == 0)
            std::snprintf (buf, bufSize, "%.3g kHz", v * 0.001);
        else
            std::snprintf (buf, bufSize, large ? "%.0f%s%s" : "%.3g%s%s", v, gap, d.unit);
    }
}

} // namespace mod8
