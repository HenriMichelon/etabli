export module etabli.edit.projects.docker.helper;

import std;
import etabli.edit.projects.docker.actions;
import etabli.process_runner;

export namespace etabli::edit {
    class DockerHelper {
    public:
        DockerHelper(std::filesystem::path directory);

        std::unique_ptr<ProcessRunner> run(
            DockerCommand command,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;
        std::unique_ptr<ProcessRunner> logs(
            const std::string &service,
            ProcessRunner::LineCallback onLine) const;
        std::unique_ptr<ProcessRunner> services(
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;

    private:
        std::filesystem::path directory;

        std::unique_ptr<ProcessRunner> launch(
            const std::string &arguments,
            ProcessRunner::LineCallback onLine,
            ProcessRunner::ExitCallback onExit) const;
    };
}
