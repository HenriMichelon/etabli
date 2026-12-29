module etabli.edit.projects.golang.helper;

import std;
import etabli.edit.projects.golang.workspace;
import etabli.json;
import etabli.process_runner;

namespace etabli::edit {
    GoHelper::GoHelper(
        std::filesystem::path directory,
        std::filesystem::path workspace)
        : directory{std::move(directory)},
          workspace{std::move(workspace)} {}

    std::unique_ptr<ProcessRunner> GoHelper::discover(std::function<void(GoDiscovery)> onDone) const {
        const auto output = std::make_shared<std::string>();
        const auto errors = std::make_shared<std::string>();
        return std::make_unique<ProcessRunner>(
            "go list -e -json ./...",
            directory,
            [errors](const ProcessStreamType stream, const std::string &line) {
                if (stream == ProcessStreamType::STDERR) {
                    *errors += line + '\n';
                }
            },
            [output, errors, root = directory, onDone = std::move(onDone)](const int code) {
                auto result = GoDiscovery{};
                try {
                    if (code != 0) {
                        result.error = errors->empty() ? std::format("go list exited with code {}", code) : *errors;
                    } else {
                        auto input = std::istringstream{std::move(*output)};
                        while ((input >> std::ws).peek() != std::char_traits<char>::eof()) {
                            const auto document = JsonDocument::parseNext(input);
                            const auto package = document.getRoot();
                            if (result.error.empty()) {
                                result.error = package["Error"].getString("Err", "");
                            }
                            if (package.getString("Name", "") != "main" || package.getBoolean("Incomplete", false)) {
                                continue;
                            }
                            const auto path = package.getString("Dir", "");
                            const auto relative = std::filesystem::path{std::u8string{path.begin(), path.end()}}
                                                      .lexically_relative(root);
                            if (relative.empty() || *relative.begin() == "..") {
                                continue;
                            }
                            const auto name = relative.generic_u8string();
                            result.commands.push_back(
                                relative == "." ? "." : "./" + std::string{name.begin(), name.end()});
                        }
                        std::ranges::sort(result.commands);
                        result.commands.erase(std::ranges::unique(result.commands).begin(), result.commands.end());
                    }
                } catch (const std::exception &error) {
                    result.error = error.what();
                }
                onDone(std::move(result));
            },
            false,
            [output](const std::string_view chunk) { output->append(chunk); },
            goWorkspaceEnvironment(workspace));
    }

    std::unique_ptr<ProcessRunner> GoHelper::run(
        const std::string &name,
        ProcessRunner::LineCallback onLine,
        ProcessRunner::ExitCallback onExit) const {
        auto command = std::ostringstream{};
        command << "go run " << std::quoted(name);
        return std::make_unique<ProcessRunner>(
            command.str(),
            directory,
            std::move(onLine),
            std::move(onExit),
            false,
            std::function<void(std::string_view)>{},
            goWorkspaceEnvironment(workspace));
    }
}
