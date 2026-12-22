#include "Pages.h"

#include "../FactoryLibrary.h"

namespace mod8::gui
{

using namespace juce;
using plugin::Mod8Processor;

String noteName (NoteValue v)
{
    static const char* bases[] = { "Off", "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars" };
    if (v.isOff())
        return "Off";
    String s = bases[(int) v.base];
    if (v.modifier == NoteModifier::Triplet) s << "T";
    if (v.modifier == NoteModifier::Dotted) s << ".";
    return s;
}

String EditorContext::slotPresetName (int slot) const
{
    const int e = proc.getState().slots[(size_t) slot].effect;
    return e >= 0 && presetEffects[(size_t) slot] == e + 1 ? presetNames[(size_t) slot] : String ("Default");
}

void showEffectMenu (EditorContext& ctx, int slot, Component& target)
{
    PopupMenu menu;
    const auto& layout = ctx.layout();
    String lastGroup;
    for (int e = 0; e < layout.numEffects(); ++e)
    {
        const auto& info = layout.effectInfo (e);
        if (lastGroup != info.group)
        {
            menu.addSectionHeader (info.group);
            lastGroup = info.group;
        }
        menu.addColouredItem (e + 1, info.displayName, theme::groupColour (info.group), true,
                              ctx.proc.getState().slots[(size_t) slot].effect == e);
    }
    menu.addSeparator();
    menu.addItem (1000, "Empty slot");
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&target), [&ctx, slot] (int id) {
        if (id == 1000)
            ctx.proc.setEffect (slot, -1);
        else if (id > 0)
            ctx.proc.setEffect (slot, id - 1);
    });
}

void showEffectPresetMenu (EditorContext& ctx, int slot, Component& target)
{
    const int e = ctx.proc.getState().slots[(size_t) slot].effect;
    if (e < 0)
        return;
    const String typeId = ctx.layout().effectInfo (e).typeId;
    PopupMenu menu;
    const auto items = plugin::listEffectPresets (typeId); // factory first, then yours
    bool userHeader = false;
    menu.addSectionHeader ("Factory");
    for (int i = 0; i < (int) items.size(); ++i)
    {
        if (! items[(size_t) i].factory && ! userHeader)
        {
            menu.addSectionHeader ("Yours");
            userHeader = true;
        }
        menu.addItem (100 + i, items[(size_t) i].name, true, ctx.slotPresetName (slot) == items[(size_t) i].name);
    }
    menu.addSeparator();
    menu.addItem (1, "Save effect preset as...");
    auto setName = [&ctx, slot, e] (const String& name) {
        ctx.presetNames[(size_t) slot] = name;
        ctx.presetEffects[(size_t) slot] = e + 1;
        ++ctx.guiVersion;
    };
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&target), [&ctx, slot, items, setName] (int id) {
        if (id >= 100 && id - 100 < (int) items.size())
        {
            const auto& item = items[(size_t) (id - 100)];
            ctx.proc.loadEffectPreset (slot, item.load());
            setName (item.name);
        }
        else if (id == 1)
        {
            ctx.chooser = std::make_unique<FileChooser> ("Save effect preset", Mod8Processor::presetFolder ("Effect"), "*.json");
            ctx.chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting,
                                      [&ctx, slot, setName] (const FileChooser& fc) {
                                          const auto file = fc.getResult().withFileExtension ("json");
                                          if (file != File() && Mod8Processor::saveJson (ctx.proc.createEffectPreset (slot), file))
                                              setName (file.getFileNameWithoutExtension());
                                      });
        }
    });
}

} // namespace mod8::gui
