export module etabli.edit.sources.source_tool_bar;

import std;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.keymap;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.event_subscriptions;
import etabli.locale;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.event;
import etabli.ui.tooltip;
import etabli.ui.core;

export namespace etabli::edit {
    class SourceToolBar {
    public:
        SourceToolBar(
            ui::Widget &parent,
            Context &context,
            const Theme &theme) {
            const Widgets widgets{theme};
            const auto bar = widgets.addPanelToolbar(parent, true);

            const auto save = widgets.addIconButton(*bar, "save.svg", ui::Alignment::LEFTCENTER);
            save->setEnabled(false);

            const auto &saveBinding = context.keymap.getKeyMap().SAVE_SOURCE;
            context.tooltipManager.add(save, _T(saveBinding.labelKey) + " (" + saveBinding.shortcut() + ")", true);
            subscriptions.subscribe(ui::UIEvent::OnClick, save->id, [action = saveBinding.action](const auto &) {
                action();
            });
            subscriptions.subscribe(SAVE_AVAILABILITY_CHANGED, [save, id = context.window.id](const auto &event) {
                if (event.windowId == id) {
                    save->setEnabled(event.payload);
                }
            });

            const auto undo = widgets.addIconButton(*bar, "undo.svg", ui::Alignment::LEFTCENTER);
            undo->setEnabled(false);

            const auto &binding = context.keymap.getKeyMap().UNDO;
            context.tooltipManager.add(undo, _T(binding.labelKey) + " (" + binding.shortcut() + ")", true);
            subscriptions.subscribe(ui::UIEvent::OnClick, undo->id, [action = binding.action](const auto &) {
                action();
            });
            subscriptions.subscribe(UNDO_AVAILABILITY_CHANGED, [undo, id = context.window.id](const auto &event) {
                if (event.windowId == id) {
                    undo->setEnabled(event.payload);
                }
            });

            const auto find = widgets.addIconButton(*bar, "search-text.svg", ui::Alignment::LEFTCENTER);
            const auto &findBinding = context.keymap.getKeyMap().FIND_SOURCE;
            context.tooltipManager.add(find, _T(findBinding.labelKey) + " (" + findBinding.shortcut() + ")", true);
            subscriptions.subscribe(ui::UIEvent::OnClick, find->id, [action = findBinding.action](const auto &) {
                action();
            });
        }

    private:
        EventSubscriptions subscriptions;
    };
}
