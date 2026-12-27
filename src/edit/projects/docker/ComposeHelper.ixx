export module etabli.edit.projects.docker.compose_helper;

import std;
import etabli.edit.projects.docker.actions;
import etabli.edit.projects.docker.helper;
import etabli.process_runner;

export namespace etabli::edit {
    class ComposeHelper {
    public:
        static std::unique_ptr<ProcessRunner> readServices(
            const DockerHelper &docker,
            std::function<void(DockerServices)> onComplete);
    };
}
