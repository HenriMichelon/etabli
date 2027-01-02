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
#include <ctime>

export module etabli.app.desktop_date_format;

import std;
import etabli.locale;

export namespace etabli {
    std::string defaultDesktopDateFormat() {
        const auto format = _T("etabli_desktop_date_default");
        return format == "etabli_desktop_date_default" ? "%A %e %B %Y" : format;
    }

    constexpr std::string_view defaultDesktopTimeFormat{"%H:%M:%S"};
}

namespace etabli {
    template <
        typename Literal,
        typename Directive>
    bool visitDesktopClockField(
        std::string_view format,
        Literal appendLiteral,
        Directive appendDirective) {
        if (format.find_first_not_of(" \t") == std::string_view::npos) {
            return false;
        }

        while (!format.empty()) {
            const auto marker = format.find('%');
            if (marker != 0) {
                appendLiteral(format.substr(0, marker));
            }
            if (marker == std::string_view::npos) {
                break;
            }
            if (marker + 1 == format.size()) {
                return false;
            }
            const auto directive = format[marker + 1];
            if (directive == '%') {
                appendLiteral("%");
            } else if (!appendDirective(directive)) {
                return false;
            }
            format.remove_prefix(marker + 2);
        }
        return true;
    }

    template <typename Formatter>
    std::optional<std::string> formatDesktopClockField(
        std::string_view format,
        Formatter formatDirective) {
        std::string result;
        const auto valid = visitDesktopClockField(
            format,
            [&result](std::string_view literal) { result += literal; },
            [&](char directive) {
                const auto value = formatDirective(directive);
                if (value) {
                    result += *value;
                }
                return value.has_value();
            });
        return valid ? std::optional{std::move(result)} : std::nullopt;
    }
}

export namespace etabli {
    std::optional<std::string> formatDesktopDate(
        std::string_view format,
        const std::tm &date) {
        return formatDesktopClockField(format, [&date](char directive) -> std::optional<std::string> {
            switch (directive) {
            case 'a':
                return _T(std::format("etabli_desktop_weekday_short_{}", date.tm_wday));
            case 'A':
                return _T(std::format("etabli_desktop_weekday_{}", date.tm_wday));
            case 'b':
                return _T(std::format("etabli_desktop_month_short_{}", date.tm_mon + 1));
            case 'B':
                return _T(std::format("etabli_desktop_month_{}", date.tm_mon + 1));
            case 'd':
                return std::format("{:02}", date.tm_mday);
            case 'e':
                return std::to_string(date.tm_mday);
            case 'm':
                return std::format("{:02}", date.tm_mon + 1);
            case 'n':
                return std::to_string(date.tm_mon + 1);
            case 'Y':
                return std::to_string(date.tm_year + 1900);
            case 'y':
                return std::format("{:02}", (date.tm_year + 1900) % 100);
            default:
                return {};
            }
        });
    }

    std::optional<std::string> formatDesktopTime(
        std::string_view format,
        const std::tm &time) {
        return formatDesktopClockField(format, [&time](char directive) -> std::optional<std::string> {
            switch (directive) {
            case 'H':
                return std::format("{:02}", time.tm_hour);
            case 'I':
                return std::format("{:02}", (time.tm_hour + 11) % 12 + 1);
            case 'k':
                return std::to_string(time.tm_hour);
            case 'l':
                return std::to_string((time.tm_hour + 11) % 12 + 1);
            case 'M':
                return std::format("{:02}", time.tm_min);
            case 'S':
                return std::format("{:02}", time.tm_sec);
            case 'p':
                return time.tm_hour < 12 ? "AM" : "PM";
            case 'P':
                return time.tm_hour < 12 ? "am" : "pm";
            default:
                return {};
            }
        });
    }

    std::vector<std::vector<std::string>> desktopClockFormatParts(
        std::string_view dateFormat,
        std::string_view timeFormat,
        std::size_t yearWidth) {
        std::vector<std::vector<std::string>> parts;
        const auto literal = [&parts](std::string_view value) { parts.push_back({std::string{value}}); };
        const auto appendParts = [&](std::string_view format, bool dateField) {
            return visitDesktopClockField(format, literal, [&](char directive) {
                std::tm value{};
                int std::tm::*field{};
                int first{};
                int last{};
                switch (directive) {
                case 'a':
                case 'A':
                    field = &std::tm::tm_wday;
                    last = 6;
                    break;
                case 'b':
                case 'B':
                case 'm':
                case 'n':
                    field = &std::tm::tm_mon;
                    last = 11;
                    break;
                case 'd':
                case 'e':
                    field = &std::tm::tm_mday;
                    first = 1;
                    last = 31;
                    break;
                case 'y':
                    field = &std::tm::tm_year;
                    last = 99;
                    break;
                case 'H':
                case 'I':
                case 'k':
                case 'l':
                case 'p':
                case 'P':
                    field = &std::tm::tm_hour;
                    last = 23;
                    break;
                case 'M':
                    field = &std::tm::tm_min;
                    last = 59;
                    break;
                case 'S':
                    field = &std::tm::tm_sec;
                    last = 60;
                    break;
                case 'Y': {
                    std::vector<std::string> alternatives;
                    for (char digit = '0'; digit <= '9'; ++digit) {
                        alternatives.emplace_back(yearWidth, digit);
                    }
                    parts.push_back(std::move(alternatives));
                    return true;
                }
                default:
                    return false;
                }

                const auto token = std::string{'%', directive};
                std::vector<std::string> alternatives;
                for (auto number = first; number <= last; ++number) {
                    value.*field = number;
                    const auto text = dateField ? formatDesktopDate(token, value) : formatDesktopTime(token, value);
                    if (!text) {
                        return false;
                    }
                    alternatives.push_back(*text);
                }
                parts.push_back(std::move(alternatives));
                return true;
            });
        };
        appendParts(dateFormat, true);
        literal(" ");
        appendParts(timeFormat, false);
        return parts;
    }

    std::tm desktopLocalTime(std::chrono::sys_seconds time) {
        const auto timestamp = std::chrono::system_clock::to_time_t(time);
        std::tm date{};
#ifdef _WIN32
        localtime_s(&date, &timestamp);
#else
        localtime_r(&timestamp, &date);
#endif
        return date;
    }
}
