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

export module etabli.app.events;

import std;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.app.desktop_bar_item;
import etabli.app.session_actions;
import etabli.app.window_state_store;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.types;
import etabli.window_event;

export namespace etabli {
    struct DirectoryRequest {
        std::string id;
        std::string title;
        std::vector<std::filesystem::path> roots;
        std::optional<std::filesystem::path> initialDirectory{};
        std::optional<WindowState> parentState{};
        std::optional<WindowSize> parentClientSize{};
        std::optional<unique_id> sourceWindowId{};
    };

    struct DefaultApplicationRequest {
        std::filesystem::path file;
        unique_id sourceWindowId;
    };

    struct ErrorDialogRequest {
        std::string title;
        std::string message;
        std::optional<std::weak_ptr<ui::Window>> parent{};
    };

    inline constexpr Event<ErrorDialogRequest> SHOW_ERROR_DIALOG{};

    using SettingsWindowSource = std::shared_ptr<ui::FloatingWindow>;

    inline constexpr Event<DirectoryRequest> OPEN_DIRECTORY{};
    inline constexpr Event<DefaultApplicationRequest> OPEN_DEFAULT_APPLICATION{};
    inline constexpr Event<> SHOW_WAIT_CURSOR{};
    inline constexpr Event<> OPEN_TRASH{};
    inline constexpr Event<> OPEN_SETTINGS{};
    inline constexpr Event<SettingsWindowSource> OPEN_DEFAULT_APPLICATIONS_SETTINGS{};
    inline constexpr Event<> OPEN_CALENDAR{};
    inline constexpr Event<> OPEN_LOG{};
    inline constexpr Event<> OPEN_TERMINAL{};
    inline constexpr Event<> OPEN_SCREENSHOT{};
    inline constexpr Event<SettingsWindowSource> OPEN_KEYMAP{};
    inline constexpr Event<SettingsWindowSource> OPEN_DESKTOP_SETTINGS{};
    inline constexpr Event<SettingsWindowSource> OPEN_ETABLI_SETTINGS{};
    inline constexpr Event<std::string> REQUEST_THEME_CHANGE{};
    inline constexpr Event<> THEME_CHANGE_FAILED{};
    inline constexpr Event<std::string> REQUEST_ICON_THEME_CHANGE{};
    inline constexpr Event<> ICON_THEME_CHANGE_FAILED{};
    inline constexpr Event<std::string> REQUEST_CURSOR_THEME_CHANGE{};
    inline constexpr Event<> CURSOR_THEME_CHANGE_FAILED{};
    inline constexpr Event<std::string> REQUEST_LANGUAGE_CHANGE{};
    inline constexpr Event<> LANGUAGE_CHANGE_FAILED{};
    inline constexpr Event<> OPEN_DATE_TIME_SETTINGS{};
    inline constexpr Event<SettingsWindowSource> OPEN_DESKTOP_BAR_SETTINGS{};
    inline constexpr Event<SettingsWindowSource> OPEN_VOLUMES_SETTINGS{};
    inline constexpr Event<std::pair<std::string, bool>> VOLUME_VISIBILITY_CHANGED{};
    inline constexpr Event<SettingsWindowSource> OPEN_DISPLAY_SETTINGS{};
    inline constexpr Event<SettingsWindowSource> OPEN_INPUT_SETTINGS{};
    inline constexpr Event<SettingsWindowSource> OPEN_HARDWARE_SETTINGS{};
    inline constexpr Event<SettingsWindowSource> OPEN_POWER_SETTINGS{};
    inline constexpr Event<SettingsWindowSource> OPEN_LOCK_SCREEN_SETTINGS{};
    inline constexpr Event<> OPEN_SESSION_ACTIONS_SETTINGS{};
    inline const Event<> *getDesktopBarItemSettingsEvent(DesktopBarItem item) {
        switch (item) {
        case DesktopBarItem::DATE_TIME:
            return &OPEN_DATE_TIME_SETTINGS;
        case DesktopBarItem::LOGOUT:
            return &OPEN_SESSION_ACTIONS_SETTINGS;
        case DesktopBarItem::RUNNING_APPLICATIONS:
            return nullptr;
        }
        return nullptr;
    }

    inline constexpr Event<SessionActionSelection> DESKTOP_SESSION_ACTIONS_CHANGED{};
    inline constexpr Event<bool> SAVE_EXTERNAL_SESSION_CHANGED{};
    inline constexpr Event<bool> OPEN_ON_DOUBLE_CLICK_CHANGED{};
    inline constexpr Event<> EXTERNAL_SESSION_RESTORE_INCOMPLETE{};
    inline constexpr Event<DesktopBarConfiguration> DESKTOP_BAR_CONFIGURATION_CHANGED{};
    inline constexpr Event<std::string> DESKTOP_DATE_FORMAT_CHANGED{};
    inline constexpr Event<std::string> DESKTOP_TIME_FORMAT_CHANGED{};
    inline constexpr Event<Rect> OPEN_LOGOUT{};
    inline constexpr Event<> CANCEL_LOGOUT{};
    inline constexpr Event<SessionAction> REQUEST_SESSION_ACTION{};
    inline constexpr Event<> QUIT{};
    inline constexpr Event<> SETTINGS_VIEW_CHANGED{};
}
