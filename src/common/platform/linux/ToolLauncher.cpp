module;
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

module etabli.tool_launcher;

import std;

namespace etabli {
    void launchTool(
        const std::filesystem::path &executable,
        std::span<const std::filesystem::path::string_type> arguments) {
        const auto &path = executable.native();
        if (path.empty() || path.find('\0') != std::string::npos) {
            throw std::invalid_argument("Invalid executable path");
        }
        std::vector<std::string> commandLine{path};
        for (const auto &argument : arguments) {
            if (argument.find('\0') != std::string::npos) {
                throw std::invalid_argument("Invalid process argument");
            }
            commandLine.push_back(argument);
        }
        std::vector<char *> argv;
        argv.reserve(commandLine.size() + 1);
        for (auto &argument : commandLine) {
            argv.push_back(argument.data());
        }
        argv.push_back(nullptr);

        posix_spawnattr_t attributes;
        const auto initError = posix_spawnattr_init(&attributes);
        if (initError != 0) {
            throw std::system_error(initError, std::generic_category());
        }
        const std::unique_ptr<posix_spawnattr_t, decltype(&posix_spawnattr_destroy)> cleanup{
            &attributes,
            posix_spawnattr_destroy};
        const auto flagsError = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSID);
        if (flagsError != 0) {
            throw std::system_error(flagsError, std::generic_category());
        }

        std::promise<pid_t> launched;
        auto reaper = std::thread([process = launched.get_future()]() mutable {
            if (const auto pid = process.get(); pid > 0) {
                while (waitpid(pid, nullptr, 0) == -1 && errno == EINTR) {
                }
            }
        });
        pid_t pid{};
        const auto launchError = posix_spawn(&pid, path.c_str(), nullptr, &attributes, argv.data(), environ);
        launched.set_value(launchError == 0 ? pid : 0);
        reaper.detach();
        if (launchError != 0) {
            throw std::system_error(launchError, std::generic_category());
        }
    }
}
