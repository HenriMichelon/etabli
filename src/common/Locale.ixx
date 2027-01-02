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

export module etabli.locale;

import std;

export namespace etabli {
    class Locale {
    public:
        struct Translate {
            std::string operator()(const std::string &key) const;
        };

        static void load(const std::string &file = "default");
        static void setLocale(const std::string &lang);
        static const std::string &getLocale() { return currentLocale; }

    private:
        static std::string currentLocale;
        static std::vector<std::string> loadedFileNames;
        static std::map<std::string, std::set<std::string>> loadedFilesByLocale;
        static std::map<std::string, std::map<std::string, std::string>> translations;
    };

    inline constexpr Locale::Translate _T{};
}
