#include "ParamKnob.h"

#include "Mod8LookAndFeel.h"

namespace mod8::gui
{

using namespace juce;

DragSource DragSource::parse (const var& description)
{
    DragSource d;
    const auto s = description.toString();
    if (s.startsWith ("lfo:"))
    {
        d.kind = Kind::Lfo;
        d.index = s.fromFirstOccurrenceOf (":", false, false).getIntValue();
    }
    else if (s.startsWith ("macro:"))
    {
        d.kind = Kind::Macro;
        d.index = s.fromFirstOccurrenceOf (":", false, false).getIntValue();
    }
    return d;
}

// ============================================================ ParamKnob

ParamKnob::ParamKnob()
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (theme::kStartAngle, theme::kEndAngle, true);
    slider.setPopupMenuEnabled (false);
    slider.setVelocityBasedMode (false);
    slider.setMouseDragSensitivity (220);
    slider.setDoubleClickReturnValue (true, 0.0);
    slider.onValueChange = [this] { repaint(); };
    slider.addMouseListener (this, false);
    slider.blocked = [this] (Point<int> p) { return ringAt ((p + slider.getPosition()).toFloat()) >= 0; };
    addAndMakeVisible (slider);
}

ParamKnob::~ParamKnob()
{
    slider.removeMouseListener (this);
}

void ParamKnob::attach (AudioProcessorValueTreeState& state, const String& paramId)
{
    attachment.reset();
    if (auto* p = state.getParameter (paramId))
    {
        attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }
    repaint();
}

void ParamKnob::detach() { attachment.reset(); }

void ParamKnob::setDoubleClickAction (std::function<void()> action)
{
    doubleClickAction = std::move (action);
    if (doubleClickAction)
        slider.setDoubleClickReturnValue (false, 0.0);
}

void ParamKnob::mouseDoubleClick (const MouseEvent& e)
{
    if (doubleClickAction && ! e.mods.isPopupMenu() && ringAt (e.getEventRelativeTo (this).position) < 0)
        doubleClickAction();
}

void ParamKnob::setArcColour (Colour c)
{
    slider.setColour (Slider::rotarySliderFillColourId, c);
    repaint();
}

void ParamKnob::setBipolar (bool b)
{
    slider.getProperties().set ("bipolar", b);
    repaint();
}

void ParamKnob::setRings (std::vector<Ring> r)
{
    rings = std::move (r);
    repaint();
}

void ParamKnob::setChips (std::vector<Chip> c)
{
    const bool resize = c.size() != chips.size();
    chips = std::move (c);
    if (resize)
        resized();
    repaint();
}

void ParamKnob::setLiveValue (float norm)
{
    if (std::abs (norm - live) < 0.002f)
        return;
    live = norm;
    repaint (slider.getBounds().expanded (4));
}

void ParamKnob::resized()
{
    auto r = getLocalBounds();
    const int textH = (showName ? 15 : 0) + (showValue ? 14 : 0) + (int) chips.size() * 19;
    const int side = std::max (16, std::min ({ r.getWidth(), r.getHeight() - textH, maxKnob }));
    slider.setBounds (r.removeFromTop (side).withSizeKeepingCentre (side, side));
}

void ParamKnob::paint (Graphics& g)
{
    auto r = getLocalBounds().withTop (slider.getBottom() + 1);
    if (showName)
    {
        g.setColour (theme::text);
        g.setFont (theme::font (12.0f, true));
        g.drawFittedText (label, r.removeFromTop (15), Justification::centred, 1);
    }
    if (showValue)
    {
        g.setColour (theme::textSoft);
        g.setFont (theme::font (11.0f));
        g.drawFittedText (slider.getTextFromValue (slider.getValue()), r.removeFromTop (14), Justification::centred, 1);
    }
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
}

void ParamKnob::paintOverChildren (Graphics& g)
{
    const auto area = knobArea();
    const auto centre = area.getCentre();
    const float radius = std::min (area.getWidth(), area.getHeight()) * 0.5f;

    // Mapping rings, inside the value arc: one per source, nested, each with
    // a handle at its end that can be dragged to change the depth.
    float ringRadius = radius * 0.80f;
    for (size_t i = 0; i < rings.size(); ++i)
    {
        const auto& ring = rings[i];
        theme::drawArc (g, centre, ringRadius, ring.from, ring.to, ring.colour, std::max (1.5f, radius * 0.06f));
        if (onRingDrag)
        {
            const auto h = ringHandle ((int) i);
            g.setColour (ring.colour);
            g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre (h));
            g.setColour (theme::panelEdge);
            g.drawEllipse (Rectangle<float> (7.0f, 7.0f).withCentre (h), 1.0f);
        }
        ringRadius -= std::max (2.5f, radius * 0.08f);
    }

    // Live value (after macro and modulation): a small dot on the arc.
    if (live >= 0.0f)
    {
        const float a = theme::angleFor (live);
        const float rr = radius - std::max (2.0f, radius * 0.09f) * 0.5f - 1.0f;
        const Point<float> p (centre.x + rr * std::sin (a), centre.y - rr * std::cos (a));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre (p));
    }

    if (dropHover)
    {
        g.setColour (theme::accent.withAlpha (0.8f));
        g.drawEllipse (area.reduced (1.0f), 2.0f);
    }
}

