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

module;

#include <sqlite3.h>

module etabli.app.window_state_store;

import std;
import etabli.app.desktop_bar_item;
import etabli.app.session_actions;
import etabli.geometry_2d;
import etabli.window_state_database;

namespace etabli {
    namespace {
        bool bindKey(
            sqlite3_stmt *statement,
            const WindowStateKey &key) {
            return sqlite3_bind_text64(statement, 1, key.kind.data(), key.kind.size(), SQLITE_TRANSIENT, SQLITE_UTF8) ==
                       SQLITE_OK &&
                   sqlite3_bind_text64(statement, 2, key.key.data(), key.key.size(), SQLITE_TRANSIENT, SQLITE_UTF8) ==
                       SQLITE_OK;
        }

        bool isUsable(const Rect &rect) {
            return std::isfinite(rect.x) && std::isfinite(rect.y) && std::isfinite(rect.width) &&
                   std::isfinite(rect.height) && rect.width > 0 && rect.height > 0;
        }

        std::string readText(
            sqlite3_stmt *statement,
            int column) {
            const auto *text = reinterpret_cast<const char *>(sqlite3_column_text(statement, column));
            return text ? std::string{text, static_cast<std::size_t>(sqlite3_column_bytes(statement, column))}
                        : std::string{};
        }

        constexpr unsigned sessionActionsOffset = 6;
        constexpr unsigned bottomDesktopBarFlag = 1u << 29;
        constexpr unsigned saveExternalSessionFlag = 1u << 30;

        WindowState readState(
            sqlite3_stmt *statement,
            int column) {
            const Rect rect{
                static_cast<float>(sqlite3_column_double(statement, column)),
                static_cast<float>(sqlite3_column_double(statement, column + 1)),
                static_cast<float>(sqlite3_column_double(statement, column + 2)),
                static_cast<float>(sqlite3_column_double(statement, column + 3)),
            };
            const auto view = sqlite3_column_text(statement, column + 4);
            const auto zoom = static_cast<float>(sqlite3_column_double(statement, column + 5));
            const auto scrollPosition = static_cast<float>(sqlite3_column_double(statement, column + 8));
            const auto bar = sqlite3_column_int(statement, column + 13);
            DesktopBarConfiguration configuration;
            configuration.position = (static_cast<unsigned>(bar) & bottomDesktopBarFlag) != 0
                                         ? DesktopBarPosition::BOTTOM
                                         : DesktopBarPosition::TOP;
            configuration.sessionActions = SessionActionSelection{
                ((static_cast<unsigned>(bar) & ~(saveExternalSessionFlag | bottomDesktopBarFlag)) >>
                 sessionActionsOffset) ^
                defaultSessionActionMask};
            configuration.enabled(DesktopBarItem::RUNNING_APPLICATIONS) = (bar & 1) != 0;
            configuration.enabled(DesktopBarItem::DATE_TIME) = (bar & 2) != 0;
            configuration.enabled(DesktopBarItem::LOGOUT) = (bar & 8) == 0;
            if ((bar & 4) != 0) {
                std::swap(configuration.items[0], configuration.items[1]);
            }
            const auto logoutPosition = 2 - std::min((bar >> 4) & 3, 2);
            std::rotate(
                configuration.items.begin() + logoutPosition,
                configuration.items.end() - 1,
                configuration.items.end());
            const auto readWidth = [statement, column](int index) {
                const auto width = static_cast<float>(sqlite3_column_double(statement, column + 14 + index));
                return std::isfinite(width) && width > 0.0f ? width : 0.0f;
            };
            return {
                rect,
                view && std::string_view{reinterpret_cast<const char *>(view)} == "list",
                std::isfinite(zoom) && zoom > 0.0f ? zoom : 1.0f,
                sqlite3_column_int(statement, column + 6) != 0,
                readText(statement, column + 7),
                std::isfinite(scrollPosition) && scrollPosition >= 0.0f ? scrollPosition : 0.0f,
                sqlite3_column_int(statement, column + 9),
                sqlite3_column_int(statement, column + 10) != 0,
                readText(statement, column + 11),
                readText(statement, column + 12),
                configuration,
                {readWidth(0), readWidth(1), readWidth(2), readWidth(3)},
                (static_cast<unsigned>(bar) & saveExternalSessionFlag) != 0,
            };
        }

