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

export module etabli.edit.local_history;

import std;

export namespace etabli::edit {
    enum class LocalHistoryAction { CREATED, MODIFIED, REMOVED, RENAMED, RESTORED };

    struct LocalHistoryEntry {
        std::chrono::sys_time<std::chrono::nanoseconds> time;
        LocalHistoryAction action;
        std::filesystem::path path;
        std::filesystem::path previousPath;
        std::filesystem::path snapshot;
        std::filesystem::path previousSnapshot;
    };

    class LocalHistory {
    public:
        static bool contains(
            const std::filesystem::path &root,
            const std::filesystem::path &path);
        static void record(
            const std::filesystem::path &root,
            const std::filesystem::path &path,
            LocalHistoryAction action,
            const std::filesystem::path &previousPath = {},
            std::optional<std::string_view> previousContents = {});
        static void remove(
            const std::filesystem::path &root,
            const std::filesystem::path &path,
            std::error_code &error);
        static std::string restore(
            const std::filesystem::path &root,
            const std::filesystem::path &path,
            const std::filesystem::path &snapshot);
        static std::vector<LocalHistoryEntry> read(
            const std::filesystem::path &root,
            const std::filesystem::path &path,
            bool directory);

    private:
        const std::filesystem::path path;
        std::filesystem::path storage;

        LocalHistory(
            const std::filesystem::path &root,
            const std::filesystem::path &path,
            LocalHistoryAction action,
            const std::filesystem::path &previousPath,
            std::optional<std::string_view> previousContents);
        LocalHistory(const LocalHistory &) = delete;
        LocalHistory &operator=(const LocalHistory &) = delete;
        ~LocalHistory();

        void commit();
        void discard();
    };
}
