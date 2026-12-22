#include "Mod8LookAndFeel.h"

#include "Mod8Fonts.h"

namespace mod8::gui
{

using namespace juce;

juce::Typeface::Ptr theme::interTypeface (bool bold)
{
    static const auto regular = Typeface::createSystemTypefaceFor (Mod8Fonts::InterRegular_ttf, Mod8Fonts::InterRegular_ttfSize);
    static const auto semibold = Typeface::createSystemTypefaceFor (Mod8Fonts::InterSemiBold_ttf, Mod8Fonts::InterSemiBold_ttfSize);
    return bold ? semibold : regular;
}

// Any font that doesn't name a typeface (JUCE's defaults) uses Inter too.
Typeface::Ptr Mod8LookAndFeel::getTypefaceForFont (const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName())
        return theme::interTypeface (f.isBold() || f.getTypefaceStyle().containsIgnoreCase ("bold"));
    return LookAndFeel_V4::getTypefaceForFont (f);
}

Mod8LookAndFeel::Mod8LookAndFeel()
{
    setColourScheme ({ theme::background, theme::panelBottom, theme::panelTop, theme::raised, theme::text,
                       theme::accent, theme::text, theme::raised, theme::text });
    setColour (PopupMenu::backgroundColourId, theme::well);
    setColour (PopupMenu::textColourId, theme::text);
    setColour (PopupMenu::highlightedBackgroundColourId, theme::raised);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (PopupMenu::headerTextColourId, theme::textDim);
    setColour (TextButton::buttonColourId, Colour (0xff1f2126));
    setColour (TextButton::buttonOnColourId, theme::accent);
    setColour (TextButton::textColourOffId, theme::text);
    setColour (TextButton::textColourOnId, Colour (0xff141414));
    setColour (Label::textColourId, theme::text);
    setColour (Slider::rotarySliderFillColourId, theme::text);
    setColour (Slider::trackColourId, theme::accent);
    setColour (ComboBox::backgroundColourId, theme::well);
    setColour (ComboBox::textColourId, theme::text);
    setColour (ComboBox::outlineColourId, theme::panelEdge);
    setColour (Slider::textBoxBackgroundColourId, theme::well);
    setColour (Slider::textBoxTextColourId, theme::text);
    setColour (Slider::textBoxOutlineColourId, theme::panelEdge);
    setColour (TooltipWindow::backgroundColourId, theme::well);
    setColour (TooltipWindow::textColourId, theme::text);
}

void Mod8LookAndFeel::drawKnob (Graphics& g, Rectangle<float> area, float norm, Colour arcColour, bool bipolar)
{
    const auto r = area.reduced (1.0f);
    const auto centre = r.getCentre();
    const float radius = std::min (r.getWidth(), r.getHeight()) * 0.5f;
    const float arcThickness = std::max (2.0f, radius * 0.09f);
    const float arcRadius = radius - arcThickness * 0.5f;

    theme::drawArc (g, centre, arcRadius, 0.0f, 1.0f, theme::track, arcThickness);
    theme::drawArc (g, centre, arcRadius, bipolar ? 0.5f : 0.0f, norm, arcColour, arcThickness);

    // Metal cap with a soft drop shadow and a top-left light.
    const float capRadius = radius * 0.70f;
    const auto cap = Rectangle<float> (capRadius * 2.0f, capRadius * 2.0f).withCentre (centre);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillEllipse (cap.translated (0.0f, capRadius * 0.10f).expanded (capRadius * 0.04f));
    ColourGradient grad (Colour (0xff5a5f69), cap.getX() + cap.getWidth() * 0.35f, cap.getY() + cap.getHeight() * 0.28f,
                         Colour (0xff16171b), cap.getRight(), cap.getBottom(), true);
    grad.addColour (0.45, Colour (0xff2b2e35));
    g.setGradientFill (grad);
    g.fillEllipse (cap);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawEllipse (cap.reduced (0.5f), 1.0f);

    // Pointer.
    const float angle = theme::angleFor (norm);
    const float inner = capRadius * 0.35f, outer = capRadius * 0.88f;
    const Point<float> a (centre.x + inner * std::sin (angle), centre.y - inner * std::cos (angle));
    const Point<float> b (centre.x + outer * std::sin (angle), centre.y - outer * std::cos (angle));
    g.setColour (Colour (0xfff2f3f5));
    g.drawLine ({ a, b }, std::max (1.5f, capRadius * 0.09f));
}

void Mod8LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float sliderPos, float,
                                        float, Slider& slider)
{
    const float side = (float) std::min (width, height);
    const auto area = Rectangle<float> (side, side).withCentre (Rectangle<int> (x, y, width, height).toFloat().getCentre());
    const bool bipolar = slider.getProperties()["bipolar"];
    drawKnob (g, area, sliderPos, slider.findColour (Slider::rotarySliderFillColourId), bipolar);
}

