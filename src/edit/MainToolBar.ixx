export module etabli.edit.main_tool_bar;

import std;
import etabli.edit.context;
import etabli.edit.keymap;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.event;
import etabli.ui.menu;
import etabli.ui.tooltip;
import etabli.window_event;

export namespace etabli::edit {
    class MainToolBar {
    public:
        MainToolBar(
            Context &context,
            const Theme &theme,
            std::function<void()> openProject) {
            auto &window = context.window;
            const auto bar = window.createUiWindow(
                Rect{0.0f, VECTOR_2D_SCREEN_SIZE - HEIGHT, VECTOR_2D_SCREEN_SIZE, HEIGHT});
            bar->setWidget(std::make_shared<ui::Box>(), "", theme.COMPACT_PADDING);

            const auto editor = Widgets{theme}.addIconButton(
                bar->getWidget(),
                "cog-pencil.svg",
                ui::Alignment::LEFTCENTER);
            const auto resizeButton = [bar, editor] { editor->setSize(ICON_SIZE / bar->getAspectRatio(), ICON_SIZE); };
            resizeButton();
            subscriptions.subscribe(WindowEvent::RESIZED, [id = window.id, resizeButton](const auto &event) {
                if (event.windowId == id) {
                    resizeButton();
                }
            });
            context.tooltipManager.add(editor, _T("toolbar_editor"), true);

            const auto &keys = context.keymap.getKeyMap();
            const std::array bindings{keys.QUIT, keys.SEARCH_TEXT, keys.SEARCH_FILES, keys.SEARCH_SYMBOLS};
            subscriptions.subscribe(
                ui::UIEvent::OnClick,
                editor->id,
                [&window, editor, bindings, openProject = std::move(openProject)](const auto &) {
                    window.addUiWindow(
                        std::make_shared<ui::PopupMenu>(
                            editor->getScreenRect(),
                            [bindings](ui::MenuBox &menu) {
                                menu.addItem(_T("open_project"));
                                for (const auto &binding : bindings) {
                                    menu.addItem(_T(binding.labelKey), binding.shortcut());
                                }
                            },
                            [openProject, bindings](const auto index) {
                                if (index == 0) {
                                    openProject();
                                } else if (index > 0 && static_cast<std::size_t>(index) <= bindings.size()) {
                                    bindings[index - 1].action();
                                }
                            }));
                });
        }

    private:
        static constexpr float HEIGHT{38.0f};
        static constexpr float ICON_SIZE{32.0f};
        EventSubscriptions subscriptions;
    };
}
