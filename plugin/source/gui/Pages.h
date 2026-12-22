#pragma once

#include "Mappings.h"
#include "ParamChoice.h"
#include "PatternEditors.h"
#include "ParamKnob.h"
#include "Theme.h"

#include "../PluginProcessor.h"

#include <array>
#include <memory>

namespace mod8::gui
{

// Shared by every page.
struct EditorContext
{
    plugin::Mod8Processor& proc;
    std::function<void (int page)> showPage;      // 0 Main, 1 Edit, 2 Routing, 3 Morph, 4 Settings
    std::function<void (int slot)> openEdit;      // Edit page for a slot
    std::function<void (int layoutIndex)> paramMenu; // right-click: MIDI learn etc.
    std::function<void()> showBrowser;            // the preset browser (round 20)

    // GUI-only state shared by the pages.
    std::unique_ptr<juce::FileChooser> chooser;        // the open file dialog, if any
    uint64_t guiVersion = 0;                            // bump to rebuild every page

    juce::AudioProcessorValueTreeState& params() const { return proc.getParameterTree(); }
    juce::String slotPresetName (int slot) const;
    const plugin::ParameterLayout& layout() const { return plugin::ParameterLayout::get(); }
    juce::Colour slotColour (int slot) const;
    juce::String slotEffectName (int slot) const;
};

// Slot menus shared by the Main page and the Edit page.
void showEffectMenu (EditorContext& ctx, int slot, juce::Component& target);
void showEffectPresetMenu (EditorContext& ctx, int slot, juce::Component& target);
juce::String noteName (NoteValue v);

// Radio buttons: JUCE also "clicks" the button that goes off, which must do
// nothing (it used to undo the choice for a moment and leave two tabs lit).
template <typename Fn>
void onSelected (juce::Button& b, Fn fn)
{
    b.onClick = [&b, fn] {
        if (b.getToggleState())
            fn();
    };
}

// The file a "Save as" dialog means: adds ".json" without cutting off a name
// that contains a dot ("Drop v2.1").
juce::File jsonFile (const juce::File& chosen);
// Saves, and tells the user when it did not work.
bool saveOrWarn (const juce::var& v, const juce::File& file);

// A fader with a right-click menu.
class MenuSlider final : public juce::Slider
{
public:
    std::function<void()> onRightClick;
    void mouseDown (const juce::MouseEvent& e) override
    {
        menu = e.mods.isPopupMenu();
        if (! menu)
            juce::Slider::mouseDown (e);
        else if (onRightClick)
            onRightClick();
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! menu) juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (! menu) juce::Slider::mouseUp (e); }

private:
    bool menu = false;
};

// Base class: structure changes call rebuild(), the GUI timer calls refresh().
class Page : public juce::Component
{
public:
    explicit Page (EditorContext& c) : ctx (c) {}
    virtual void rebuild() {}
    virtual void refresh() {}

protected:
    EditorContext& ctx;
};

