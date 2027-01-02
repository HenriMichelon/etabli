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

export module etabli.preferences_store;

import std;
import etabli.json;

export namespace etabli {
    class PreferencesStore {
    public:
        PreferencesStore(
            const std::filesystem::path &application,
            const std::filesystem::path &fileName);

        const std::filesystem::path &getPath() const { return path; }
        JsonDocument load() const;
        void save(const JsonDocument &document) const;
        void update(const std::function<void(const JsonValue &)> &change) const;

    private:
        std::filesystem::path path;

        static std::filesystem::path getUserDirectory();
    };
}
