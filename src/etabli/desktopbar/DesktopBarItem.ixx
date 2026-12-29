export module etabli.app.desktop_bar_item;

import std;

export namespace etabli {
    enum class DesktopBarItem { RUNNING_APPLICATIONS, DATE_TIME };

    struct DesktopBarConfiguration {
        bool runningApplications{true};
        bool dateTime{true};
        bool dateTimeFirst{};

        auto items() const {
            using enum DesktopBarItem;
            return dateTimeFirst ? std::array{DATE_TIME, RUNNING_APPLICATIONS}
                                 : std::array{RUNNING_APPLICATIONS, DATE_TIME};
        }

        bool &enabled(DesktopBarItem item) {
            return item == DesktopBarItem::DATE_TIME ? dateTime : runningApplications;
        }
    };
}
