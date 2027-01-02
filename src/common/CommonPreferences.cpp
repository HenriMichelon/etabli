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

module etabli.common_preferences;

import std;
import etabli.json;
import etabli.preferences_store;

namespace etabli {
    std::string CommonPreferences::getLanguage() const {
        const auto document = store.load();
        return document.getRoot().getString("language", "auto");
    }

    void CommonPreferences::setLanguage(const std::string &language) const {
        store.update([&](const JsonValue &root) { root.set("language", language); });
    }

    std::string CommonPreferences::getTheme() const {
        const auto document = store.load();
        return document.getRoot().getString("theme", "etabli3d");
    }

    void CommonPreferences::setTheme(const std::string &theme) const {
        store.update([&](const JsonValue &root) { root.set("theme", theme); });
    }

    std::string CommonPreferences::getEtabliIconTheme() const {
        const auto document = store.load();
        return document.getRoot().getString("etabliIconTheme", "");
    }

    void CommonPreferences::setEtabliIconTheme(const std::string &theme) const {
        store.update([&](const JsonValue &root) { root.set("etabliIconTheme", theme); });
    }

    std::string CommonPreferences::getEtabliCursorTheme() const {
        const auto document = store.load();
        return document.getRoot().getString("etabliCursorTheme", "");
    }

    void CommonPreferences::setEtabliCursorTheme(const std::string &theme) const {
        store.update([&](const JsonValue &root) { root.set("etabliCursorTheme", theme); });
    }

    std::filesystem::path CommonPreferences::getPath() const { return store.getPath(); }
}
