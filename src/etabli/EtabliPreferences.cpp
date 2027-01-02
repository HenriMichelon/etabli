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

module etabli.app.preferences;

import std;
import etabli.json;
import etabli.preferences_store;

namespace etabli {
    std::vector<std::string> EtabliPreferences::getApplicationFavorites() const {
        const auto document = store.load();
        const auto list = document.getRoot()["applicationFavorites"];
        std::vector<std::string> favorites;
        if (list.isArray()) {
            for (std::size_t index = 0; index < list.getSize(); ++index) {
                auto id = list[index].getString();
                if (!id.empty() && !std::ranges::contains(favorites, id)) {
                    favorites.push_back(std::move(id));
                }
            }
        }
        return favorites;
    }

    void EtabliPreferences::setApplicationFavorites(const std::vector<std::string> &favorites) const {
        store.update([&](const JsonValue &root) {
            const auto list = root.setArray("applicationFavorites");
            for (const auto &id : favorites) {
                list.add(id);
            }
        });
    }

    std::filesystem::path EtabliPreferences::getScreenshotDirectory() const {
        const auto document = store.load();
        const auto path = document.getRoot()["screenshot"].getString("lastDirectory", "");
        return std::filesystem::u8path(path);
    }

    void EtabliPreferences::setScreenshotDirectory(const std::filesystem::path &directory) const {
        const auto path = directory.u8string();
        store.update([&](const JsonValue &root) {
            root.setObject("screenshot").set("lastDirectory", std::string{path.begin(), path.end()});
        });
    }

    std::map<
        std::string,
        std::string>
    EtabliPreferences::getShortcuts() const {
        const auto document = store.load();
        const auto keymap = document.getRoot()["keymap"];
        std::map<std::string, std::string> shortcuts;
        if (keymap.isObject()) {
            for (const auto &key : keymap.getKeys()) {
                const auto value = keymap[key];
                if (value.isString()) {
                    shortcuts.emplace(key, value.getString());
                }
            }
        }
        return shortcuts;
    }

    void EtabliPreferences::setShortcuts(
        const std::map<
            std::string,
            std::string> &shortcuts) const {
        store.update([&](const JsonValue &root) {
            auto keymap = root["keymap"];
            if (!keymap.isObject()) {
                keymap = root.setObject("keymap");
            }
            for (const auto &[id, binding] : shortcuts) {
                keymap.set(id, binding);
            }
        });
    }

    std::map<
        std::string,
        bool>
    EtabliPreferences::getVolumeVisibility() const {
        const auto document = store.load();
        const auto values = document.getRoot()["volumeVisibility"];
        std::map<std::string, bool> visibility;
        if (values.isObject()) {
            for (const auto &id : values.getKeys()) {
                visibility.emplace(id, values[id].getBoolean());
            }
        }
        return visibility;
    }

    void EtabliPreferences::setVolumeVisibility(
        const std::string &id,
        bool visible) const {
        store.update([&](const JsonValue &root) {
            auto values = root["volumeVisibility"];
            if (!values.isObject()) {
                values = root.setObject("volumeVisibility");
            }
            values.set(id, visible);
        });
    }

    bool EtabliPreferences::getOpenOnDoubleClick() const {
        const auto document = store.load();
        return document.getRoot()["openOnDoubleClick"].getBoolean();
    }

    void EtabliPreferences::setOpenOnDoubleClick(bool enabled) const {
        store.update([&](const JsonValue &root) { root.set("openOnDoubleClick", enabled); });
    }

    std::map<
        std::string,
        std::string>
    EtabliPreferences::getDefaultApplications() const {
        const auto document = store.load();
        const auto values = document.getRoot()["defaultApplications"];
        std::map<std::string, std::string> applications;
        if (values.isObject()) {
            for (const auto &key : values.getKeys()) {
                auto id = values.getString(key, "");
                if (!id.empty()) {
                    applications.emplace(key, std::move(id));
                }
            }
        }
        return applications;
    }

    std::string EtabliPreferences::getDefaultApplication(const std::string &type) const {
        const auto document = store.load();
        return document.getRoot()["defaultApplications"].getString(type, "");
    }

    void EtabliPreferences::setDefaultApplication(
        const std::string &type,
        const std::string &application) const {
        store.update([&](const JsonValue &root) {
            auto values = root["defaultApplications"];
            if (!values.isObject()) {
                values = root.setObject("defaultApplications");
            }
            values.set(type, application);
        });
    }

    PreferencesStore EtabliPreferences::getFileChooserStore() const { return store; }
}
