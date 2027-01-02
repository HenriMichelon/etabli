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


/*
 * GNU LGPL v3 with Non-AI Restrictions
 * Copyright (c) 2024-present, Henri Michelon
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

module etabli.directory_watcher;

import std;

namespace etabli {

    void DirectoryWatcher::setIgnoredPaths(const std::vector<std::string> &lines) {
        IgnoreRules replacement{lines};
        std::lock_guard lock{mutex};
        ignores = std::move(replacement);
        ++generation;
        pending.clear();
        needsRescan = true;
        firstChange = lastChange = std::chrono::steady_clock::now();
    }

    std::size_t DirectoryWatcher::configurationGeneration() const {
        std::lock_guard lock{mutex};
        return generation;
    }

    bool DirectoryWatcher::isIgnored(
        const std::string &path,
        bool directory) const {
        std::lock_guard lock{mutex};
        return isIgnoredLocked(path, directory);
    }

    bool DirectoryWatcher::isIgnoredLocked(
        const std::string &path,
        bool directory) const {
        if (std::ranges::find(options.alwaysInclude, path) != options.alwaysInclude.end()) {
            return false;
        }
        if (directory && std::ranges::any_of(options.alwaysInclude, [&](const auto &included) {
                return included.starts_with(path + "/");
            })) {
            return false;
        }
        return ignores.isIgnored(path, directory);
    }

    void DirectoryWatcher::record(
        const std::string &path,
        uint32 kinds,
        bool directory) {
        std::lock_guard lock{mutex};
        if (isIgnoredLocked(path, directory)) {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (pending.empty() && !needsRescan) {
            firstChange = now;
        }
        lastChange = now;
        if (pending.size() >= 8192) {
            pending.clear();
            needsRescan = true;
        }
        if (needsRescan && std::ranges::find(options.alwaysInclude, path) == options.alwaysInclude.end()) {
            return;
        }
        auto &change = pending[path];
        change.path = path;
        change.kinds |= kinds;
        change.directory |= directory;
    }

    void DirectoryWatcher::rescan() {
        std::lock_guard lock{mutex};
        if (pending.empty() && !needsRescan) {
            firstChange = std::chrono::steady_clock::now();
        }
        lastChange = std::chrono::steady_clock::now();
        needsRescan = true;
    }

    std::optional<DirectoryWatcher::Batch> DirectoryWatcher::takeChanges() {
        std::lock_guard lock{mutex};
        if (!configurationReady() || (pending.empty() && !needsRescan)) {
            return {};
        }
        const auto now = std::chrono::steady_clock::now();
        if (now - lastChange < std::chrono::milliseconds{options.debounceMs} &&
            now - firstChange < std::chrono::milliseconds{500}) {
            return {};
        }
        Batch batch{.root = directoryPath, .rescan = needsRescan, .generation = generation};
        batch.changes.reserve(pending.size());
        for (auto &[path, change] : pending) {
            batch.changes.push_back(std::move(change));
        }
        pending.clear();
        needsRescan = false;
        return batch;
    }
}
