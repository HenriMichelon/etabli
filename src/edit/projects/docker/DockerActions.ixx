export module etabli.edit.projects.docker.actions;

import std;
import etabli.edit.events;
import etabli.event_manager;

export namespace etabli::edit {
    enum class DockerOperation { RUN, STOP, RESTART };

    struct DockerCommand {
        DockerOperation operation;
        std::string service;
    };

    struct DockerToolbarState {
        std::vector<std::string> services;
        bool busy{};
    };

    struct DockerServices {
        std::vector<std::string> names;
        std::string error;
    };

    struct DockerLogLine {
        std::size_t generation;
        std::string service;
        LogMessage message;
    };

    inline constexpr Event<> DOCKER_REQUEST_STATE;
    inline constexpr Event<DockerToolbarState> DOCKER_STATE_CHANGED;
    inline constexpr Event<DockerCommand> DOCKER_COMMAND;
    inline constexpr Event<DockerServices> DOCKER_SERVICES;
    inline constexpr Event<int> DOCKER_COMMAND_FINISHED;
    inline constexpr Event<DockerLogLine> DOCKER_LOG_LINE;
}
