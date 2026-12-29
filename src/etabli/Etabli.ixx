export module etabli.app;

import std;
import etabli.context;
import etabli.log;
import etabli.app.theme_preferences;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.main_loop;
import etabli.native_window;
import etabli.app.events;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.app.window;

export namespace etabli {
    class Etabli {
    public:
        Etabli(
            const NativeWindowConfiguration &configuration,
            const theme::Theme &appearance,
            SessionMode sessionMode)
            : window{
                  configuration,
                  appearance,
                  sessionMode} {
            subscriptions.subscribe(QUIT, [this](const auto &) {
                quitting = true;
                nextTheme.reset();
                mainLoop.requestQuit();
            });
            subscriptions.subscribe(REQUEST_THEME_CHANGE, [this](const auto &event) {
                if (!quitting && !nextTheme && window.getNativeWindow().isOpen()) {
                    requestThemeChange(event.payload);
                }
            });
        }

        int run(const std::function<bool()> &isInterrupted) { return window.run(mainLoop, isInterrupted); }

        std::unique_ptr<theme::Theme> takeNextTheme() { return std::move(nextTheme); }

    private:
        std::unique_ptr<theme::Theme> nextTheme;
        bool quitting{};
        MainLoop mainLoop;
        EtabliWindow window;
        EventSubscriptions subscriptions;

        void requestThemeChange(const std::string &id) {
            try {
                auto selectedTheme = std::make_unique<theme::Theme>(id);
                if (window.saveWindowSession() && theme::savePreferredTheme(id)) {
                    nextTheme = std::move(selectedTheme);
                    mainLoop.requestQuit();
                    return;
                }
            } catch (const std::exception &error) {
                Log::warning("Could not apply Établi theme: ", error.what());
            }
            ctx().events.push(THEME_CHANGE_FAILED);
        }
    };
}
