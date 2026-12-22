#include "PluginEditor.h"

#include "PluginProcessor.h"
#include "GlobalDefaults.h"

#include <cstdlib>

namespace mod8::plugin
{

using namespace juce;

Mod8Editor::Mod8Editor (Mod8Processor& p)
    : AudioProcessorEditor (p),
      processor (p),
      ctx { p, [this] (int page) { showPage (page); }, [this] (int slot) { openEdit (slot); },
            [this] (int index) { showParamMenu (index); } },
      header (ctx),
      mainPage (ctx),
      editPage (ctx),
      routingPage (ctx),
      morphPage (ctx),
      settingsPage (ctx, [this] (float z) { applyZoom (z); }),
      lfoStrip (ctx),
      browser (ctx)
{
    const float zoom = processor.getState().settings.zoom; // before any resize callback
    setLookAndFeel (&lookAndFeel);
    pages = { &mainPage, &editPage, &routingPage, &morphPage, &settingsPage };

    content.setSize (kBaseWidth, kBaseHeight);
    content.addAndMakeVisible (header);
    for (auto* page : pages)
        content.addChildComponent (*page);
    content.addAndMakeVisible (lfoStrip);
    header.setBounds (0, 0, kBaseWidth, 56);
    for (auto* page : pages)
        page->setBounds (0, 56, kBaseWidth, kBaseHeight - 56 - 160);
    lfoStrip.setBounds (0, kBaseHeight - 160, kBaseWidth, 160);
    content.addChildComponent (browser);
    browser.setBounds (0, 56, kBaseWidth, kBaseHeight - 56);
    ctx.showBrowser = [this] {
        browser.open();
        browser.setVisible (true);
        browser.toFront (false);
    };
    addAndMakeVisible (content);
    showPage (0);
    rebuildAll();

    setResizable (true, true);
    setResizeLimits (kBaseWidth * 3 / 4, kBaseHeight * 3 / 4, kBaseWidth * 2, kBaseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) kBaseWidth / kBaseHeight);
    setSize (roundToInt (kBaseWidth * zoom), roundToInt (kBaseHeight * zoom));
    setWantsKeyboardFocus (true);
    constructed = true;

    // OpenGL rendering (round 14). Off in Settings (applies when the window
    // reopens) or with MOD8_NO_OPENGL for headless runs.
    if (std::getenv ("MOD8_NO_OPENGL") == nullptr && GlobalDefaults::useOpenGL())
        openGL.attachTo (*this);
    startTimerHz (30);
}

Mod8Editor::~Mod8Editor()
{
    stopTimer();
    openGL.detach();
    setLookAndFeel (nullptr);
}

void Mod8Editor::paint (Graphics& g) { g.fillAll (gui::theme::background); }

void Mod8Editor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseWidth;
    content.setTransform (AffineTransform::scale (scale));
    if (constructed && getWidth() > 0)
        processor.setZoomPreference (scale);
}

void Mod8Editor::applyZoom (float zoom)
{
    setSize (roundToInt (kBaseWidth * zoom), roundToInt (kBaseHeight * zoom));
}

void Mod8Editor::showPage (int page)
{
    currentPage = jlimit (0, 4, page);
    for (int i = 0; i < 5; ++i)
        pages[(size_t) i]->setVisible (i == currentPage);
    header.setActivePage (currentPage);
    pages[(size_t) currentPage]->rebuild();
}

void Mod8Editor::openEdit (int slot)
{
    editPage.setSlot (slot);
    showPage (1);
}

void Mod8Editor::rebuildAll()
{
    const bool wantTips = processor.getState().settings.tooltips;
    if (wantTips && tooltips == nullptr)
        tooltips = std::make_unique<juce::TooltipWindow> (this, 600);
    else if (! wantTips)
        tooltips.reset();
    header.rebuild();
    pages[(size_t) currentPage]->rebuild(); // the others rebuild when they are shown
    lfoStrip.rebuild();
}

void Mod8Editor::timerCallback()
{
    const auto version = processor.getStructureVersion() + ctx.guiVersion;
    if (version != seenVersion)
    {
        seenVersion = version;
        rebuildAll();
    }
    else
    {
        header.refresh(); // undo / redo availability
    }
    pages[(size_t) currentPage]->refresh();
    lfoStrip.refresh();
}

void Mod8Editor::showParamMenu (int layoutIndex)
{
    if (layoutIndex < 0)
        return;
    const auto& info = ParameterLayout::get().all()[(size_t) layoutIndex];
    int mappedCc = -1;
    for (int cc = 0; cc < 128; ++cc)
        if (processor.getMidiMapping (cc) == layoutIndex)
            mappedCc = cc;

    PopupMenu menu;
    menu.addSectionHeader (info.name);
    menu.addItem (1, processor.isLearning() ? "Cancel MIDI Learn" : "MIDI Learn (move a controller)");
    if (mappedCc >= 0)
        menu.addItem (2, "Clear MIDI (CC " + String (mappedCc) + ")");
    menu.addItem (3, "Reset to default");
    menu.showMenuAsync (PopupMenu::Options().withMousePosition().withDeletionCheck (*this), [this, layoutIndex, mappedCc] (int id) {
        if (id == 1)
        {
            if (processor.isLearning())
                processor.cancelMidiLearn();
            else
                processor.startMidiLearn (layoutIndex);
        }
        else if (id == 2)
            processor.setMidiMapping (mappedCc, -1);
        else if (id == 3)
        {
            auto* p = processor.hostParameter (layoutIndex);
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
    });
}

bool Mod8Editor::keyPressed (const KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (key == KeyPress::escapeKey && browser.isVisible())
    {
        browser.setVisible (false);
        return true;
    }
    if (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z')
    {
        if (mods.isCommandDown() && mods.isShiftDown())
            return processor.redo();
        if (mods.isCommandDown())
            return processor.undo();
    }
    if ((key.getKeyCode() == 'Y' || key.getKeyCode() == 'y') && mods.isCommandDown())
        return processor.redo();
    return false;
}

Image Mod8Editor::renderPage (int page)
{
    showPage (page);
    rebuildAll();
    pages[(size_t) currentPage]->refresh();
    lfoStrip.refresh();
    return content.createComponentSnapshot ({ 0, 0, kBaseWidth, kBaseHeight }, true, 1.0f);
}

} // namespace mod8::plugin
