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

export module etabli.app.preferences;

import std;
import etabli.preferences_store;

export namespace etabli {
    class EtabliPreferences {
    public:
        std::vector<std::string> getApplicationFavorites() const;
        void setApplicationFavorites(const std::vector<std::string> &favorites) const;
        std::filesystem::path getScreenshotDirectory() const;
        void setScreenshotDirectory(const std::filesystem::path &directory) const;
        std::map<
            std::string,
            std::string>
        getShortcuts() const;
        void setShortcuts(
            const std::map<
                std::string,
                std::string> &shortcuts) const;
        std::map<
            std::string,
            bool>
        getVolumeVisibility() const;
        void setVolumeVisibility(
            const std::string &id,
            bool visible) const;
        bool getOpenOnDoubleClick() const;
        void setOpenOnDoubleClick(bool enabled) const;
        std::map<
            std::string,
            std::string>
        getDefaultApplications() const;
        std::string getDefaultApplication(const std::string &type) const;
        void setDefaultApplication(
            const std::string &type,
            const std::string &application) const;
        PreferencesStore getFileChooserStore() const;

    private:
        PreferencesStore store{"etabli", "preferences.json"};
    };
}
