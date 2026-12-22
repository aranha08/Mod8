#pragma once

#include "Theme.h"

#include <optional>

#include "../PluginProcessor.h"

namespace mod8::gui
{

struct EditorContext;

// Step-grid editor for the three Rhythm effects (inside the Edit page).
//  - click / drag draws step values, right-click resets a step
//  - step count 1..64, copy / paste between patterns
//  - the 36 patterns to pick from, and the knob order (drag chips to
//    reorder, + adds the edited pattern, right-click removes a chip)
class RhythmEditor final : public juce::Component
{
public:
    explicit RhythmEditor (EditorContext& c);
    void setSlot (int slot, int type); // type: 0 volume, 1 filter, 2 time
    void rebuild();
    void resetOrder(); // the knob order back to the factory order (36 patterns)
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void showBankMenu();
    const fx::RhythmBank& bank() const;
    void submit (const fx::RhythmBank& b);
    void drawStep (juce::Point<int> p, bool reset);
    int chipAt (juce::Point<int> p) const;
    juce::Rectangle<int> chipBounds (int position) const;
    float maxValue() const { return type == 2 ? 32.0f : 1.0f; }
    float resetValue() const { return type == 2 ? 0.0f : 1.0f; }

    EditorContext& ctx;
    int slot = 0, type = 0, editing = 0;
    std::unique_ptr<fx::RhythmBank> factory;
    juce::ComboBox steps;
    juce::TextButton copy { "Copy" }, paste { "Paste" }, addToOrder { "+" }, bankButton { "Bank" };
    std::array<juce::TextButton, fx::RhythmBank::kNumPatterns> patternButtons;
    juce::Rectangle<int> gridArea, orderArea;
    bool drawing = false;
    int lastDrawn = -1;      // step and value of the previous stroke position
    float lastValue = 0.0f;
    int dragChip = -1, dragChipTo = -1;
    static std::optional<fx::RhythmPattern>& clipboard();
};

// The Slice Arranger's 16 cells: which slice of the previous region each
// slot plays (click), and the Fill A / Fill B markers (shift-click cycles
// none -> A -> B -> none). Edits the pattern chosen by Type + Pattern.
class SliceEditor final : public juce::Component
{
public:
    explicit SliceEditor (EditorContext& c);
    void setSlot (int slot);
    void rebuild();
    void refresh(); // repaints when the captured audio or the pattern changed
    void resetCurrentPattern(); // the edited pattern back to its factory version
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void showBankMenu();
    const fx::SliceBank& bank() const;
    int currentPattern() const;
    int numSlices() const;
    juce::Rectangle<int> cellBounds (int k) const;

    EditorContext& ctx;
    int slot = 0, lastPattern = -1;
    uint32_t lastCapture = 0;
    std::unique_ptr<fx::SliceBank> factory;
    juce::TextButton bankButton { "Bank" };
};

} // namespace mod8::gui
