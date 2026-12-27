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
import etabli.resources.svg;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.ui.tooltip;
import etabli.ui.core;

export namespace etabli::edit {
    class SourceToolBar {
    public:
        SourceToolBar(
            ui::Widget &parent,
            Context &context,
            const Theme &theme) {
            const auto bar = parent.create<ui::Box>(ui::Alignment::TOP);
            bar->setSize(0.0f, HEIGHT);
            bar->setPadding(theme.COMPACT_PADDING);

            const auto save = bar->create<ui::Button>(ui::Alignment::LEFTCENTER);
            save->setSize(Widgets::ICON_SIZE, Widgets::ICON_SIZE);
            save->setEnabled(false);
            const auto saveSvg = std::make_shared<SVG>(
                R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="M4 3h13l3 3v15H4zM8 3v6h8V3M8 21v-8h8v8" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linejoin="round"/></svg>)svg");
            save->create<ui::IconSVG>(ui::Alignment::FILL, saveSvg)->setScale(theme.ICON_SCALE);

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

            const auto undo = Widgets{theme}.addIconButton(*bar, "undo.svg", ui::Alignment::LEFTCENTER);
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

            const auto find = Widgets{theme}.addIconButton(*bar, "search-text.svg", ui::Alignment::LEFTCENTER);
            const auto &findBinding = context.keymap.getKeyMap().FIND_SOURCE;
            context.tooltipManager.add(find, _T(findBinding.labelKey) + " (" + findBinding.shortcut() + ")", true);
            subscriptions.subscribe(ui::UIEvent::OnClick, find->id, [action = findBinding.action](const auto &) {
                action();
            });
        }

    private:
        static constexpr float HEIGHT{38.0f};
        EventSubscriptions subscriptions;
    };
}
