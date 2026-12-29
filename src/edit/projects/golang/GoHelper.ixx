export module etabli.edit.projects.golang.helper;

import std;
import etabli.edit.launch_profile;
import etabli.process_runner;

export namespace etabli::edit {
    struct GoDiscovery {
        std::vector<std::string> commands;
        std::string error;
    };

    class GoHelper {
    public:
        GoHelper(
            std::filesystem::path directory,
            std::filesystem::path workspace);

        std::unique_ptr<ProcessRunner> discover(std::function<void(GoDiscovery)> onDone) const;
        std::unique_ptr<ProcessRunner> run(
            const LaunchProfile &profile,
            const std::filesystem::path &executable,
            bool build,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;

    private:
        std::filesystem::path directory;
        std::filesystem::path workspace;
    };
}
