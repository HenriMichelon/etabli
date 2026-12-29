export module etabli.edit.launch_profile;

import std;
import etabli.process_options;

export namespace etabli::edit {
    struct LaunchProfile {
        std::string id;
        std::string name;
        std::string target;
        std::string device;
        std::filesystem::path directory;
        std::vector<std::string> arguments;
        ProcessEnvironment environment;
        bool buildBeforeLaunch{};
        bool reloadOnChange{true};

        bool operator==(const LaunchProfile &) const = default;
    };

    struct LaunchProfileList {
        std::string selected;
        std::vector<LaunchProfile> profiles;
    };

    enum class LaunchProjectKind { CMAKE, GO, FLUTTER };

    struct LaunchProfileOptions {
        LaunchProjectKind kind;
        LaunchProfile defaults;
        std::vector<std::string> targets;
        std::vector<std::pair<std::string, std::string>> devices;
    };
}
