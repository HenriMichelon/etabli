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
    template <typename Formatter>
    std::optional<std::string> formatDesktopClockField(
        std::string_view format,
        Formatter formatDirective) {
        if (format.find_first_not_of(" \t") == std::string_view::npos) {
            return {};
        }

        std::string result;
        for (std::size_t index = 0; index < format.size(); ++index) {
            if (format[index] != '%') {
                result += format[index];
                continue;
            }

            if (++index == format.size()) {
                return {};
            }

            if (format[index] == '%') {
                result += '%';
            } else if (const auto value = formatDirective(format[index])) {
                result += *value;
            } else {
                return {};
            }
        }
        return result;
    }
}

export namespace etabli {
    std::optional<std::string> formatDesktopDate(
        std::string_view format,
        const std::tm &date) {
        return formatDesktopClockField(format, [&date](char directive) -> std::optional<std::string> {
            switch (directive) {
            case 'A':
                return _T(std::format("etabli_desktop_weekday_{}", date.tm_wday));
            case 'B':
                return _T(std::format("etabli_desktop_month_{}", date.tm_mon + 1));
            case 'd':
                return std::format("{:02}", date.tm_mday);
            case 'e':
                return std::to_string(date.tm_mday);
            case 'm':
                return std::format("{:02}", date.tm_mon + 1);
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
            case 'M':
                return std::format("{:02}", time.tm_min);
            case 'S':
                return std::format("{:02}", time.tm_sec);
            case 'p':
                return time.tm_hour < 12 ? "AM" : "PM";
            default:
                return {};
            }
        });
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
