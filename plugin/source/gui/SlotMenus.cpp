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

File jsonFile (const File& chosen)
{
    if (chosen == File() || chosen.hasFileExtension ("json"))
        return chosen;
    return chosen.getSiblingFile (chosen.getFileName() + ".json");
}

bool saveOrWarn (const var& v, const File& file)
{
    if (Mod8Processor::saveJson (v, file))
        return true;
    AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Mod8", "Could not save " + file.getFullPathName());
    return false;
}

String EditorContext::slotPresetName (int slot) const
{
    const auto& s = proc.getState().slots[(size_t) slot];
    return s.effect >= 0 && s.presetName.isNotEmpty() ? s.presetName : String ("Default");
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

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&target), [&ctx, slot, items] (int id) {
        if (id >= 100 && id - 100 < (int) items.size())
        {
            const auto& item = items[(size_t) (id - 100)];
            ctx.proc.loadEffectPreset (slot, item.load(), item.name);
        }
        else if (id == 1)
        {
            ctx.chooser = std::make_unique<FileChooser> ("Save effect preset", Mod8Processor::presetFolder ("Effect"), "*.json");
            ctx.chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting,
                                      [&ctx, slot] (const FileChooser& fc) {
                                          const auto file = jsonFile (fc.getResult());
                                          if (file == File() || ! saveOrWarn (ctx.proc.createEffectPreset (slot), file))
                                              return;
                                          const auto name = file.getFileNameWithoutExtension();
                                          ctx.proc.modifyState ("Effect preset name", [slot, name] (plugin::PluginState& s) {
                                              s.slots[(size_t) slot].presetName = name;
                                          });
                                      });
        }
    });
}

} // namespace mod8::gui
