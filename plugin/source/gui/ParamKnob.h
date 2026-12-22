#pragma once

#include "Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <vector>

namespace mod8::gui
{

// What a drag from a ✥ handle carries: "lfo:<0-7>", "lfo:8" (envelope) or
// "macro:<slot>" (that slot's main knob).
struct DragSource
{
    enum class Kind { None, Lfo, Macro };
    Kind kind = Kind::None;
    int index = -1; // LFO/source index, or slot

    static DragSource parse (const juce::var& description);
    static juce::String lfo (int source) { return "lfo:" + juce::String (source); }
    static juce::String macro (int slot) { return "macro:" + juce::String (slot); }
};

// A knob with name, value text, mapping rings, source chips and a live-value
// marker. Accepts ✥ drops. Used on every page.
class ParamKnob final : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    struct Ring
    {
        float from, to;      // normalised
        juce::Colour colour;
        float handle = -1.0f; // where the drag handle sits (base + depth); < 0 = at `to`
    };
    struct Chip
    {
        juce::String text;
        juce::Colour colour;
    };

    ParamKnob();
    ~ParamKnob() override;

    // Host parameter (undo works through the parameter's gestures).
    void attach (juce::AudioProcessorValueTreeState& state, const juce::String& paramId);
    void detach();

    void setLabel (const juce::String& text) { label = text; repaint(); }
    void setArcColour (juce::Colour c);
    void setBipolar (bool b);
    void setShowText (bool name, bool value) { showName = name; showValue = value; resized(); }
    void setRings (std::vector<Ring> r);
    const std::vector<Ring>& getRings() const { return rings; }
    void setChips (std::vector<Chip> c);
    void setLiveValue (float norm); // < 0 hides the marker
    void setMaxKnobSize (int px) { maxKnob = px; resized(); }
    // Replaces "double-click resets the value" with another action.
    void setDoubleClickAction (std::function<void()> action);

    std::function<bool (const DragSource&)> acceptsDrop;
    std::function<void (const DragSource&)> onDrop;
    std::function<void()> onRightClick;
    // Dragging a ring's end handle (Bitwig/Serum style): ring index, and the
    // normalised position the handle was dragged to.
    std::function<void (int)> onRingDragStart, onRingDragEnd;
    std::function<void (int, float)> onRingDrag;

    // A slider that lets clicks on ring handles through to the ParamKnob.
    struct KnobSlider final : juce::Slider
    {
        std::function<bool (juce::Point<int>)> blocked;
        bool hitTest (int x, int y) override { return ! (blocked && blocked ({ x, y })) && juce::Slider::hitTest (x, y); }
    };
    KnobSlider slider;

    // juce::DragAndDropTarget
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    std::function<void()> doubleClickAction;
    juce::Rectangle<float> knobArea() const { return slider.getBounds().toFloat(); }
    juce::Point<float> ringHandle (int ring) const;
    int ringAt (juce::Point<float> p) const;
    float normAt (juce::Point<float> p) const;
    int draggingRing = -1;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String label;
    bool showName = true, showValue = true, dropHover = false;
    std::vector<Ring> rings;
    std::vector<Chip> chips;
    float live = -1.0f;
    int maxKnob = 10000;
};

// A ✥ handle: drag it onto a ParamKnob to create a mapping.
class DragHandle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragHandle (juce::String description, juce::Colour colour);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    juce::String description;
    juce::Colour colour;
};

} // namespace mod8::gui
