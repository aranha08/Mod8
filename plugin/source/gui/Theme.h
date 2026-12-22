#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mod8::gui
{

// Dark skin (round 14). Other skins later: keep every colour here.
namespace theme
{
inline const juce::Colour background { 0xff121317 };
inline const juce::Colour panelTop { 0xff1e2026 };
inline const juce::Colour panelBottom { 0xff17181d };
inline const juce::Colour panelEdge { 0xff08090b };
inline const juce::Colour well { 0xff0b0c0e };
inline const juce::Colour raised { 0xff2a2d34 };
inline const juce::Colour track { 0xff2a2d34 };
inline const juce::Colour text { 0xffe9eaee };
inline const juce::Colour textDim { 0xff9aa0ab };
inline const juce::Colour textSoft { 0xffc9ccd3 };
inline const juce::Colour accent { 0xfff0a04b };   // main knob / macro / selection
inline const juce::Colour lampOn { 0xffffb347 };
inline const juce::Colour good { 0xff8bd46a };
inline const juce::Colour envelope { 0xffe9eaee };

inline juce::Colour groupColour (const juce::String& group)
{
    if (group == "Loop") return juce::Colour (0xfff0a04b);
    if (group == "Filter") return juce::Colour (0xff4fd1c5);
    if (group == "Delay") return juce::Colour (0xff6aa8ff);
    if (group == "Reverb") return juce::Colour (0xffb18cff);
    if (group == "Modulation") return juce::Colour (0xffff7eb6);
    if (group == "Drive") return juce::Colour (0xffff6b5b);
    if (group == "Rhythm") return juce::Colour (0xff8bd46a);
    if (group == "Transform") return juce::Colour (0xffe3d26f);
    return textSoft;
}

inline juce::Colour lfoColour (int lfo)
{
    static const juce::uint32 c[] = { 0xff7dd3fc, 0xffa5b4fc, 0xffc4b5fd, 0xfff9a8d4,
                                      0xfffcd34d, 0xff86efac, 0xff5eead4, 0xfffdba74 };
    return lfo >= 0 && lfo < 8 ? juce::Colour (c[lfo]) : envelope;
}

// The bundled Inter typeface (regular / semibold for "bold").
juce::Typeface::Ptr interTypeface (bool bold);

inline juce::FontOptions font (float height, bool bold = false)
{
    return juce::FontOptions (interTypeface (bold)).withHeight (height);
}

// Raised panel: vertical gradient, dark edge, faint top highlight.
inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 10.0f)
{
    g.setGradientFill (juce::ColourGradient (panelTop, r.getTopLeft(), panelBottom, r.getBottomLeft(), false));
    g.fillRoundedRectangle (r, radius);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + radius, r.getRight() - radius);
}

inline void drawWell (juce::Graphics& g, juce::Rectangle<float> r, float radius = 6.0f)
{
    g.setColour (well);
    g.fillRoundedRectangle (r, radius);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

// Knob angles: -135 .. +135 degrees around the top.
constexpr float kStartAngle = juce::MathConstants<float>::pi * 1.25f;
constexpr float kEndAngle = juce::MathConstants<float>::pi * 2.75f;

inline float angleFor (float norm) { return kStartAngle + juce::jlimit (0.0f, 1.0f, norm) * (kEndAngle - kStartAngle); }

inline void drawArc (juce::Graphics& g, juce::Point<float> centre, float radius, float from, float to,
                     juce::Colour colour, float thickness)
{
    if (std::abs (to - from) < 0.002f)
        return;
    juce::Path p;
    p.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, angleFor (std::min (from, to)), angleFor (std::max (from, to)), true);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace theme

} // namespace mod8::gui
