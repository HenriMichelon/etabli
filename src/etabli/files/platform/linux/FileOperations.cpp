module;
#include <cerrno>
#include <fcntl.h>
#include <linux/fs.h>
#include <spawn.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

module etabli.app.file_operations;

import std;
import etabli.locale;

namespace etabli {
    namespace {
        void runFileCommand(
            std::vector<std::string> arguments,
            bool background) {
            std::vector<char *> argv;
            for (auto &argument : arguments) {
                argv.push_back(argument.data());
            }
            argv.push_back(nullptr);
            pid_t child{};
            const auto error = posix_spawnp(&child, argv.front(), nullptr, nullptr, argv.data(), environ);
            if (error != 0) {
                throw std::system_error{error, std::generic_category()};
            }
            const auto wait = [child] {
                int status{};
                pid_t result;
                do {
                    result = waitpid(child, &status, 0);
                } while (result == -1 && errno == EINTR);
                return result == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
            };
            if (background) {
                std::thread{wait}.detach();
            } else if (!wait()) {
                throw std::runtime_error{_T("etabli_trash_failed")};
            }
        }
    }

    std::error_code renameWithoutReplacement(
        const std::filesystem::path &source,
        const std::filesystem::path &target) {
        if (syscall(SYS_renameat2, AT_FDCWD, source.c_str(), AT_FDCWD, target.c_str(), RENAME_NOREPLACE) == 0) {
            return {};
        }
        return {errno, std::generic_category()};
    }

    void openFile(const std::filesystem::path &path) { runFileCommand({"xdg-open", path.string()}, true); }

    void trashFile(const std::filesystem::path &path) { runFileCommand({"gio", "trash", "--", path.string()}, false); }
}
