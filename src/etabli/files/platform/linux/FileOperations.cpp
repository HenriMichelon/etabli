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
import etabli.process_runner;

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

    std::vector<TrashEntry> listTrash(bool showHiddenFiles) {
        std::vector<std::string> arguments{"gio", "list", "--print-uris"};
        if (showHiddenFiles) {
            arguments.push_back("--hidden");
        }
        arguments.push_back("trash:///");

        std::vector<TrashEntry> entries;
        std::promise<int> exitCode;
        const ProcessRunner process{
            arguments,
            "/",
            [&entries](ProcessStreamType stream, const std::string &line) {
                if (stream != ProcessStreamType::STDOUT || !line.starts_with("trash:///")) {
                    return;
                }
                const auto encoded = std::string_view{line}.substr(line.rfind('/') + 1);
                std::string name;
                name.reserve(encoded.size());
                for (std::size_t index = 0; index < encoded.size(); ++index) {
                    if (encoded[index] == '%' && encoded.size() - index >= 3) {
                        unsigned char decoded{};
                        const auto first = encoded.data() + index + 1;
                        const auto last = first + 2;
                        if (std::from_chars(first, last, decoded, 16).ptr == last) {
                            name.push_back(static_cast<char>(decoded));
                            index += 2;
                            continue;
                        }
                    }
                    name.push_back(encoded[index]);
                }
                if (!name.empty()) {
                    entries.push_back({std::move(name), line, [uri = line](TrashAction action) {
                                           if (action == TrashAction::RESTORE) {
                                               runFileCommand({"gio", "trash", "--restore", "--", uri}, false);
                                           } else {
                                               runFileCommand({"gio", "remove", "--", uri}, false);
                                           }
                                       }});
                }
            },
            [&exitCode](int code) { exitCode.set_value(code); },
        };
        if (exitCode.get_future().get() != 0) {
            throw std::runtime_error{_T("etabli_trash_read_failed")};
        }
        return entries;
    }

    void trashFile(const std::filesystem::path &path) { runFileCommand({"gio", "trash", "--", path.string()}, false); }
}
