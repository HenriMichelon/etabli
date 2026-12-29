export module etabli.app;

import std;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.main_loop;
import etabli.native_window;
import etabli.app.events;
import etabli.app.theme;
import etabli.app.window;

export namespace etabli {
    class Etabli {
    public:
        Etabli(
            const NativeWindowConfiguration &configuration,
            const theme::Theme &appearance)
            : window{
                  configuration,
                  appearance} {
            subscriptions.subscribe(QUIT, [this](const auto &) { mainLoop.requestQuit(); });
        }

        int run(const std::function<bool()> &isInterrupted) {
            return mainLoop.run(window.getNativeWindow(), isInterrupted);
        }

    private:
        MainLoop mainLoop;
        EtabliWindow window;
        EventSubscriptions subscriptions;
    };
}
