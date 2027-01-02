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

#ifdef __linux__
#include <sys/stat.h>
#endif

module etabli.app.thumbnail_cache;

import std;
import etabli.context;
import etabli.log;
import etabli.preferences_store;
import etabli.resources.image;
import etabli.resources.image_decode;
import etabli.resources.image_manager;
import etabli.resources.thumbnail_image;

namespace etabli {
    namespace {
        using Connection = std::unique_ptr<sqlite3, decltype(&sqlite3_close)>;
        using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

        Connection openCache() {
            const PreferencesStore preferences{"etabli", "thumbnails.sqlite3"};
            const auto &path = preferences.getPath();
            std::error_code error;
            if (path.empty()) {
                return {nullptr, sqlite3_close};
            }
            std::filesystem::create_directories(path.parent_path(), error);
            if (error) {
                return {nullptr, sqlite3_close};
            }
            sqlite3 *database{};
            const auto name = path.u8string();
            const auto result = sqlite3_open_v2(
                reinterpret_cast<const char *>(name.c_str()),
                &database,
                SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
                nullptr);
            Connection connection{database, sqlite3_close};
            if (result != SQLITE_OK) {
                return {nullptr, sqlite3_close};
            }
            sqlite3_busy_timeout(database, 200);
            if (sqlite3_exec(
                    database,
                    R"sql(
                CREATE TABLE IF NOT EXISTS thumbnails (
                    path TEXT PRIMARY KEY,
                    size INTEGER NOT NULL,
                    modified INTEGER NOT NULL,
                    width INTEGER NOT NULL,
                    height INTEGER NOT NULL,
                    pixels BLOB NOT NULL,
                    device INTEGER NOT NULL
                ) WITHOUT ROWID
            )sql",
                    nullptr,
                    nullptr,
                    nullptr) != SQLITE_OK) {
                return {nullptr, sqlite3_close};
            }
            return connection;
        }

        Statement prepare(
            sqlite3 *database,
            const char *sql) {
            sqlite3_stmt *statement{};
            if (database) {
                sqlite3_prepare_v2(database, sql, -1, &statement, nullptr);
            }
            return {statement, sqlite3_finalize};
        }

        void bindPath(
            sqlite3_stmt *statement,
            const std::u8string &path) {
            sqlite3_bind_text64(
                statement,
                1,
                reinterpret_cast<const char *>(path.data()),
                path.size(),
                SQLITE_TRANSIENT,
                SQLITE_UTF8);
        }

        void removeThumbnail(
            sqlite3 *database,
            const std::u8string &path) {
            const auto statement = prepare(database, "DELETE FROM thumbnails WHERE path = ?1");
            if (statement) {
                bindPath(statement.get(), path);
                sqlite3_step(statement.get());
            }
        }

        DecodedImage readThumbnail(
            sqlite3 *database,
            const std::u8string &path,
            sqlite3_int64 size,
            sqlite3_int64 modified) {
            const auto statement = prepare(database, R"sql(
                SELECT width, height, pixels FROM thumbnails WHERE path = ?1 AND size = ?2 AND modified = ?3
            )sql");
            if (statement) {
                bindPath(statement.get(), path);
                sqlite3_bind_int64(statement.get(), 2, size);
                sqlite3_bind_int64(statement.get(), 3, modified);
                if (sqlite3_step(statement.get()) == SQLITE_ROW) {
                    const auto width = static_cast<std::uint32_t>(sqlite3_column_int(statement.get(), 0));
                    const auto height = static_cast<std::uint32_t>(sqlite3_column_int(statement.get(), 1));
                    const auto *pixels = static_cast<const std::uint8_t *>(sqlite3_column_blob(statement.get(), 2));
                    const auto length = sqlite3_column_bytes(statement.get(), 2);
                    if (width > 0 && width <= thumbnailExtent && height > 0 && height <= thumbnailExtent && pixels &&
                        length == static_cast<int>(width * height * 4)) {
                        return {width, height, {pixels, pixels + length}};
                    }
                }
            }
            return {};
        }

