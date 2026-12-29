export module etabli.running_applications;

import std;

export namespace etabli {
    std::optional<std::vector<std::string>> getRunningApplications();
}
