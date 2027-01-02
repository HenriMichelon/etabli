/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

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
            : appearance{appearance},
              window{
                  configuration,
                  appearance,
                  sessionMode} {
            subscriptions.subscribe(QUIT, [this](const auto &) {
                quitting = true;
                nextTheme.reset();
                languageChanged = false;
                mainLoop.requestQuit();
            });
            const auto subscribeTheme = [this](const Event<std::string> &request, AppearanceSetting setting) {
                subscriptions.subscribe(request, [this, setting](const auto &event) {
                    if (!quitting && !nextTheme && !languageChanged && window.getNativeWindow().isOpen()) {
                        requestThemeChange(event.payload, setting);
                    }
                });
            };
            subscribeTheme(REQUEST_THEME_CHANGE, AppearanceSetting::THEME);
            subscribeTheme(REQUEST_ICON_THEME_CHANGE, AppearanceSetting::ICONS);
            subscribeTheme(REQUEST_CURSOR_THEME_CHANGE, AppearanceSetting::CURSORS);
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
        enum class AppearanceSetting { THEME, ICONS, CURSORS };

        const theme::Theme &appearance;
        std::unique_ptr<theme::Theme> nextTheme;
        bool quitting{};
        bool languageChanged{};
        MainLoop mainLoop;
        EtabliWindow window;
        EventSubscriptions subscriptions;

        void requestThemeChange(
            const std::string &id,
            AppearanceSetting setting) {
            auto save = theme::savePreferredTheme;
            const auto *failed = &THEME_CHANGE_FAILED;
            switch (setting) {
            case AppearanceSetting::ICONS:
                save = theme::savePreferredIconTheme;
                failed = &ICON_THEME_CHANGE_FAILED;
                break;
            case AppearanceSetting::CURSORS:
                save = theme::savePreferredCursorTheme;
                failed = &CURSOR_THEME_CHANGE_FAILED;
                break;
            case AppearanceSetting::THEME:
                break;
            }

            try {
                auto selectedTheme = std::make_unique<theme::Theme>(
                    setting == AppearanceSetting::THEME ? id : appearance.getId(),
                    setting == AppearanceSetting::ICONS ? id : appearance.getIconThemeId(),
                    setting == AppearanceSetting::CURSORS ? id : appearance.getCursorThemeId());
                if (window.saveWindowSession() && save(id)) {
                    nextTheme = std::move(selectedTheme);
                    mainLoop.requestQuit();
                    return;
                }
            } catch (const std::exception &error) {
                Log::warning("Could not apply Établi appearance: ", error.what());
            }
            ctx().events.push(*failed);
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
