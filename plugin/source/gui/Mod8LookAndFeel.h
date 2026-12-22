#pragma once

#include "Theme.h"

namespace mod8::gui
{

// Skeuomorphic dark look: metal-cap knobs with a value arc, dark recessed
// buttons and menus.
class Mod8LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    Mod8LookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minPos,
                           float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;

    // Knob cap + value arc in a square area (shared with ParamKnob).
    static void drawKnob (juce::Graphics& g, juce::Rectangle<float> area, float norm, juce::Colour arcColour,
                          bool bipolar = false);
};

} // namespace mod8::gui
