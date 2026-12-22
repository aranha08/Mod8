#pragma once

#include "ParamKnob.h"

#include "mod8/core/Parameters.h"

namespace mod8::gui
{

// A dropdown for choice parameters (round 15). Like ParamKnob it accepts
// ✥ drops, shows the source chips and has the right-click menu.
class ParamChoice final : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    ParamChoice();
    ~ParamChoice() override;

    void attach (juce::RangedAudioParameter& param, const ParamDesc& desc);
    void setLabel (const juce::String& text) { label = text; repaint(); }
    void setChips (std::vector<ParamKnob::Chip> c);

    std::function<bool (const DragSource&)> acceptsDrop;
    std::function<void (const DragSource&)> onDrop;
    std::function<void()> onRightClick;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { hover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { hover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::ComboBox combo;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    const ParamDesc* desc = nullptr;
    juce::String label;
    std::vector<ParamKnob::Chip> chips;
    bool hover = false;
};

} // namespace mod8::gui
