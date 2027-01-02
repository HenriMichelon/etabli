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

module etabli.edit.local_history;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.event_manager;
import etabli.locale;
import etabli.log;

namespace etabli::edit {
    namespace {
        namespace fs = std::filesystem;

        std::string utf8(const fs::path &path) {
            const auto value = path.generic_u8string();
            return {value.begin(), value.end()};
        }

        fs::path fromUtf8(const std::string &value) { return fs::path{std::u8string{value.begin(), value.end()}}; }

        fs::path historyDirectory(const fs::path &root) { return root / ".edit" / "local-history"; }

        bool within(
            const fs::path &path,
            const fs::path &parent) {
            const auto relative = path.lexically_relative(parent);
            return !relative.empty() && *relative.begin() != "..";
        }

        fs::path existingSnapshot(const fs::path &path) {
            std::error_code error;
            return fs::is_regular_file(path, error) ? path : fs::path{};
        }

        void copyContents(
            const fs::path &source,
            const fs::path &destination) {
            std::ifstream input;
            input.exceptions(std::ios::failbit | std::ios::badbit);
            input.open(source, std::ios::binary);
            std::ofstream output;
            output.exceptions(std::ios::failbit | std::ios::badbit);
            output.open(destination, std::ios::binary);
            std::array<char, 64 * 1024> buffer;
            input.exceptions(std::ios::badbit);
            while (input.read(buffer.data(), buffer.size()) || input.gcount() > 0) {
                output.write(buffer.data(), input.gcount());
            }
            output.close();
        }

        void reportHistoryError(const std::exception &error) {
            ctx().events.push(LOG_MESSAGE, {LogLevel::ERROR, _T("local_history_error") + error.what()});
        }

    }

