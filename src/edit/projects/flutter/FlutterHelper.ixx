export module etabli.edit.projects.flutter.helper;

import std;
import etabli.edit.launch_profile;
import etabli.edit.projects.flutter.actions;
import etabli.process_runner;

export namespace etabli::edit {
    class FlutterHelper {
    public:
        FlutterHelper(std::filesystem::path directory);

        std::unique_ptr<ProcessRunner> discover(
            ProcessRunner::LineCallback onLine,
            std::function<void(FlutterDiscovery)> onComplete) const;
        std::unique_ptr<ProcessRunner> run(
            const LaunchProfile &profile,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;
        static std::string_view buildTarget(std::string_view platform);
        std::unique_ptr<ProcessRunner> build(
            std::string_view platform,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;
        static bool send(
            const ProcessRunner &process,
            int requestId,
            const char *method,
            const std::string &appId,
            bool hotRestart = false);

    private:
        std::filesystem::path directory;
    };
}
