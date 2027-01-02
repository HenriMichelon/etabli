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

export module etabli.utils;

import std;
import etabli.geometry_2d;

export namespace etabli {
    const std::filesystem::path &getResourceDirectory();

    void require(
        auto predicate,
        std::string_view message) {
        if (!predicate()) {
            throw std::logic_error(std::string{message});
        }
    }

    std::vector<std::string_view> split(
        std::string_view text,
        char delimiter) {
        std::vector<std::string_view> result;
        for (auto part : text | std::views::split(delimiter)) {
            result.emplace_back(part.begin(), part.end());
        }
        return result;
    }

    std::string to_lower(std::string_view input) {
        std::string text{input};
        std::ranges::transform(text, text.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
        return text;
    }

    std::string to_string(const Color &color) { return std::format("{},{},{},{}", color.r, color.g, color.b, color.a); }

    std::string get_locale() {
        try {
            return std::locale{""}.name();
        } catch (const std::runtime_error &) {
            return {};
        }
    }
}
