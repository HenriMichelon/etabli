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

#include <unicode/unistr.h>

module etabli.web_link;

import std;

namespace etabli {
    bool isWebUrl(std::string_view url) {
        const auto separator = url.find("://");
        if (separator != 4 && separator != 5) {
            return false;
        }
        auto scheme = std::string{url.substr(0, separator)};
        std::ranges::transform(scheme, scheme.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
        if (scheme != "http" && scheme != "https") {
            return false;
        }
        const auto address = url.substr(separator + 3);
        const auto authority = address.substr(0, address.find_first_of("/?#"));
        return !authority.empty() &&
               std::ranges::none_of(url, [](unsigned char ch) { return ch <= 32 || ch == 127 || ch == '\\'; });
    }

    std::optional<WebLink> parseWebLink(
        std::string_view text,
        bool titled) {
        const auto trim = [](std::string_view line) {
            const auto first = line.find_first_not_of(" \t\r");
            if (first == std::string_view::npos) {
                return std::string_view{};
            }
            return line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
        };
        while (!text.empty()) {
            const auto newline = text.find('\n');
            const auto line = trim(text.substr(0, newline));
            text.remove_prefix(newline == std::string_view::npos ? text.size() : newline + 1);
            if (isWebUrl(line)) {
                return WebLink{std::string{line}, titled ? std::string{trim(text.substr(0, text.find('\n')))} : ""};
            }
            if (titled) {
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    std::optional<WebLink> parseMozillaWebLink(std::string_view text) {
        const bool bigEndian = text.starts_with("\xfe\xff") || (text.size() >= 2 && text[0] == '\0');
        const bool bom = text.starts_with("\xff\xfe") || text.starts_with("\xfe\xff");
        if (!bom && !bigEndian && (text.size() < 2 || text[1] != '\0')) {
            return parseWebLink(text.substr(0, text.find('\0')), true);
        }
        if (bom) {
            text.remove_prefix(2);
        }
        const auto unit = [bigEndian, text](std::size_t offset) {
            const auto first = static_cast<unsigned char>(text[offset]);
            const auto second = static_cast<unsigned char>(text[offset + 1]);
            return bigEndian ? (first << 8) | second : (second << 8) | first;
        };
        std::u16string utf16;
        utf16.reserve(text.size() / 2);
        for (std::size_t i = 0; i + 1 < text.size(); i += 2) {
            const auto code = unit(i);
            if (code == 0) {
                break;
            }
            utf16 += static_cast<char16_t>(code);
        }
        std::string utf8;
        icu::UnicodeString{utf16.data(), static_cast<std::int32_t>(utf16.size())}.toUTF8String(utf8);
        return parseWebLink(utf8, true);
    }
}
