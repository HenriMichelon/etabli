export module etabli.app;

import std;
import etabli.language_preferences;
import etabli.context;
import etabli.locale;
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
                languageChanged = false;
                mainLoop.requestQuit();
            });
            subscriptions.subscribe(REQUEST_THEME_CHANGE, [this](const auto &event) {
                if (!quitting && !nextTheme && !languageChanged && window.getNativeWindow().isOpen()) {
                    requestThemeChange(event.payload);
                }
            });
            subscriptions.subscribe(REQUEST_LANGUAGE_CHANGE, [this](const auto &event) {
                if (!quitting && !nextTheme && !languageChanged && window.getNativeWindow().isOpen()) {
                    requestLanguageChange(event.payload);
                }
            });
        }

        int run(const std::function<bool()> &isInterrupted) { return window.run(mainLoop, isInterrupted); }

        std::unique_ptr<theme::Theme> takeNextTheme() { return std::move(nextTheme); }

        bool hasLanguageChanged() const { return languageChanged; }

    private:
        std::unique_ptr<theme::Theme> nextTheme;
        bool quitting{};
        bool languageChanged{};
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

        void requestLanguageChange(const std::string &language) {
            const auto previousLocale = Locale::getLocale();
            try {
                if (window.saveWindowSession()) {
                    Locale::setLocale(language == "auto" ? "" : language);
                    savePreferredLanguage(language);
                    languageChanged = true;
                    mainLoop.requestQuit();
                    return;
                }
            } catch (const std::exception &error) {
                Locale::setLocale(previousLocale);
                Log::warning("Could not apply Établi language: ", error.what());
            }
            ctx().events.push(LANGUAGE_CHANGE_FAILED);
        }
    };
}
