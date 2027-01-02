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

module etabli.window_state_database;

import std;
import etabli.preferences_store;

namespace etabli {
    namespace {
        using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

        Statement prepare(
            sqlite3 *connection,
            const char *sql) {
            sqlite3_stmt *statement{};
            if (sqlite3_prepare_v2(connection, sql, -1, &statement, nullptr) != SQLITE_OK) {
                return {nullptr, sqlite3_finalize};
            }
            return {statement, sqlite3_finalize};
        }

        bool bindDirectory(
            sqlite3_stmt *statement,
            const std::filesystem::path &directory) {
            std::error_code error;
            const auto canonical = std::filesystem::weakly_canonical(directory, error);
            const auto path = (error ? directory.lexically_normal() : canonical).u8string();
            return sqlite3_bind_text64(
                       statement,
                       1,
                       reinterpret_cast<const char *>(path.data()),
                       path.size(),
                       SQLITE_TRANSIENT,
                       SQLITE_UTF8) == SQLITE_OK;
        }
    }

    WindowStateConnection openWindowStateDatabase() {
        const PreferencesStore preferences{"etabli", "window-state.sqlite3"};
        const auto &path = preferences.getPath();
        if (path.empty()) {
            return {nullptr, sqlite3_close};
        }
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) {
            return {nullptr, sqlite3_close};
        }

        sqlite3 *connection{};
        const auto filename = path.u8string();
        const auto opened = sqlite3_open_v2(
            reinterpret_cast<const char *>(filename.c_str()),
            &connection,
            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
            nullptr);
        WindowStateConnection storage{connection, sqlite3_close};
        if (opened != SQLITE_OK) {
            return {nullptr, sqlite3_close};
        }
        sqlite3_busy_timeout(connection, 20);
        return storage;
    }

    std::optional<std::pair<
        int,
        bool>>
    loadDirectorySort(const std::filesystem::path &directory) {
        const auto connection = openWindowStateDatabase();
        if (!connection) {
            return {};
        }
        const auto query = prepare(
            connection.get(),
            "SELECT sort_column, descending FROM directory_sort WHERE path = ?1");
        if (!query || !bindDirectory(query.get(), directory) || sqlite3_step(query.get()) != SQLITE_ROW) {
            return {};
        }
        const auto column = std::clamp<sqlite3_int64>(sqlite3_column_int64(query.get(), 0), 0, 3);
        return std::pair{static_cast<int>(column), sqlite3_column_int(query.get(), 1) != 0};
    }

    bool saveDirectorySort(
        const std::filesystem::path &directory,
        int column,
        bool descending) {
        const auto connection = openWindowStateDatabase();
        constexpr auto schema = R"sql(
            CREATE TABLE IF NOT EXISTS directory_sort (
                path TEXT NOT NULL PRIMARY KEY,
                sort_column INTEGER NOT NULL,
                descending INTEGER NOT NULL
            ) WITHOUT ROWID
        )sql";
        if (!connection || sqlite3_exec(connection.get(), schema, nullptr, nullptr, nullptr) != SQLITE_OK) {
            return false;
        }
        constexpr auto upsert = R"sql(
            INSERT INTO directory_sort (path, sort_column, descending) VALUES (?1, ?2, ?3)
            ON CONFLICT (path) DO UPDATE SET sort_column = excluded.sort_column, descending = excluded.descending
        )sql";
        const auto query = prepare(connection.get(), upsert);
        return query && bindDirectory(query.get(), directory) &&
               sqlite3_bind_int(query.get(), 2, column) == SQLITE_OK &&
               sqlite3_bind_int(query.get(), 3, descending) == SQLITE_OK && sqlite3_step(query.get()) == SQLITE_DONE;
    }
}
