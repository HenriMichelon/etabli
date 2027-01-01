export module etabli.running_applications;

import std;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.window_handles;

export namespace etabli {
    struct RunningApplication {
        std::string id;
        std::string name;
        std::function<void(std::uint32_t)> activate;
        bool active{};
        bool isShell{};

        bool operator==(const RunningApplication &other) const {
            return id == other.id && name == other.name && active == other.active && isShell == other.isShell;
        }
    };

    struct ExternalApplicationWindow {
        std::uint64_t id;
        std::uint32_t processId;
        std::vector<std::string> applicationIds;
        std::string title;
        Rect rect;
        bool maximized;
        std::function<bool(Rect, bool)> place;
    };

    std::optional<std::vector<ExternalApplicationWindow>> getExternalApplicationWindows(WindowHandles source);

    std::optional<std::vector<RunningApplication>> getRunningApplications(
        WindowHandles source,
        std::string_view sourceAppId);

#ifdef _WIN32
    inline constexpr Event<> RUNNING_APPLICATION_FOREGROUND_CHANGED{};
    std::shared_ptr<void> watchRunningApplicationForeground(WindowHandles source);
#endif
}
