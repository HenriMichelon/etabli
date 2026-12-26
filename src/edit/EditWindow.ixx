export module etabli.edit.window;

import std;
import etabli.edit.main_tool_bar;
import etabli.edit.status_bar;
import etabli.edit.ui.theme;
import etabli.event_subscriptions;
import etabli.native_window;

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
