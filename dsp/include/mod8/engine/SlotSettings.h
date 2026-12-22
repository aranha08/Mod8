#pragma once

#include "mod8/core/Constants.h"
#include "mod8/core/NoteValue.h"
#include "mod8/core/TransformCurve.h"

#include <array>

namespace mod8
{

enum class TailMode
{
    Cut,     // knob to 0: effect fades out within a few ms
    RingOut  // knob to 0: input to the effect stops, tails play out
};

// Per-slot user settings, read by the audio thread each block.
struct SlotSettings
{
    float mix = 1.0f;                  // simple linear dry/wet, 0..1
    NoteValue keySync;                 // Off = immediate
    float activationThreshold = 0.0f;  // only for effects that use it
    TailMode tailMode = TailMode::Cut;
    bool bypass = false;               // the lamp next to the knob

    // Type id of the effect the values below belong to (nullptr: not
    // checked, "": none). A new effect starts, and a running one follows the
    // values, only while they are its own (round 21).
    const char* effectId = nullptr;

    // Normalised base values of the loaded effect's parameters.
    std::array<float, kMaxParamsPerEffect> paramBase {};
    // How the main knob drives each parameter.
    std::array<MacroAssignment, kMaxParamsPerEffect> macro {};
};

} // namespace mod8
