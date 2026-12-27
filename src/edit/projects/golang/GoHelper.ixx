export module etabli.edit.projects.golang.helper;

import std;
import etabli.process_runner;

export namespace etabli::edit {
    class GoHelper {
    public:
        GoHelper(std::filesystem::path directory);

        std::vector<std::string> detectCommands() const;
        std::unique_ptr<ProcessRunner> run(
            const std::string &name,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;

    private:
        std::filesystem::path directory;
    };
}
