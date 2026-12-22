#pragma once

#include "ParamKnob.h"
#include "../PluginProcessor.h"

namespace mod8::gui
{

// Reading and editing mappings (main-knob macro + LFO/envelope matrix) for
// the GUI. All edits go through Mod8Processor::modifyState (one undo step).
struct Mappings
{
    // One mapping shown in a list.
    struct Entry
    {
        enum class Kind { Macro, Matrix } kind;
        int matrixIndex = -1; // Matrix
        int source = -1;      // Matrix: 0-7 LFO, 8 envelope
        int slot = -1, param = -1;
        float amount = 0.0f;  // -1..1
        bool unipolar = false;
        TransformCurve curve;   // Macro: how the main knob's travel is shaped
        juce::String sourceName, targetName;
        juce::Colour colour;
    };

    static juce::String sourceName (int source) { return source == kEnvelopeSource ? "Envelope" : "LFO " + juce::String (source + 1); }
    static juce::Colour sourceColour (int source) { return theme::lfoColour (source); }

    // Everything mapped to parameters of `slot` (and its main knob).
    static std::vector<Entry> forSlot (const plugin::Mod8Processor& proc, int slot);

    // Rings and chips for one effect parameter.
    // Returns the mappings behind the rings, in ring order.
    static std::vector<Entry> decorate (const plugin::Mod8Processor& proc, int slot, int param, float baseNorm, ParamKnob& knob);
    static std::vector<ParamKnob::Chip> chipsFor (const plugin::Mod8Processor& proc, int slot, int param);

    // Drop handling. Returns false if nothing was changed.
    static bool dropOnParam (plugin::Mod8Processor& proc, const DragSource& src, int slot, int param);
    static bool dropOnTarget (plugin::Mod8Processor& proc, const DragSource& src, ModTarget target, int slot);

    static void setAmount (plugin::Mod8Processor& proc, const Entry& e, float amount);
    static void setUnipolar (plugin::Mod8Processor& proc, const Entry& e, bool unipolar);
    static void setCurve (plugin::Mod8Processor& proc, const Entry& e, CurveType type, float shape);
    static const char* curveName (CurveType t);
    static void remove (plugin::Mod8Processor& proc, const Entry& e);
};

} // namespace mod8::gui