        bool bindState(
            sqlite3_stmt *statement,
            int column,
            const WindowState &state) {
            const auto &rect = state.rect;
            const auto &configuration = state.desktopBar;
            const auto applications = std::ranges::find(configuration.items, DesktopBarItem::RUNNING_APPLICATIONS);
            const auto dateTime = std::ranges::find(configuration.items, DesktopBarItem::DATE_TIME);
            const auto logout = std::ranges::find(configuration.items, DesktopBarItem::LOGOUT);
            const auto bar = static_cast<int>(configuration.enabled(DesktopBarItem::RUNNING_APPLICATIONS)) |
                             (static_cast<int>(configuration.enabled(DesktopBarItem::DATE_TIME)) << 1) |
                             (static_cast<int>(dateTime < applications) << 2) |
                             (static_cast<int>(!configuration.enabled(DesktopBarItem::LOGOUT)) << 3) |
                             (static_cast<int>(configuration.items.end() - logout - 1) << 4) |
                             static_cast<int>(
                                 (configuration.sessionActions.to_ulong() ^ defaultSessionActionMask)
                                 << sessionActionsOffset) |
                             (configuration.position == DesktopBarPosition::BOTTOM
                                  ? static_cast<int>(bottomDesktopBarFlag)
                                  : 0) |
                             (state.saveExternalSession ? static_cast<int>(saveExternalSessionFlag) : 0);
            return sqlite3_bind_double(statement, column, rect.x) == SQLITE_OK &&
                   sqlite3_bind_double(statement, column + 1, rect.y) == SQLITE_OK &&
                   sqlite3_bind_double(statement, column + 2, rect.width) == SQLITE_OK &&
                   sqlite3_bind_double(statement, column + 3, rect.height) == SQLITE_OK &&
                   sqlite3_bind_text(statement, column + 4, state.listView ? "list" : "icons", -1, SQLITE_STATIC) ==
                       SQLITE_OK &&
                   sqlite3_bind_double(statement, column + 5, state.zoom) == SQLITE_OK &&
                   sqlite3_bind_int(statement, column + 6, state.showHiddenFiles) == SQLITE_OK &&
                   sqlite3_bind_text64(
                       statement,
                       column + 7,
                       state.selection.data(),
                       state.selection.size(),
                       SQLITE_TRANSIENT,
                       SQLITE_UTF8) == SQLITE_OK &&
                   sqlite3_bind_double(statement, column + 8, state.scrollPosition) == SQLITE_OK &&
                   sqlite3_bind_int(statement, column + 9, state.sortColumn) == SQLITE_OK &&
                   sqlite3_bind_int(statement, column + 10, state.sortDescending) == SQLITE_OK &&
                   sqlite3_bind_text64(
                       statement,
                       column + 11,
                       state.desktopDateFormat.data(),
                       state.desktopDateFormat.size(),
                       SQLITE_TRANSIENT,
                       SQLITE_UTF8) == SQLITE_OK &&
                   sqlite3_bind_text64(
                       statement,
                       column + 12,
                       state.desktopTimeFormat.data(),
                       state.desktopTimeFormat.size(),
                       SQLITE_TRANSIENT,
                       SQLITE_UTF8) == SQLITE_OK &&
                   sqlite3_bind_int(statement, column + 13, bar) == SQLITE_OK &&
                   sqlite3_bind_double(statement, column + 14, state.directoryColumnWidths[0]) == SQLITE_OK &&
                   sqlite3_bind_double(statement, column + 15, state.directoryColumnWidths[1]) == SQLITE_OK &&
                   sqlite3_bind_double(statement, column + 16, state.directoryColumnWidths[2]) == SQLITE_OK &&
                   sqlite3_bind_double(statement, column + 17, state.directoryColumnWidths[3]) == SQLITE_OK;
        }
    }

    struct WindowStateStore::Database {
        WindowStateConnection connection{nullptr, sqlite3_close};
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> read{nullptr, sqlite3_finalize};
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> write{nullptr, sqlite3_finalize};
    };

