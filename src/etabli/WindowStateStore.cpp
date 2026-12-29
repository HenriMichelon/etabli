module;

#include <sqlite3.h>

module etabli.app.window_state_store;

import std;
import etabli.geometry_2d;
import etabli.preferences_store;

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
    }

    struct WindowStateStore::Database {
        std::unique_ptr<sqlite3, decltype(&sqlite3_close)> connection{nullptr, sqlite3_close};
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> read{nullptr, sqlite3_finalize};
        std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> write{nullptr, sqlite3_finalize};
    };

    WindowStateStore::WindowStateStore() {
        const PreferencesStore preferences{"etabli", "window-state.sqlite3"};
        const auto &path = preferences.getPath();
        if (path.empty()) {
            return;
        }
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) {
            return;
        }

        auto storage = std::make_unique<Database>();
        sqlite3 *connection{};
        const auto filename = path.u8string();
        const auto opened = sqlite3_open_v2(
            reinterpret_cast<const char *>(filename.c_str()),
            &connection,
            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
            nullptr);
        storage->connection.reset(connection);
        if (opened != SQLITE_OK) {
            return;
        }
        sqlite3_busy_timeout(connection, 20);

        sqlite3_stmt *statement{};
        if (sqlite3_prepare_v2(connection, "PRAGMA user_version", -1, &statement, nullptr) != SQLITE_OK) {
            return;
        }
        storage->read.reset(statement);
        if (sqlite3_step(statement) != SQLITE_ROW) {
            return;
        }
        auto version = sqlite3_column_int(statement, 0);
        sqlite3_reset(statement);

        if (version == 0) {
            if (sqlite3_exec(connection, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) != SQLITE_OK ||
                sqlite3_step(statement) != SQLITE_ROW) {
                return;
            }
            version = sqlite3_column_int(statement, 0);
            sqlite3_reset(statement);

            constexpr auto schema = R"sql(
                CREATE TABLE window_state (
                    kind TEXT NOT NULL,
                    key TEXT NOT NULL,
                    x REAL NOT NULL,
                    y REAL NOT NULL,
                    width REAL NOT NULL,
                    height REAL NOT NULL,
                    view TEXT NOT NULL,
                    PRIMARY KEY (kind, key)
                ) WITHOUT ROWID;
                PRAGMA user_version = 1;
            )sql";
            if ((version == 0 && sqlite3_exec(connection, schema, nullptr, nullptr, nullptr) != SQLITE_OK) ||
                sqlite3_exec(connection, "COMMIT", nullptr, nullptr, nullptr) != SQLITE_OK) {
                return;
            }
        }
        storage->read.reset();

        constexpr auto select = "SELECT x, y, width, height, view FROM window_state WHERE kind = ?1 AND key = ?2";
        if (sqlite3_prepare_v2(connection, select, -1, &statement, nullptr) != SQLITE_OK) {
            return;
        }
        storage->read.reset(statement);

        constexpr auto upsert = R"sql(
            INSERT INTO window_state (kind, key, x, y, width, height, view)
            VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)
            ON CONFLICT (kind, key) DO UPDATE SET
                x = excluded.x, y = excluded.y, width = excluded.width,
                height = excluded.height, view = excluded.view
            WHERE x <> excluded.x OR y <> excluded.y OR width <> excluded.width
                OR height <> excluded.height OR view <> excluded.view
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
            const Rect rect{
                static_cast<float>(sqlite3_column_double(statement, 0)),
                static_cast<float>(sqlite3_column_double(statement, 1)),
                static_cast<float>(sqlite3_column_double(statement, 2)),
                static_cast<float>(sqlite3_column_double(statement, 3)),
            };
            const auto view = sqlite3_column_text(statement, 4);
            if (isUsable(rect)) {
                state = WindowState{rect, view && std::string_view{reinterpret_cast<const char *>(view)} == "list"};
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
        const auto &rect = state.rect;
        const auto saved = bindKey(statement, key) && sqlite3_bind_double(statement, 3, rect.x) == SQLITE_OK &&
                           sqlite3_bind_double(statement, 4, rect.y) == SQLITE_OK &&
                           sqlite3_bind_double(statement, 5, rect.width) == SQLITE_OK &&
                           sqlite3_bind_double(statement, 6, rect.height) == SQLITE_OK &&
                           sqlite3_bind_text(statement, 7, state.listView ? "list" : "icons", -1, SQLITE_STATIC) ==
                               SQLITE_OK &&
                           sqlite3_step(statement) == SQLITE_DONE;
        sqlite3_reset(statement);
        sqlite3_clear_bindings(statement);
        return saved;
    }
}