        std::optional<sqlite3_int64> deviceAt(const std::filesystem::path &path) {
#ifdef __linux__
            struct stat metadata{};
            if (stat(path.c_str(), &metadata) != 0) {
                return std::nullopt;
            }
            return static_cast<sqlite3_int64>(metadata.st_dev);
#else
            std::error_code error;
            if (std::filesystem::is_directory(path.root_path(), error)) {
                return 0;
            }
            return std::nullopt;
#endif
        }

        void saveThumbnail(
            sqlite3 *database,
            const std::u8string &path,
            sqlite3_int64 size,
            sqlite3_int64 modified,
            const DecodedImage &image,
            sqlite3_int64 device) {
            const auto statement = prepare(
                database,
                "INSERT OR REPLACE INTO thumbnails VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)");
            if (statement) {
                bindPath(statement.get(), path);
                sqlite3_bind_int64(statement.get(), 2, size);
                sqlite3_bind_int64(statement.get(), 3, modified);
                sqlite3_bind_int(statement.get(), 4, image.width);
                sqlite3_bind_int(statement.get(), 5, image.height);
                sqlite3_bind_blob(
                    statement.get(),
                    6,
                    image.pixels.data(),
                    static_cast<int>(image.pixels.size()),
                    SQLITE_STATIC);
                sqlite3_bind_int64(statement.get(), 7, device);
                sqlite3_step(statement.get());
            }
        }

        void cleanMissing(
            sqlite3 *database,
            const std::filesystem::path &path,
            sqlite3_int64 device) {
            std::error_code error;
            const auto status = std::filesystem::status(path, error);
            if (std::filesystem::exists(status) ||
                (error && error != std::errc::no_such_file_or_directory && error != std::errc::not_a_directory)) {
                return;
            }
            for (auto parent = path.parent_path(); !parent.empty();) {
                if (std::filesystem::is_directory(parent, error)) {
                    if (deviceAt(parent) == device) {
                        removeThumbnail(database, path.generic_u8string());
                    }
                    return;
                }
                if ((error && error != std::errc::no_such_file_or_directory && error != std::errc::not_a_directory) ||
                    parent == parent.root_path()) {
                    return;
                }
                parent = parent.parent_path();
            }
        }

        void cleanPath(
            sqlite3 *database,
            const std::filesystem::path &path) {
            const auto query = prepare(database, "SELECT device FROM thumbnails WHERE path = ?1");
            if (query) {
                bindPath(query.get(), path.generic_u8string());
                if (sqlite3_step(query.get()) == SQLITE_ROW) {
                    const auto device = sqlite3_column_int64(query.get(), 0);
                    sqlite3_reset(query.get());
                    cleanMissing(database, path, device);
                }
            }
        }

        void cleanBatch(
            sqlite3 *database,
            std::u8string &cursor) {
            std::vector<std::pair<std::u8string, sqlite3_int64>> paths;
            {
                const auto query = prepare(
                    database,
                    "SELECT path, device FROM thumbnails WHERE path > ?1 ORDER BY path LIMIT 64");
                if (!query) {
                    return;
                }
                bindPath(query.get(), cursor);
                while (sqlite3_step(query.get()) == SQLITE_ROW) {
                    const auto *value = reinterpret_cast<const char8_t *>(sqlite3_column_text(query.get(), 0));
                    if (value) {
                        paths.emplace_back(value, sqlite3_column_int64(query.get(), 1));
                    }
                }
            }
            cursor = paths.size() == 64 ? paths.back().first : std::u8string{};
            for (const auto &[key, device] : paths) {
                cleanMissing(database, std::filesystem::path{key}, device);
            }
        }