    WindowStateStore::WindowStateStore() {
        auto storage = std::make_unique<Database>();
        storage->connection = openWindowStateDatabase();
        auto *connection = storage->connection.get();
        if (!connection) {
            return;
        }

        sqlite3_stmt *statement{};
        if (sqlite3_prepare_v2(connection, "PRAGMA user_version", -1, &statement, nullptr) != SQLITE_OK) {
            return;
        }
        storage->read.reset(statement);
        if (sqlite3_exec(connection, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) != SQLITE_OK ||
            sqlite3_step(statement) != SQLITE_ROW) {
            return;
        }
        const auto version = sqlite3_column_int(statement, 0);
        storage->read.reset();

        if (version == 0) {
            constexpr auto schema = R"sql(
                CREATE TABLE window_state (
                    kind TEXT NOT NULL,
                    key TEXT NOT NULL,
                    x REAL NOT NULL,
                    y REAL NOT NULL,
                    width REAL NOT NULL,
                    height REAL NOT NULL,
                    view TEXT NOT NULL,
                    zoom REAL NOT NULL DEFAULT 1.0,
                    PRIMARY KEY (kind, key)
                ) WITHOUT ROWID;
                CREATE TABLE session_window (
                    position INTEGER PRIMARY KEY,
                    kind TEXT NOT NULL,
                    key TEXT NOT NULL,
                    directory TEXT NOT NULL,
                    x REAL NOT NULL,
                    y REAL NOT NULL,
                    width REAL NOT NULL,
                    height REAL NOT NULL,
                    view TEXT NOT NULL,
                    zoom REAL NOT NULL DEFAULT 1.0
                );
                PRAGMA user_version = 1;
            )sql";
            if (sqlite3_exec(connection, schema, nullptr, nullptr, nullptr) != SQLITE_OK) {
                return;
            }
        }
        const auto addColumn = [connection](const char *table, const char *column, const char *definition) {
            if (sqlite3_table_column_metadata(
                    connection,
                    "main",
                    table,
                    column,
                    nullptr,
                    nullptr,
                    nullptr,
                    nullptr,
                    nullptr) == SQLITE_OK) {
                return true;
            }
            const auto alter = std::format("ALTER TABLE {} ADD COLUMN {} {}", table, column, definition);
            return sqlite3_exec(connection, alter.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK;
        };
        for (const auto *table : {"window_state", "session_window"}) {
            if (!addColumn(table, "zoom", "REAL NOT NULL DEFAULT 1.0") ||
                !addColumn(table, "show_hidden_files", "INTEGER NOT NULL DEFAULT 0") ||
                !addColumn(table, "selection", "TEXT NOT NULL DEFAULT ''") ||
                !addColumn(table, "scroll_position", "REAL NOT NULL DEFAULT 0") ||
                !addColumn(table, "sort_column", "INTEGER NOT NULL DEFAULT 0") ||
                !addColumn(table, "sort_descending", "INTEGER NOT NULL DEFAULT 0") ||
                !addColumn(table, "desktop_date_format", "TEXT NOT NULL DEFAULT ''") ||
                !addColumn(table, "desktop_time_format", "TEXT NOT NULL DEFAULT ''") ||
                !addColumn(table, "desktop_bar", "INTEGER NOT NULL DEFAULT 3") ||
                !addColumn(table, "directory_name_width", "REAL NOT NULL DEFAULT 0") ||
                !addColumn(table, "directory_type_width", "REAL NOT NULL DEFAULT 0") ||
                !addColumn(table, "directory_size_width", "REAL NOT NULL DEFAULT 0") ||
                !addColumn(table, "directory_date_width", "REAL NOT NULL DEFAULT 0")) {
                return;
            }
        }
        if (!addColumn("session_window", "focused", "INTEGER NOT NULL DEFAULT 0") ||
            sqlite3_exec(connection, "COMMIT", nullptr, nullptr, nullptr) != SQLITE_OK) {
            return;
        }

        constexpr auto
            select = "SELECT x, y, width, height, view, zoom, show_hidden_files, selection, scroll_position, "
                     "sort_column, sort_descending, desktop_date_format, desktop_time_format, desktop_bar, "
                     "directory_name_width, directory_type_width, directory_size_width, directory_date_width FROM "
                     "window_state WHERE "
                     "kind = ?1 AND key = ?2";
        if (sqlite3_prepare_v2(connection, select, -1, &statement, nullptr) != SQLITE_OK) {
            return;
        }
        storage->read.reset(statement);

        constexpr auto upsert = R"sql(
            INSERT INTO window_state (kind, key, x, y, width, height, view, zoom, show_hidden_files, selection,
                                      scroll_position, sort_column, sort_descending, desktop_date_format, desktop_time_format, desktop_bar,
                                      directory_name_width, directory_type_width, directory_size_width, directory_date_width)
            VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20)
            ON CONFLICT (kind, key) DO UPDATE SET
                x = excluded.x, y = excluded.y, width = excluded.width,
                height = excluded.height, view = excluded.view, zoom = excluded.zoom,
                show_hidden_files = excluded.show_hidden_files, selection = excluded.selection,
                scroll_position = excluded.scroll_position, sort_column = excluded.sort_column,
                sort_descending = excluded.sort_descending, desktop_date_format = excluded.desktop_date_format,
                desktop_time_format = excluded.desktop_time_format, desktop_bar = excluded.desktop_bar,
                directory_name_width = excluded.directory_name_width, directory_type_width = excluded.directory_type_width,
                directory_size_width = excluded.directory_size_width, directory_date_width = excluded.directory_date_width
            WHERE x <> excluded.x OR y <> excluded.y OR width <> excluded.width
                OR height <> excluded.height OR view <> excluded.view OR zoom <> excluded.zoom
                OR show_hidden_files <> excluded.show_hidden_files OR selection <> excluded.selection
                OR scroll_position <> excluded.scroll_position OR sort_column <> excluded.sort_column
                OR sort_descending <> excluded.sort_descending OR desktop_date_format <> excluded.desktop_date_format
                OR desktop_time_format <> excluded.desktop_time_format OR desktop_bar <> excluded.desktop_bar
                OR directory_name_width <> excluded.directory_name_width OR directory_type_width <> excluded.directory_type_width
                OR directory_size_width <> excluded.directory_size_width OR directory_date_width <> excluded.directory_date_width
        )sql";
        if (sqlite3_prepare_v2(connection, upsert, -1, &statement, nullptr) == SQLITE_OK) {
            storage->write.reset(statement);
        }
        database = std::move(storage);
    }

    WindowStateStore::~WindowStateStore() = default;

    WindowStateKey WindowStateStore::directoryKey(const std::filesystem::path &path) {
        std::error_code error;
        auto normalized = std::filesystem::absolute(path, error).lexically_normal();
        if (error) {
            return {};
        }
        if (normalized.has_relative_path() && !normalized.has_filename()) {
            normalized = normalized.parent_path();
        }
        const auto key = normalized.generic_u8string();
        return {"directory", {key.begin(), key.end()}};
    }

    std::optional<WindowState> WindowStateStore::load(const WindowStateKey &key) const {
        if (!database || key.kind.empty()) {
            return {};
        }
        auto *statement = database->read.get();
        std::optional<WindowState> state;
        if (bindKey(statement, key) && sqlite3_step(statement) == SQLITE_ROW) {
            const auto candidate = readState(statement, 0);
            if (isUsable(candidate.rect)) {
                state = candidate;
            }
        }
        sqlite3_reset(statement);
        sqlite3_clear_bindings(statement);
        return state;
    }

    bool WindowStateStore::save(
        const WindowStateKey &key,
        const WindowState &state) const {
        if (!database || !database->write || key.kind.empty() || !isUsable(state.rect)) {
            return false;
        }
        auto *statement = database->write.get();
        const auto saved = bindKey(statement, key) && bindState(statement, 3, state) &&
                           sqlite3_step(statement) == SQLITE_DONE;
        sqlite3_reset(statement);
        sqlite3_clear_bindings(statement);
        return saved;
    }

    std::optional<Point2D> WindowStateStore::loadDesktopIconPosition(const std::string &key) const {
        if (const auto state = load({"desktop_icon", key})) {
            return Point2D{state->rect.x, state->rect.y};
        }
        return {};
    }

    bool WindowStateStore::saveDesktopIconPosition(
        const std::string &key,
        Point2D position) const {
        return save({"desktop_icon", key}, {{position.x, position.y, 1.0f, 1.0f}});
    }

    std::vector<SessionWindow> WindowStateStore::loadSession() const {
        std::vector<SessionWindow> windows;
        if (!database) {
            return windows;
        }
        sqlite3_stmt *statement{};
        constexpr auto select = "SELECT kind, key, directory, x, y, width, height, view, zoom, show_hidden_files, "
                                "selection, scroll_position, sort_column, sort_descending, desktop_date_format, "
                                "desktop_time_format, desktop_bar, directory_name_width, directory_type_width, "
                                "directory_size_width, directory_date_width, focused FROM "
                                "session_window "
                                "ORDER BY position";
        if (sqlite3_prepare_v2(database->connection.get(), select, -1, &statement, nullptr) != SQLITE_OK) {
            return windows;
        }
        const std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> query{statement, sqlite3_finalize};
        int result{};
        while ((result = sqlite3_step(query.get())) == SQLITE_ROW) {
            const auto state = readState(query.get(), 3);
            if (isUsable(state.rect)) {
                const auto directory = readText(query.get(), 2);
                windows.push_back({
                    {readText(query.get(), 0), readText(query.get(), 1)},
                    std::u8string{directory.begin(), directory.end()},
                    state,
                    sqlite3_column_int(query.get(), 21) != 0,
                });
            }
        }
        if (result != SQLITE_DONE) {
            windows.clear();
        }
        return windows;
    }

    bool WindowStateStore::clearExternalSession() const {
        if (!database) {
            return false;
        }
        sqlite3_stmt *statement{};
        if (sqlite3_prepare_v2(
                database->connection.get(),
                "DELETE FROM session_window WHERE kind = ?1",
                -1,
                &statement,
                nullptr) != SQLITE_OK) {
            return false;
        }
        const std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> query{statement, sqlite3_finalize};
        return sqlite3_bind_text64(
                   query.get(),
                   1,
                   EXTERNAL_APPLICATION_SESSION_KIND.data(),
                   EXTERNAL_APPLICATION_SESSION_KIND.size(),
                   SQLITE_STATIC,
                   SQLITE_UTF8) == SQLITE_OK &&
               sqlite3_step(query.get()) == SQLITE_DONE;
    }

    bool WindowStateStore::clear() const {
        if (!database) {
            return false;
        }
        auto *connection = database->connection.get();
        if (sqlite3_exec(connection, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) != SQLITE_OK) {
            return false;
        }
        constexpr auto clearStatements = "DELETE FROM window_state; DELETE FROM session_window; COMMIT;";
        if (sqlite3_exec(connection, clearStatements, nullptr, nullptr, nullptr) != SQLITE_OK) {
            sqlite3_exec(connection, "ROLLBACK", nullptr, nullptr, nullptr);
            return false;
        }
        return true;
    }

    bool WindowStateStore::saveSession(std::span<const SessionWindow> windows) const {
        if (!database) {
            return false;
        }
        auto *connection = database->connection.get();
        sqlite3_stmt *statement{};
        constexpr auto insert = "INSERT INTO session_window (kind, key, directory, x, y, width, height, view, zoom, "
                                "show_hidden_files, selection, scroll_position, sort_column, sort_descending, "
                                "desktop_date_format, desktop_time_format, desktop_bar, directory_name_width, "
                                "directory_type_width, "
                                "directory_size_width, directory_date_width, position, focused)"
                                " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, "
                                "?18, ?19, ?20, ?21, ?22, ?23)";
        if (sqlite3_prepare_v2(connection, insert, -1, &statement, nullptr) != SQLITE_OK) {
            return false;
        }
        const std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> query{statement, sqlite3_finalize};
        if (sqlite3_exec(connection, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) != SQLITE_OK) {
            return false;
        }
        auto saved = sqlite3_exec(connection, "DELETE FROM session_window", nullptr, nullptr, nullptr) == SQLITE_OK;
        for (std::size_t index = 0; saved && index < windows.size(); ++index) {
            const auto &entry = windows[index];
            const auto &directory = entry.directory;
            auto state = entry.state;
            if (entry.identity.kind == "location") {
                const auto key = directory.empty() ? entry.identity : directoryKey(std::filesystem::path{directory});
                if (const auto stored = load(key)) {
                    state.sortColumn = stored->sortColumn;
                    state.sortDescending = stored->sortDescending;
                }
            }
            saved = bindKey(query.get(), entry.identity) &&
                    sqlite3_bind_text64(
                        query.get(),
                        3,
                        reinterpret_cast<const char *>(directory.data()),
                        directory.size(),
                        SQLITE_TRANSIENT,
                        SQLITE_UTF8) == SQLITE_OK &&
                    bindState(query.get(), 4, state) &&
                    sqlite3_bind_int64(query.get(), 22, static_cast<sqlite3_int64>(index)) == SQLITE_OK &&
                    sqlite3_bind_int(query.get(), 23, entry.focused) == SQLITE_OK &&
                    sqlite3_step(query.get()) == SQLITE_DONE;
            sqlite3_reset(query.get());
            sqlite3_clear_bindings(query.get());
        }
        if (!saved || sqlite3_exec(connection, "COMMIT", nullptr, nullptr, nullptr) != SQLITE_OK) {
            sqlite3_exec(connection, "ROLLBACK", nullptr, nullptr, nullptr);
            return false;
        }
        return true;
    }
}
