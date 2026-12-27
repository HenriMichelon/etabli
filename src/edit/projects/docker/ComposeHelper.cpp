module etabli.edit.projects.docker.compose_helper;

import std;
import etabli.edit.projects.docker.actions;
import etabli.edit.projects.docker.helper;
import etabli.locale;
import etabli.process_runner;

namespace etabli::edit {
    std::unique_ptr<ProcessRunner> ComposeHelper::readServices(
        const DockerHelper &docker,
        std::function<void(DockerServices)> onComplete) {
        const auto result = std::make_shared<DockerServices>();
        const auto errorMessage = _T("docker_compose_read_failed");
        return docker.services(
            [result](ProcessStreamType stream, const std::string &line) {
                if (line.empty()) {
                    return;
                }
                if (stream == ProcessStreamType::STDOUT) {
                    result->names.push_back(line);
                } else {
                    if (!result->error.empty()) {
                        result->error += '\n';
                    }
                    result->error += line;
                }
            },
            [result, onComplete = std::move(onComplete), errorMessage](int status) {
                if (status == 0) {
                    result->error.clear();
                } else {
                    result->names.clear();
                    if (result->error.empty()) {
                        result->error = errorMessage;
                    }
                }
                onComplete(std::move(*result));
            });
    }
}
