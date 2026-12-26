export module etabli.edit.main_tool_bar;

import std;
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
            NativeWindow &window,
            const Theme &theme,
            const std::function<void()> &requestQuit)
            : tooltips{window} {
            const auto bar = window.createUiWindow(
                Rect{0.0f, VECTOR_2D_SCREEN_SIZE - HEIGHT, VECTOR_2D_SCREEN_SIZE, HEIGHT});
            bar->setWidget(std::make_shared<ui::Box>(), "", theme.COMPACT_PADDING);

            const auto editor = Widgets{theme}.addIconButton(bar->getWidget(), "cog-pencil.svg", ui::Alignment::LEFT);
            const auto resizeButton = [bar, editor, padding = theme.COMPACT_PADDING] {
                editor->setSize((HEIGHT - 2.0f * padding) / bar->getAspectRatio(), 0.0f);
            };
            resizeButton();
            subscriptions.subscribe(WindowEvent::RESIZED, [id = window.id, resizeButton](const auto &event) {
                if (event.windowId == id) {
                    resizeButton();
                }
            });
            tooltips.add(editor, _T("toolbar_editor"), true);

            subscriptions.subscribe(ui::UIEvent::OnClick, editor->id, [&window, editor, requestQuit](const auto &) {
                window.addUiWindow(
                    std::make_shared<ui::PopupMenu>(
                        editor->getScreenRect(),
                        [](ui::MenuBox &menu) { menu.addItem(_T("menu_quit"), "Ctrl+Q"); },
                        [requestQuit](const auto) { requestQuit(); }));
            });
        }

    private:
        static constexpr float HEIGHT{38.0f};
        ui::TooltipManager tooltips;
        EventSubscriptions subscriptions;
    };
}
