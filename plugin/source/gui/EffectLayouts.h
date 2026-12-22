#pragma once

#include <juce_core/juce_core.h>

#include <map>
#include <vector>

namespace mod8::gui
{

// Which parameters each effect shows in the Edit page's "Main" section, in
// this order (round 15: first proposal, to be reviewed with the user).
// Everything else is "Advanced"; "source" is always in the slot strip.
// An effect missing here falls back to its first 6 parameters.
inline const std::vector<juce::String>* mainParamsFor (const juce::String& typeId)
{
    static const std::map<juce::String, std::vector<juce::String>> table {
        { "mod8.stutter.q", { "rateSlow", "rateFast", "position", "quantize", "mode", "gate" } },
        { "mod8.stutter.r", { "rate", "rateSet", "gate", "tail", "pan", "jitter" } },
        { "mod8.looper", { "size", "swing", "reverse", "pitchStep", "amp", "retrig" } },
        { "mod8.tapestop", { "mode", "time", "interval", "downCurve", "upCurve" } },
        { "mod8.granulizer", { "mode", "amount", "size", "distance", "pitch", "spray" } },
        { "mod8.transientlooper", { "sensitivity", "hold", "speed", "pitch", "decay" } },
        { "mod8.slicearranger", { "type", "pattern", "length", "fillA", "fillB", "decay" } },
        { "mod8.filter", { "type", "cutoff", "reso", "drive" } },
        { "mod8.comb", { "tune", "freq", "note", "feedback", "drive", "damping" } },
        { "mod8.vowel", { "vowelA", "vowelB", "morph", "reso", "shift" } },
        { "mod8.filterpattern", { "pattern", "length", "speed", "speedMode", "range", "reso" } },
        { "mod8.spectral", { "delayMode", "freq", "relation", "reso", "bands", "feedback" } },
        { "mod8.tonaldelay", { "noteL", "noteR", "unit", "feedback", "damping", "hold" } },
        { "mod8.ringmod", { "wave", "tune", "freq", "note", "chord", "shape" } },
        { "mod8.delay.pattern", { "timeMode", "timeSync", "pattern", "amount", "decay", "feedback" } },
        { "mod8.delay.dub", { "timeL", "feedback", "gate", "pitch", "filter", "cutoff" } },
        { "mod8.delay.reverse", { "timeMode", "timeL", "link", "fade", "feedback" } },
        { "mod8.distortion", { "curve", "drive", "bias", "filter", "cutoff", "output" } },
        { "mod8.flanger", { "mode", "delay", "depth", "rateSync", "feedback", "tone" } },
        { "mod8.phaser", { "stages", "center", "depth", "rateSync", "feedback", "stereo" } },
        { "mod8.chorus", { "mode", "voices", "delay", "depth", "spread", "feedback" } },
        { "mod8.reverb", { "mode", "size", "decay", "predelay", "damping", "freeze" } },
        { "mod8.rhythm.volume", { "pattern", "step", "switch", "smooth", "swing", "depth" } },
        { "mod8.rhythm.filter", { "pattern", "step", "depth", "hpMax", "lpMin", "reso" } },
        { "mod8.rhythm.time", { "pattern", "step", "switch", "smooth", "swing" } },
    };
    const auto it = table.find (typeId);
    return it == table.end() ? nullptr : &it->second;
}

} // namespace mod8::gui