// Lamp-style bypass button: lit while the slot is NOT bypassed.
class LampButton final : public juce::Button
{
public:
    LampButton() : juce::Button ("Bypass") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

// Star toggle (favourites).
class StarButton final : public juce::Button
{
public:
    StarButton() : juce::Button ("Favourite") {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

// ---------------------------------------------------------------- header

class HeaderBar final : public Page
{
public:
    explicit HeaderBar (EditorContext& c);
    void setActivePage (int page);
    void rebuild() override;
    void refresh() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    void stepPreset (int delta); // public for tests

private:
    void showPresetMenu();

    std::array<juce::TextButton, 5> tabs;
    juce::TextButton presetPrev { "<" }, presetNext { ">" }, presetName { "Init" }, browse { "Browse" };
    StarButton favourite;
    juce::TextButton random { "Random" }, undo { "Undo" }, redo { "Redo" };
    juce::TextButton live { "Live" }, quality { "Quality" };
    std::unique_ptr<juce::FileChooser> chooser;
};

// ---------------------------------------------------------------- main page

class SlotPanel final : public juce::Component
{
public:
    SlotPanel (EditorContext& c, int slot);
    void rebuild();
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showEffectMenu();
    void showPresetMenu();
    void showSyncMenu();
    void updateRings();

    EditorContext& ctx;
    const int slot;
    float ringBase = -1.0f;
    juce::TextButton effectButton, presetButton, syncButton, editButton { "Edit" };
    ParamKnob knob, mix;
    DragHandle macroHandle;
    LampButton lamp;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lampAttachment;
    bool audible = false;
};

class GlobalPanel final : public juce::Component
{
public:
    explicit GlobalPanel (EditorContext& c);
    void rebuild();
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void recallSnapshot (int k);

    EditorContext& ctx;
    ParamKnob input, mix, output, agcAmount, limiterThreshold;
    juce::ToggleButton agc { "Auto gain" }, limiter { "Limiter" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limiterAttachment;
    MenuSlider morph;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;
    juce::TextButton glide { "Glide" }, store { "Store" };
    std::array<juce::TextButton, kNumMorphSnapshots> snapshots;
    int selectedSnapshot = 0;
    float inLevel = 0.0f, outLevel = 0.0f;
    juce::Rectangle<int> meterArea;
};

class MainPage final : public Page
{
public:
    explicit MainPage (EditorContext& c);
    void rebuild() override;
    void refresh() override;
    void resized() override;

private:
    std::vector<std::unique_ptr<SlotPanel>> slots;
    GlobalPanel global;
};

// ---------------------------------------------------------------- LFO strip

class LfoPanel final : public juce::Component
{
public:
    LfoPanel (EditorContext& c, int lfo);
    void rebuild();
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void showOptionsMenu();
    void attachRate();

    EditorContext& ctx;
    const int lfo;
    DragHandle handle;
    juce::ComboBox wave;
    juce::TextButton syncButton;
    ParamKnob rate, amount;
    float value = 0.0f;
    bool lastSync = true, rateAttached = false;
};

class EnvelopePanel final : public juce::Component
{
public:
    explicit EnvelopePanel (EditorContext& c);
    void rebuild();
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    EditorContext& ctx;
    DragHandle handle;
    ParamKnob attack, release, gain;
    juce::TextButton sidechain { "Sidechain" };
    float value = 0.0f;
};

class LfoStrip final : public Page
{
public:
    explicit LfoStrip (EditorContext& c);
    void rebuild() override;
    void refresh() override;
    void resized() override;

private:
    std::vector<std::unique_ptr<LfoPanel>> lfos;
    EnvelopePanel envelope;
};

// ---------------------------------------------------------------- edit page

// The rows of the Mappings panel (inside a Viewport): source -> target,
// depth bar, remove; main-knob rows add the transform curve, LFO rows the
// unipolar / bipolar switch.
class MappingList final : public juce::Component
{
public:
    explicit MappingList (EditorContext& c) : ctx (c) {}
    void setSlot (int s);
    void rebuild();
    void setMinimumHeight (int h);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        Mappings::Entry entry;
        std::unique_ptr<juce::Slider> depth, shape;
        std::unique_ptr<juce::TextButton> remove, polarity;
        std::unique_ptr<juce::ComboBox> curve;
        juce::Rectangle<int> box, preview;
    };
    void updateSize();
    void updateRow (Row& row);
    EditorContext& ctx;
    int slot = 0, minHeight = 0;
    std::vector<Row> rows;
};

class EditPage final : public Page
{
public:
    explicit EditPage (EditorContext& c);
    void setSlot (int s);
    int getSlot() const noexcept { return slot; }
    void rebuild() override;
    void refresh() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // One parameter control: a knob, or a dropdown for choice parameters.
    struct Control
    {
        int param = -1;
        float lastBase = -1.0f;                 // re-decorate when the parameter moves
        std::unique_ptr<ParamKnob> knob;
        std::unique_ptr<ParamChoice> choice;
        std::vector<Mappings::Entry> ringEntries; // mapping behind each ring
        juce::Component& component() { return knob != nullptr ? (juce::Component&) *knob : (juce::Component&) *choice; }
    };
    void makeControl (std::vector<Control>& list, int effect, int p, bool main);
    void decorate (Control& c, int effect);
    bool hasPatternEditor() const;
    void showSyncMenu();

    int slot = 0, builtSlot = -1, builtEffect = -2;
    std::array<juce::TextButton, kNumSlots> slotTabs;
    std::vector<Control> mainKnobs, advancedKnobs;
    RhythmEditor rhythmEditor;
    SliceEditor sliceEditor;
    juce::TextButton advancedToggle;
    bool advancedOpen = true;
    MappingList mappings;
    juce::Viewport mappingsView;
    LampButton lamp;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lampAttachment;
    juce::TextButton effectButton, presetButton, randomButton { "Random" };
    ParamKnob slotMix;
    std::unique_ptr<DragHandle> macroHandle; // recreated per slot
    juce::TextButton syncButton, tailCut { "Cut" }, tailRing { "Ring out" }, srcPlugin { "Plugin In" }, srcChain { "Chain" };
    juce::Slider threshold;
    int sourceParam = -1;
    juce::Rectangle<int> titleArea, mainArea, advancedArea, displayArea, stripArea, mappingsArea;
};

// ---------------------------------------------------------------- other pages

// Signal flow as a list, top to bottom (round 18): drag to reorder, drop on
// a row's right half to join its parallel group; per row bypass, mix, solo
// and the parallel switch; templates and the routing lock.
class RoutingPage final : public Page
{
public:
    explicit RoutingPage (EditorContext& c);
    void rebuild() override;
    void refresh() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    // Where a row dragged from `from` would land at `p` (for tests too):
    // join >= 0 = that row's parallel group, else gap >= 0 = before that row.
    void dropTargetAt (int from, juce::Point<int> p, int& gap, int& join) const;
    juce::Rectangle<int> rowBounds (int position) const;

private:
    struct Row
    {
        LampButton lamp;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lampAttachment;
        ParamKnob mix;
        juce::TextButton solo { "Solo" }, parallel { "Parallel" };
    };
    int positionOf (int slot) const;
    int rowAt (juce::Point<int> p) const;
    void showTemplateMenu();

    std::array<Row, kNumSlots> rows; // by slot number (positions follow the order)
    juce::TextButton templates { "Templates" }, lock { "Routing lock" }, clearSolo { "Clear solo" };
    int dragFrom = -1, dropGap = -1, dropJoin = -1;
    bool dragging = false;
    juce::Point<int> dragPos;
    uint32_t audibleMask = 0, soloMask = 0;
};

// Morph (round 19): 16 snapshot cards. The fader spans the stored ones;
// cards show where it is (share of each), bars can be dragged to edit,
// a menu per card copies / pastes / clears / randomises / renames.
class MorphPage final : public Page
{
public:
    explicit MorphPage (EditorContext& c);
    void rebuild() override;
    void refresh() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    // Card actions (the card menu; public for tests).
    juce::Rectangle<int> barsArea (int snapshot) const;
    void copySnapshot (int k);
    void pasteSnapshot (int k);
    void clearSnapshot (int k);
    void randomFill (int k, bool variation);
    void showCardMenu (int k);

private:
    int cardAt (juce::Point<int> p) const;
    void setBar (int k, juce::Point<int> p);
    void storeCurrent (int k);

    std::array<juce::TextButton, kNumMorphSnapshots> recall, storeButtons, menuButtons;
    std::array<juce::Label, kNumMorphSnapshots> names;
    std::array<juce::Rectangle<int>, kNumMorphSnapshots> cards;
    juce::ComboBox jumpGrid;
    juce::TextButton glide { "Glide" }, jump { "Jump" };
    MenuSlider morph;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;
    juce::Rectangle<int> nowArea, rulerArea;
    int dragSnapshot = -1;
    float shownMorph = -1.0f;
    int shownJump = -2;
};

class SettingsPage final : public Page
{
public:
    explicit SettingsPage (EditorContext& c, std::function<void (float)> onZoom);
    void rebuild() override;
    void refresh() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // A row of a panel: label (empty for lamp toggles, which carry their own
    // text) and a line of help below.
    struct RowInfo
    {
        juce::Rectangle<int> line;
        juce::String label, help;
    };
    enum Panel { Audio, PresetsPanel, Midi, Display, About, kNumPanels };
    juce::Rectangle<int> rowLine (Panel p, int row) const;
    void addRow (Panel p, int row, const juce::String& label, const juce::String& help);
    void choosePresetFolder();

    std::function<void (float)> setZoom;
    juce::TextButton live { "Live" }, quality { "Quality" };
    juce::ToggleButton resetKnobs { "Reset knobs to 0 when a preset loads" }, ccLock { "CC Recall Lock" },
        stopWithHost { "Stop effects when the host stops" }, routingLock { "Routing lock" },
        softTakeover { "Soft takeover" }, tooltips { "Tooltips" }, openGL { "OpenGL drawing" };
    juce::ComboBox bufferBars, keyRoot, keyScale, zoom;
    juce::Slider limiterRelease;
    juce::TextButton resetMidi { "Reset MIDI mappings" };
    juce::TextButton openFolder { "Open" }, changeFolder { "Change..." }, defaultFolder { "Default" };
    std::array<juce::Rectangle<int>, kNumPanels> panels;
    std::vector<RowInfo> rows;
    juce::Rectangle<int> midiList;
    uint32_t shownMidi = 0;
    int shownZoom = 0;
};

} // namespace mod8::gui
