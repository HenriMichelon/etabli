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

export module etabli.common_preferences;

import std;
import etabli.preferences_store;

export namespace etabli {
    class CommonPreferences {
    public:
        std::string getLanguage() const;
        void setLanguage(const std::string &language) const;
        std::string getTheme() const;
        void setTheme(const std::string &theme) const;
        std::string getEtabliIconTheme() const;
        void setEtabliIconTheme(const std::string &theme) const;
        std::string getEtabliCursorTheme() const;
        void setEtabliCursorTheme(const std::string &theme) const;
        std::filesystem::path getPath() const;

    private:
        PreferencesStore store{"etabli", "common.json"};
    };
}
