export module etabli.app.desktop_bar_item;

import std;

export namespace etabli {
    enum class DesktopBarItem { RUNNING_APPLICATIONS, DATE_TIME, LOGOUT };

    struct DesktopBarConfiguration {
        static constexpr std::size_t itemCount{3};
        std::array<DesktopBarItem, itemCount> items{
            DesktopBarItem::RUNNING_APPLICATIONS, DesktopBarItem::DATE_TIME, DesktopBarItem::LOGOUT};
        std::array<bool, itemCount> enabledItems{true, true, true};

        bool &enabled(DesktopBarItem item) { return enabledItems[static_cast<std::size_t>(item)]; }
        bool enabled(DesktopBarItem item) const { return enabledItems[static_cast<std::size_t>(item)]; }
    };
}
