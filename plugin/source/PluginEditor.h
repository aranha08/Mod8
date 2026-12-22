#pragma once

#include "gui/Mod8LookAndFeel.h"
#include "gui/Pages.h"
#include "gui/PresetBrowser.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_opengl/juce_opengl.h>

namespace mod8::plugin
{

class Mod8Processor;

// The Mod8 window: header, five pages (Main, Edit, Routing, Morph,
// Settings) and the always-visible LFO / envelope strip. Designed at
// 1280 x 800 and scaled to the window (resizable, zoom presets).
class Mod8Editor final : public juce::AudioProcessorEditor,
                         public juce::DragAndDropContainer,
                         private juce::Timer
{
public:
    static constexpr int kBaseWidth = 1280, kBaseHeight = 800;

    explicit Mod8Editor (Mod8Processor& p);
    ~Mod8Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void showPage (int page);
    void openEdit (int slot);
    // Draws one page at the base size (tests / previews).
    juce::Image renderPage (int page);

private:
    void timerCallback() override;
    void rebuildAll();
    void showParamMenu (int layoutIndex);
    void applyZoom (float zoom);

    Mod8Processor& processor;
    gui::Mod8LookAndFeel lookAndFeel;
    gui::EditorContext ctx;
    struct Background final : juce::Component
    {
        void paint (juce::Graphics& g) override { g.fillAll (gui::theme::background); }
    } content;
    bool constructed = false;
    gui::HeaderBar header;
    gui::MainPage mainPage;
    gui::EditPage editPage;
    gui::RoutingPage routingPage;
    gui::MorphPage morphPage;
    gui::SettingsPage settingsPage;
    gui::LfoStrip lfoStrip;
    gui::PresetBrowser browser;
    std::array<gui::Page*, 5> pages {};
    int currentPage = 0;
    uint64_t seenVersion = 0;
    std::unique_ptr<juce::TooltipWindow> tooltips; // none while tooltips are off (Settings)
    juce::OpenGLContext openGL;
};

} // namespace mod8::plugin
