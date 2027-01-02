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

module etabli.edit.rest.history;

import std;
import etabli.json;
import etabli.preferences_store;

namespace etabli::edit {
    namespace {
        const PreferencesStore store{"etabli-edit", "rest-history.json"};
        std::mutex historyMutex;
        constexpr std::size_t historyLimit = 200;

        std::vector<RestHistoryEntry> loadHistory() {
            const auto document = store.load();
            std::vector<RestHistoryEntry> entries;
            for (const auto &item : document.getRoot()["entries"].getValues()) {
                const auto path = item.getString("path", {});
                const auto line = item.getInteger("line", 0);
                if (path.empty() || line < 1) {
                    continue;
                }
                entries.push_back({
                    std::filesystem::path{std::u8string{path.begin(), path.end()}},
                    static_cast<std::size_t>(line),
                    item.getString("time", {}),
                    item.getString("method", {}),
                    item.getString("url", {}),
                    static_cast<long>(item.getInteger("status", 0)),
                });
            }
            return entries;
        }
    }

    std::vector<RestHistoryEntry> readRestHistory(const std::filesystem::path &root) {
        const std::scoped_lock lock{historyMutex};
        auto entries = loadHistory();
        std::erase_if(entries, [&root](const RestHistoryEntry &entry) {
            const auto relative = entry.path.lexically_relative(root);
            return relative.empty() || *relative.begin() == "..";
        });
        return entries;
    }

    void appendRestHistory(const std::vector<RestHistoryEntry> &added) {
        if (added.empty()) {
            return;
        }
        const std::scoped_lock lock{historyMutex};
        auto entries = loadHistory();
        entries.insert(entries.end(), added.begin(), added.end());
        JsonDocument document;
        const auto array = document.getRoot().setArray("entries");
        for (const auto &entry : entries | std::views::reverse | std::views::take(historyLimit) | std::views::reverse) {
            const auto item = array.addObject();
            const auto path = entry.path.generic_u8string();
            item.set("path", std::string{path.begin(), path.end()});
            item.set("line", entry.line);
            item.set("time", entry.timestamp);
            item.set("method", entry.method);
            item.set("url", entry.url);
            item.set("status", entry.status);
        }
        store.save(document);
    }
}
