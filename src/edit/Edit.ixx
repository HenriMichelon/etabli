export module etabli.edit;

import etabli.event_subscriptions;
import etabli.main_loop;
import etabli.native_window;

export namespace etabli::edit {
    class Edit {
    public:
        Edit() {
            subscriptions.subscribe(KeyEvent::KEY_PRESSED, [this](const auto &event) {
                if (event.windowId != window.id) return;
                const auto &key = event.payload;
                if ((key.symbol == U'q' || key.symbol == U'Q') && key.modifiers.ctrl && !key.modifiers.shift &&
                    !key.modifiers.alt && !key.modifiers.super) {
                    mainLoop.requestQuit();
                }
            });
        }

        int run() { return mainLoop.run(window); }

    private:
        NativeWindow window{"Etabli Edit", 800, 600};
        MainLoop mainLoop;
        EventSubscriptions subscriptions;
    };
}