void Mod8LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int width, int height, float sliderPos, float,
                                        float, Slider::SliderStyle style, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, width, height).toFloat();
    if (style == Slider::LinearHorizontal)
    {
        const auto trackArea = bounds.withSizeKeepingCentre (bounds.getWidth(), std::min (bounds.getHeight(), 22.0f));
        theme::drawWell (g, trackArea, trackArea.getHeight() * 0.5f);
        const bool bipolar = slider.getProperties()["bipolar"];
        const float zero = bipolar ? trackArea.getCentreX() : trackArea.getX();
        g.setColour (slider.findColour (Slider::trackColourId).withAlpha (0.35f));
        g.fillRoundedRectangle (Rectangle<float> (std::min (zero, sliderPos), trackArea.getY() + 2.0f,
                                                  std::abs (sliderPos - zero), trackArea.getHeight() - 4.0f),
                                (trackArea.getHeight() - 4.0f) * 0.5f);
        // Fader cap.
        const auto capArea = Rectangle<float> (22.0f, trackArea.getHeight() + 4.0f).withCentre ({ sliderPos, trackArea.getCentreY() });
        g.setGradientFill (ColourGradient (Colour (0xff6a6f79), capArea.getTopLeft(), Colour (0xff33363d), capArea.getBottomLeft(), false));
        g.fillRoundedRectangle (capArea, 5.0f);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (capArea, 5.0f, 1.0f);
        return;
    }
    LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
}

void Mod8LookAndFeel::drawButtonBackground (Graphics& g, Button& button, const Colour& backgroundColour,
                                            bool highlighted, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    const float radius = std::min (6.0f, r.getHeight() * 0.5f);
    auto base = button.getToggleState() ? button.findColour (TextButton::buttonOnColourId) : backgroundColour;
    if (highlighted)
        base = base.brighter (0.08f);
    if (down)
        base = base.darker (0.15f);
    g.setGradientFill (ColourGradient (base.brighter (0.04f), r.getTopLeft(), base.darker (0.08f), r.getBottomLeft(), false));
    g.fillRoundedRectangle (r, radius);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (r, radius, 1.0f);
}

void Mod8LookAndFeel::drawButtonText (Graphics& g, TextButton& button, bool, bool)
{
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.setColour (button.findColour (button.getToggleState() ? TextButton::textColourOnId : TextButton::textColourOffId)
                     .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (4, 0), Justification::centred, 1);
}

void Mod8LookAndFeel::drawToggleButton (Graphics& g, ToggleButton& button, bool highlighted, bool)
{
    // A lamp: glowing amber when on.
    const auto r = button.getLocalBounds().toFloat();
    const float d = std::min (r.getHeight(), 18.0f);
    const auto lamp = Rectangle<float> (d, d).withY (r.getCentreY() - d * 0.5f).withX (r.getX() + 2.0f);
    const auto on = button.getToggleState();
    ColourGradient grad (on ? theme::lampOn : Colour (0xff3a3d44), lamp.getX() + d * 0.4f, lamp.getY() + d * 0.35f,
                         Colour (0xff1a1b1f), lamp.getRight(), lamp.getBottom(), true);
    g.setGradientFill (grad);
    g.fillEllipse (lamp);
    g.setColour (theme::panelEdge);
    g.drawEllipse (lamp, 1.0f);
    if (on)
    {
        g.setColour (theme::lampOn.withAlpha (highlighted ? 0.35f : 0.25f));
        g.drawEllipse (lamp.expanded (2.0f), 2.0f);
    }
    if (button.getButtonText().isNotEmpty())
    {
        g.setColour (theme::text);
        g.setFont (theme::font (12.0f));
        g.drawText (button.getButtonText(), r.withLeft (lamp.getRight() + 6.0f), Justification::centredLeft);
    }
}

Font Mod8LookAndFeel::getTextButtonFont (TextButton&, int buttonHeight)
{
    return Font (theme::font (std::min (13.0f, buttonHeight * 0.5f)));
}

Font Mod8LookAndFeel::getPopupMenuFont() { return Font (theme::font (14.0f)); }

Font Mod8LookAndFeel::getLabelFont (Label& l) { return l.getFont(); }

Font Mod8LookAndFeel::getComboBoxFont (ComboBox&) { return Font (theme::font (12.0f)); }

void Mod8LookAndFeel::drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox&)
{
    const auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    theme::drawWell (g, r, 5.0f);
    // Small chevron on the right.
    const float cx = (float) width - 10.0f, cy = (float) height * 0.5f;
    Path chevron;
    chevron.startNewSubPath (cx - 3.5f, cy - 1.5f);
    chevron.lineTo (cx, cy + 2.0f);
    chevron.lineTo (cx + 3.5f, cy - 1.5f);
    g.setColour (theme::textDim);
    g.strokePath (chevron, PathStrokeType (1.4f));
}

} // namespace mod8::gui
