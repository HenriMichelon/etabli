module etabli.edit.projects.golang.helper;

import std;
import etabli.process_runner;

namespace etabli::edit {
    GoHelper::GoHelper(std::filesystem::path directory) : directory{std::move(directory)} {}

    std::vector<std::string> GoHelper::detectCommands() const {
        std::vector<std::string> commands;
        std::error_code mainError;
        if (std::filesystem::is_regular_file(directory / "main.go", mainError)) {
            commands.emplace_back(".");
        }
        std::error_code error;
        for (auto entry =
                 std::filesystem::directory_iterator{
                     directory / "cmd",
                     std::filesystem::directory_options::skip_permission_denied,
                     error};
             !error && entry != std::filesystem::directory_iterator{};
             entry.increment(error)) {
            std::error_code statusError;
            if (entry->is_directory(statusError) &&
                std::filesystem::is_regular_file(entry->path() / "main.go", statusError)) {
                const auto name = entry->path().filename().u8string();
                commands.emplace_back(name.begin(), name.end());
            }
        }
        std::ranges::sort(commands);
        return commands;
    }

    std::unique_ptr<ProcessRunner> GoHelper::run(
        const std::string &name,
        ProcessRunner::LineCallback onLine,
        ProcessRunner::ExitCallback onExit) const {
        std::ostringstream command;
        if (name == ".") {
            command << "go run .";
        } else {
            command << "go run " << std::quoted("./cmd/" + name);
        }
        return std::make_unique<ProcessRunner>(command.str(), directory, std::move(onLine), std::move(onExit));
    }
}