Point<float> ParamKnob::ringHandle (int ring) const
{
    const auto area = knobArea();
    const float radius = std::min (area.getWidth(), area.getHeight()) * 0.5f;
    const float r = radius * 0.80f - (float) ring * std::max (2.5f, radius * 0.08f);
    const auto& rg = rings[(size_t) ring];
    const float a = theme::angleFor (rg.handle >= 0.0f ? rg.handle : rg.to);
    return { area.getCentreX() + r * std::sin (a), area.getCentreY() - r * std::cos (a) };
}

int ParamKnob::ringAt (Point<float> p) const
{
    if (! onRingDrag)
        return -1;
    for (int i = (int) rings.size() - 1; i >= 0; --i)
        if (ringHandle (i).getDistanceFrom (p) <= 7.0f)
            return i;
    return -1;
}

float ParamKnob::normAt (Point<float> p) const
{
    const auto c = knobArea().getCentre();
    float a = std::atan2 (p.x - c.x, c.y - p.y); // 0 at the top, clockwise
    const float start = theme::kStartAngle - MathConstants<float>::twoPi; // -135 degrees
    return jlimit (0.0f, 1.0f, (a - start) / (theme::kEndAngle - theme::kStartAngle));
}

void ParamKnob::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onRightClick)
            onRightClick();
        return;
    }
    if (e.eventComponent != this)
        return; // the slider handles its own drags
    draggingRing = ringAt (e.position);
    if (draggingRing >= 0 && onRingDragStart)
        onRingDragStart (draggingRing);
}

void ParamKnob::mouseDrag (const MouseEvent& e)
{
    if (e.eventComponent != this || draggingRing < 0 || ! onRingDrag)
        return;
    onRingDrag (draggingRing, normAt (e.position));
}

void ParamKnob::mouseUp (const MouseEvent& e)
{
    if (e.eventComponent != this || draggingRing < 0)
        return;
    if (onRingDragEnd)
        onRingDragEnd (draggingRing);
    draggingRing = -1;
}

bool ParamKnob::isInterestedInDragSource (const SourceDetails& d)
{
    const auto src = DragSource::parse (d.description);
    return src.kind != DragSource::Kind::None && (! acceptsDrop || acceptsDrop (src));
}

void ParamKnob::itemDragEnter (const SourceDetails&)
{
    dropHover = true;
    repaint();
}

void ParamKnob::itemDragExit (const SourceDetails&)
{
    dropHover = false;
    repaint();
}

void ParamKnob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    repaint();
    if (onDrop)
        onDrop (DragSource::parse (d.description));
}

// ============================================================ DragHandle

DragHandle::DragHandle (String desc, Colour c) : description (std::move (desc)), colour (c)
{
    setMouseCursor (MouseCursor::DraggingHandCursor);
    setTooltip ("Drag onto a control to map it");
}

void DragHandle::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (isMouseOver() ? colour.withAlpha (0.18f) : Colours::transparentBlack);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (colour);
    Path dashed;
    dashed.addRoundedRectangle (r, 5.0f);
    const float dashes[] = { 3.0f, 2.0f };
    PathStrokeType (1.0f).createDashedStroke (dashed, dashed, dashes, 2);
    g.fillPath (dashed);
    // Four-way arrow.
    const auto c = r.getCentre();
    const float s = std::min (r.getWidth(), r.getHeight()) * 0.28f;
    g.drawLine (c.x - s, c.y, c.x + s, c.y, 1.4f);
    g.drawLine (c.x, c.y - s, c.x, c.y + s, 1.4f);
}

void DragHandle::mouseDrag (const MouseEvent&)
{
    if (auto* container = DragAndDropContainer::findParentDragContainerFor (this))
        if (! container->isDragAndDropActive())
            container->startDragging (description, this);
}

} // namespace mod8::gui
