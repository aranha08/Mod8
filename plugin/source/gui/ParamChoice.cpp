#include "ParamChoice.h"

namespace mod8::gui
{

using namespace juce;

ParamChoice::ParamChoice()
{
    combo.addMouseListener (this, false);
    addAndMakeVisible (combo);
}

ParamChoice::~ParamChoice() { combo.removeMouseListener (this); }

void ParamChoice::attach (RangedAudioParameter& param, const ParamDesc& d)
{
    desc = &d;
    combo.clear (dontSendNotification);
    for (int i = 0; i < d.numSteps; ++i)
        combo.addItem (d.choiceNames != nullptr ? String (d.choiceNames[i]) : String (d.minValue + (float) i), i + 1);
    attachment = std::make_unique<ParameterAttachment> (
        param, [this] (float value) { combo.setSelectedId (roundToInt (value - desc->minValue) + 1, dontSendNotification); }, nullptr);
    combo.onChange = [this] {
        if (attachment != nullptr && combo.getSelectedId() > 0)
            attachment->setValueAsCompleteGesture (desc->minValue + (float) (combo.getSelectedId() - 1));
    };
    attachment->sendInitialUpdate();
}

void ParamChoice::setChips (std::vector<ParamKnob::Chip> c)
{
    chips = std::move (c);
    repaint();
}

bool ParamChoice::isInterestedInDragSource (const SourceDetails& d)
{
    const auto src = DragSource::parse (d.description);
    return src.kind != DragSource::Kind::None && (! acceptsDrop || acceptsDrop (src));
}

void ParamChoice::itemDropped (const SourceDetails& d)
{
    hover = false;
    repaint();
    if (onDrop)
        onDrop (DragSource::parse (d.description));
}

void ParamChoice::paint (Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (theme::text);
    g.setFont (theme::font (12.0f, true));
    g.drawFittedText (label, r.removeFromTop (18), Justification::centred, 1);
    r.removeFromTop (combo.getHeight() + 4);
    for (const auto& c : chips)
    {
        const auto row = r.removeFromTop (19).toFloat();
        const float w = std::min (row.getWidth(), (float) GlyphArrangement::getStringWidthInt (Font (theme::font (10.0f)), c.text) + 14.0f);
        const auto chip = row.withSizeKeepingCentre (w, 16.0f);
        g.setColour (theme::well);
        g.fillRoundedRectangle (chip, 8.0f);
        g.setColour (c.colour);
        g.drawRoundedRectangle (chip, 8.0f, 1.0f);
        g.setFont (theme::font (10.0f));
        g.drawText (c.text, chip, Justification::centred);
    }
    if (hover)
    {
        g.setColour (theme::accent);
        g.drawRoundedRectangle (combo.getBounds().toFloat().expanded (2.0f), 6.0f, 2.0f);
    }
}

void ParamChoice::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (20);
    combo.setBounds (r.removeFromTop (26).reduced (4, 0));
}

void ParamChoice::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu() && onRightClick)
        onRightClick();
}

} // namespace mod8::gui
