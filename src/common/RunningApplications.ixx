export module etabli.running_applications;

import std;
import etabli.window_handles;

export namespace etabli {
    struct RunningApplication {
        std::string id;
        std::string name;
        std::function<void(std::uint32_t)> activate;

        bool operator==(const RunningApplication &other) const { return id == other.id && name == other.name; }
    };

    std::optional<std::vector<RunningApplication>> getRunningApplications(
        WindowHandles source,
        std::string_view sourceAppId);
}
