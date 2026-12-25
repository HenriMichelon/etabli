export module etabli.edit.window;

import std;
import etabli.event_subscriptions;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.event;
import etabli.ui.text;

export namespace etabli::edit {
    class EditWindow {
    public:
        EditWindow(
            const NativeWindowConfiguration &configuration,
            std::function<void()> requestQuit)
            : window{configuration},
              requestQuit{std::move(requestQuit)} {
            const auto panel = window.createUiWindow({16.0f, 16.0f, 96.0f, 36.0f});
            const auto quit = panel->create<ui::Button>(ui::Alignment::FILL);
            quit->create<ui::Text>(ui::Alignment::CENTER, "Quit");
            panel->show();

            subscriptions.subscribe(ui::UIEvent::OnClick, quit->id, [this](const auto &) { this->requestQuit(); });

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
        NativeWindow window;
        std::function<void()> requestQuit;
        EventSubscriptions subscriptions;
    };
}
