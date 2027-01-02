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

module;

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

module etabli.locale;

import std;
import etabli.json;
import etabli.language_preferences;
import etabli.utils;

namespace etabli {
    std::string Locale::currentLocale;
    std::vector<std::string> Locale::loadedFileNames;
    std::map<std::string, std::set<std::string>> Locale::loadedFilesByLocale;
    std::map<std::string, std::map<std::string, std::string>> Locale::translations;

    std::string Locale::Translate::operator()(const std::string &key) const {
        const auto catalog = translations.find(currentLocale);
        if (catalog != translations.end()) {
            const auto translation = catalog->second.find(key);
            if (translation != catalog->second.end()) {
                return translation->second;
            }
        }
        return key;
    }

    namespace {
        std::string detectLocale() {
#ifdef _WIN32
            ULONG languageCount{};
            ULONG bufferSize{};
            if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &languageCount, nullptr, &bufferSize) && bufferSize > 1) {
                std::wstring languages(bufferSize, L'\0');
                if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &languageCount, languages.data(), &bufferSize) &&
                    languageCount > 0) {
                    const std::wstring_view language{languages.c_str()};
                    return std::string(language.begin(), language.end());
                }
            }
#elif defined(__linux__)
            if (const auto *language = std::getenv("LANG"); language && *language) {
                return language;
            }
#endif
            const auto locale = get_locale();
            return locale.empty() ? "en" : locale;
        }
    }

    void Locale::setLocale(const std::string &lang) {
        currentLocale = lang.empty() ? detectLocale() : lang;
        const auto files = loadedFileNames;
        for (const auto &file : files) {
            load(file);
        }
    }

    void Locale::load(const std::string &file) {
        if (currentLocale.empty()) {
            const auto language = loadPreferredLanguage();
            currentLocale = language == "auto" ? detectLocale() : language;
        }
        auto &loadedFiles = loadedFilesByLocale[currentLocale];
        if (loadedFiles.contains(file)) {
            return;
        }

        const auto locale = currentLocale.substr(0, currentLocale.find_first_of(".@"));
        const auto language = locale.substr(0, locale.find_first_of("_-"));
        const auto catalogPath = [&](const std::string &name) {
            return getResourceDirectory() / "locale" / (file + "_" + name + ".json");
        };
        auto path = catalogPath(locale);
        if (!std::filesystem::exists(path)) {
            path = catalogPath(language);
        }
        if (!std::filesystem::exists(path)) {
            path = catalogPath("en");
        }
        std::ifstream stream{path};
        if (!stream) {
            throw std::runtime_error("Cannot open translation file " + path.string());
        }
        try {
            const auto document = JsonDocument::parse(stream);
            const auto root = document.getRoot();
            if (!root.isObject()) {
                throw std::runtime_error("Expected a JSON object");
            }
            auto catalog = std::map<std::string, std::string>{};
            for (const auto &key : root.getKeys()) {
                const auto translation = root[key];
                if (!translation.isString()) {
                    throw std::runtime_error("Expected a string for translation " + key);
                }
                catalog.emplace(key, translation.getString());
            }
            translations[currentLocale].merge(catalog);
        } catch (const std::runtime_error &error) {
            throw std::runtime_error("Invalid translation file " + path.string() + ": " + error.what());
        }
        loadedFiles.insert(file);
        if (std::ranges::find(loadedFileNames, file) == loadedFileNames.end()) {
            loadedFileNames.push_back(file);
        }
    }
}