        bool matchesFile(
            const std::filesystem::path &path,
            std::uintmax_t size,
            std::filesystem::file_time_type modified) {
            std::error_code error;
            if (std::filesystem::file_size(path, error) != size || error) {
                return false;
            }
            return std::filesystem::last_write_time(path, error) == modified && !error;
        }
    }

    ThumbnailCache::ThumbnailCache() : worker{[this](std::stop_token stop) { run(stop); }} {}
    ThumbnailCache::~ThumbnailCache() = default;

    void ThumbnailCache::clean(const std::filesystem::path &path) {
        const auto key = path.lexically_normal();
        if (const auto found = entries.find(key); found != entries.end()) {
            recent.erase(found->second);
            entries.erase(found);
        }
        {
            const auto lock = std::lock_guard{mutex};
            cleanup.insert(key);
        }
        wake.notify_one();
    }

    std::shared_ptr<const Image> ThumbnailCache::get(
        const std::filesystem::path &path,
        std::uintmax_t size,
        std::filesystem::file_time_type modified) {
        const auto key = path.lexically_normal();
        auto found = entries.find(key);
        if (found != entries.end() && ((*found->second)->size != size || (*found->second)->modified != modified)) {
            recent.erase(found->second);
            entries.erase(found);
            found = entries.end();
        }
        if (found == entries.end()) {
            auto entry = std::make_shared<Entry>(key, size, modified);
            recent.push_front(entry);
            entries.emplace(key, recent.begin());
            constexpr std::size_t capacity = 512;
            if (recent.size() > capacity) {
                entries.erase(recent.back()->path);
                recent.pop_back();
            }
            {
                const auto lock = std::lock_guard{mutex};
                jobs.emplace_back(entry);
            }
            wake.notify_one();
            return {};
        }
        recent.splice(recent.begin(), recent, found->second);
        auto &entry = *recent.front();
        if (entry.pending.valid() && entry.pending.wait_for(std::chrono::seconds{0}) == std::future_status::ready) {
            try {
                auto pixels = entry.pending.get();
                if (!pixels.pixels.empty()) {
                    entry.image = ctx().images.create(pixels, "Directory thumbnail");
                }
            } catch (const std::exception &error) {
                Log::warning("Could not display directory thumbnail: ", error.what());
            }
        }
        return entry.image;
    }

    void ThumbnailCache::run(std::stop_token stop) {
        Connection database{nullptr, sqlite3_close};
        try {
            database = openCache();
        } catch (const std::exception &error) {
            Log::warning("Could not open directory thumbnail cache: ", error.what());
        }
        if (!database) {
            Log::warning("Directory thumbnail cache is unavailable");
        }
        std::u8string cursor;
        using Clock = std::chrono::steady_clock;
        auto nextCleanup = Clock::now();
        while (!stop.stop_requested()) {
            if (Clock::now() >= nextCleanup) {
                cleanBatch(database.get(), cursor);
                nextCleanup = Clock::now() + (cursor.empty() ? std::chrono::seconds{30} : std::chrono::seconds{2});
            }

            std::shared_ptr<Entry> entry;
            std::set<std::filesystem::path> paths;
            {
                auto lock = std::unique_lock{mutex};
                wake.wait_until(lock, stop, nextCleanup, [this] { return !jobs.empty() || !cleanup.empty(); });
                if (stop.stop_requested()) {
                    return;
                }
                paths.swap(cleanup);
                if (!jobs.empty()) {
                    entry = jobs.front().lock();
                    jobs.pop_front();
                }
            }
            for (const auto &path : paths) {
                cleanPath(database.get(), path);
            }
            if (!entry) {
                continue;
            }

            DecodedImage image{};
            try {
                if (matchesFile(entry->path, entry->size, entry->modified)) {
                    const auto key = entry->path.generic_u8string();
                    const auto size = static_cast<sqlite3_int64>(entry->size);
                    const auto modified = static_cast<sqlite3_int64>(entry->modified.time_since_epoch().count());
                    image = readThumbnail(database.get(), key, size, modified);
                    if (image.pixels.empty()) {
                        removeThumbnail(database.get(), key);
                        image = createThumbnail(entry->path);
                        if (!image.pixels.empty() && matchesFile(entry->path, entry->size, entry->modified)) {
                            if (const auto device = deviceAt(entry->path)) {
                                saveThumbnail(database.get(), key, size, modified, image, *device);
                            }
                        } else {
                            image = {};
                        }
                    }
                }
            } catch (const std::exception &error) {
                Log::warning("Could not generate directory thumbnail: ", error.what());
            }
            entry->result.set_value(std::move(image));
        }
    }
}
