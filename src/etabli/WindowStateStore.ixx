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

export module etabli.app.window_state_store;

import std;
import etabli.app.desktop_bar_item;
import etabli.geometry_2d;

export namespace etabli {
    struct WindowStateKey {
        std::string kind;
        std::string key;
    };

    struct WindowState {
        Rect rect;
        bool listView{};
        float zoom{1.0f};
        bool showHiddenFiles{};
        std::string selection{};
        float scrollPosition{};
        int sortColumn{};
        bool sortDescending{};
        std::string desktopDateFormat{};
        std::string desktopTimeFormat{};
        DesktopBarConfiguration desktopBar{};
        std::array<float, 4> directoryColumnWidths{};
        bool saveExternalSession{};
    };

    struct SessionWindow {
        WindowStateKey identity;
        std::u8string directory;
        WindowState state;
        bool focused{};
    };

    class WindowStateStore {
    public:
        static constexpr std::string_view EXTERNAL_APPLICATION_SESSION_KIND = "external_application";

        WindowStateStore();
        ~WindowStateStore();

        std::optional<WindowState> load(const WindowStateKey &key) const;
        bool save(
            const WindowStateKey &key,
            const WindowState &state) const;

        std::optional<Point2D> loadDesktopIconPosition(const std::string &key) const;
        bool saveDesktopIconPosition(
            const std::string &key,
            Point2D position) const;

        std::vector<SessionWindow> loadSession() const;
        bool saveSession(std::span<const SessionWindow> windows) const;
        bool clearExternalSession() const;
        bool clear() const;

        static WindowStateKey directoryKey(const std::filesystem::path &path);

    private:
        struct Database;
        std::unique_ptr<Database> database;
    };
}
