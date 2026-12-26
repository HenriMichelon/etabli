export module etabli.edit.window;

import std;
import etabli.edit.main_tool_bar;
import etabli.edit.status_bar;
import etabli.edit.ui.panel.filesystems;
import etabli.edit.ui.theme;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.core;

export namespace etabli::edit {
    class EditWindow {
    public:
        EditWindow(
            const NativeWindowConfiguration &configuration,
            std::function<void()> requestQuit)
            : theme{Theme::load()},
              window{configuration},
              statusBar{
                  window,
                  theme},
              requestQuit{std::move(requestQuit)},
              mainToolBar{
                  window,
                  theme,
                  this->requestQuit} {
            std::error_code error;
            const auto root = std::filesystem::current_path(error);
            const auto sidebar = window.createUiWindow(Rect{0.0f, 30.0f, 360.0f, VECTOR_2D_SCREEN_SIZE - 68.0f});
            sidebar->setWidget(std::make_shared<FileSystemsPanel>(theme, root));
            sidebar->show();

            subscriptions.subscribe(KeyEvent::KEY_PRESSED, [this](const auto &event) {
                if (event.windowId != window.id) return;
                const auto &key = event.payload;
                if ((key.symbol == U'q' || key.symbol == U'Q') && key.modifiers.ctrl && !key.modifiers.shift &&
                    !key.modifiers.alt && !key.modifiers.super) {
                    this->requestQuit();
                }
            });
        }

        NativeWindow &getNativeWindow() { return window; }

    private:
        Theme theme;
        NativeWindow window;
        StatusBar statusBar;
        std::function<void()> requestQuit;
        MainToolBar mainToolBar;
        EventSubscriptions subscriptions;
    };
}