    LocalHistory::LocalHistory(
        const fs::path &root,
        const fs::path &path,
        LocalHistoryAction action,
        const fs::path &previousPath,
        std::optional<std::string_view> previousContents)
        : path{path} {
        const auto time = std::chrono::time_point_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now())
                              .time_since_epoch()
                              .count();
        const auto history = historyDirectory(root);
        fs::create_directories(history);
        for (std::size_t suffix = 0;; ++suffix) {
            const auto candidate = history / (std::to_string(time) + "_" + std::to_string(suffix));
            if (fs::create_directory(candidate)) {
                storage = candidate;
                break;
            }
        }
        try {
            if (fs::is_regular_file(fs::symlink_status(path))) {
                copyContents(path, storage / "snapshot");
            }
            if (previousContents) {
                std::ofstream previous;
                previous.exceptions(std::ios::failbit | std::ios::badbit);
                previous.open(storage / "previous", std::ios::binary);
                previous.write(previousContents->data(), static_cast<std::streamsize>(previousContents->size()));
                previous.close();
            }
            std::ofstream metadata;
            metadata.exceptions(std::ios::failbit | std::ios::badbit);
            metadata.open(storage / "pending", std::ios::binary);
            metadata << time << ' ' << static_cast<int>(action) << ' '
                     << std::quoted(utf8(path.lexically_relative(root))) << ' '
                     << std::quoted(
                            previousPath.empty() ? std::string{}
                                                 : utf8(previousPath.lexically_normal().lexically_relative(root)));
            metadata.close();
        } catch (...) {
            discard();
            throw;
        }
    }

    LocalHistory::~LocalHistory() { discard(); }

    void LocalHistory::commit() {
        const auto directory = std::exchange(storage, {});
        fs::rename(directory / "pending", directory / "entry");
    }

    void LocalHistory::discard() {
        if (!storage.empty()) {
            std::error_code error;
            fs::remove_all(storage, error);
        }
    }

    bool LocalHistory::contains(
        const fs::path &root,
        const fs::path &path) {
        if (root.empty() || !root.is_absolute() || !path.is_absolute()) {
            return false;
        }
        const auto normalized = path.lexically_normal();
        const auto project = root.lexically_normal();
        return within(normalized, project) && !within(normalized, project / ".edit");
    }

    void LocalHistory::record(
        const fs::path &root,
        const fs::path &path,
        const LocalHistoryAction action,
        const fs::path &previousPath,
        const std::optional<std::string_view> previousContents) {
        if (!contains(root, path)) {
            return;
        }
        try {
            LocalHistory entry{root, path.lexically_normal(), action, previousPath, previousContents};
            entry.commit();
        } catch (const std::exception &error) {
            reportHistoryError(error);
        }
    }

    void LocalHistory::remove(
        const fs::path &root,
        const fs::path &path,
        std::error_code &error) {
        if (!contains(root, path)) {
            fs::remove_all(path, error);
            return;
        }
        const auto destroy = [](LocalHistory *entry) { delete entry; };
        std::vector<std::unique_ptr<LocalHistory, decltype(destroy)>> entries;
        try {
            const auto stage = [&](const fs::path &entry) {
                auto snapshot = std::unique_ptr<LocalHistory, decltype(destroy)>{
                    new LocalHistory{root, entry.lexically_normal(), LocalHistoryAction::REMOVED, {}, std::nullopt},
                    destroy};
                entries.push_back(std::move(snapshot));
            };
            const auto status = fs::symlink_status(path);
            if (!fs::exists(status)) {
                return;
            }
            stage(path);
            if (fs::is_directory(status)) {
                for (const auto &entry : fs::recursive_directory_iterator{path}) {
                    stage(entry.path());
                }
            }
        } catch (const fs::filesystem_error &failure) {
            error = failure.code();
            return;
        } catch (const std::exception &failure) {
            reportHistoryError(failure);
            error = std::make_error_code(std::errc::io_error);
            return;
        }
        fs::remove_all(path, error);
        for (const auto &entry : entries) {
            std::error_code statusError;
            if (error && fs::symlink_status(entry->path, statusError).type() != fs::file_type::not_found) {
                continue;
            }
            try {
                entry->commit();
            } catch (const std::exception &failure) {
                reportHistoryError(failure);
            }
        }
    }

    std::string LocalHistory::restore(
        const fs::path &root,
        const fs::path &path,
        const fs::path &snapshot) {
        try {
            const auto target = path.lexically_normal();
            if (!contains(root, target)) {
                return _T("local_history_restore_invalid");
            }
            const auto relative = target.lexically_relative(root);
            const auto versions = read(root, target, false);
            const auto known = std::ranges::any_of(versions, [&](const auto &entry) {
                return entry.path == relative && (entry.snapshot == snapshot || entry.previousSnapshot == snapshot);
            });
            if (snapshot.empty() || !known ||
                fs::weakly_canonical(target.parent_path()) != (fs::canonical(root) / relative).parent_path()) {
                return _T("local_history_restore_invalid");
            }
            const auto status = fs::symlink_status(target);
            if (status.type() != fs::file_type::not_found && !fs::is_regular_file(status)) {
                return _T("local_history_restore_invalid");
            }

            LocalHistory entry{root, target, LocalHistoryAction::RESTORED, {}, std::nullopt};
            if (fs::is_regular_file(status)) {
                fs::rename(entry.storage / "snapshot", entry.storage / "previous");
            }
            copyContents(snapshot, entry.storage / "snapshot");

            const auto parent = target.parent_path();
            fs::create_directories(parent);
            const auto staging = parent / (".edit-restore-" + entry.storage.filename().string());
            if (!fs::create_directory(staging)) {
                return _T("local_history_restore_invalid");
            }
            const auto replacement = staging / "content";
            try {
                copyContents(entry.storage / "snapshot", replacement);
                if (fs::is_regular_file(status)) {
                    fs::permissions(replacement, status.permissions());
                }
                fs::rename(replacement, target);
            } catch (...) {
                std::error_code cleanupError;
                fs::remove_all(staging, cleanupError);
                throw;
            }
            std::error_code cleanupError;
            fs::remove(staging, cleanupError);
            try {
                entry.commit();
            } catch (const std::exception &failure) {
                reportHistoryError(failure);
            }
            return {};
        } catch (const std::exception &failure) {
            return failure.what();
        }
    }

    std::vector<LocalHistoryEntry> LocalHistory::read(
        const fs::path &root,
        const fs::path &path,
        const bool directory) {
        std::vector<LocalHistoryEntry> entries;
        if (!contains(root, path)) {
            return entries;
        }
        const auto target = path.lexically_normal().lexically_relative(root);
        const auto matches = [&](const fs::path &candidate) {
            return !candidate.empty() && (candidate == target || (directory && within(candidate, target)));
        };
        std::error_code error;
        for (auto entry = fs::directory_iterator{historyDirectory(root), error};
             !error && entry != fs::directory_iterator{};
             entry.increment(error)) {
            std::ifstream metadata{entry->path() / "entry", std::ios::binary};
            std::chrono::nanoseconds::rep time{};
            int action{};
            std::string current;
            std::string previous;
            if (!(metadata >> time >> action >> std::quoted(current) >> std::quoted(previous)) ||
                action < static_cast<int>(LocalHistoryAction::CREATED) ||
                action > static_cast<int>(LocalHistoryAction::RESTORED)) {
                continue;
            }
            const auto currentPath = fromUtf8(current);
            const auto previousPath = fromUtf8(previous);
            if (matches(currentPath) || matches(previousPath)) {
                entries.push_back(
                    {std::chrono::sys_time<std::chrono::nanoseconds>{std::chrono::nanoseconds{time}},
                     static_cast<LocalHistoryAction>(action),
                     currentPath,
                     previousPath,
                     existingSnapshot(entry->path() / "snapshot"),
                     existingSnapshot(entry->path() / "previous")});
            }
        }
        std::ranges::sort(entries, std::ranges::greater{}, &LocalHistoryEntry::time);
        return entries;
    }
}
