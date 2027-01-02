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

module etabli.language_preferences;

import std;
import etabli.common_preferences;
import etabli.log;

namespace etabli {
    std::string loadPreferredLanguage() {
        try {
            const auto language = CommonPreferences{}.getLanguage();
            if (language == "en" || language == "fr") {
                return language;
            }
        } catch (const std::exception &error) {
            Log::warning("Could not load Établi language: ", error.what());
        }
        return "auto";
    }

    void savePreferredLanguage(const std::string &language) { CommonPreferences{}.setLanguage(language); }
}
