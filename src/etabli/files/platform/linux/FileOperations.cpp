module;
#include <cerrno>
#include <fcntl.h>
#include <gio/gio.h>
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

    std::string fileTypeDisplayName(const std::filesystem::path &path) {
        const auto filename = path.filename();
        const std::unique_ptr<char, decltype(&g_free)> type{
            g_content_type_guess(filename.c_str(), nullptr, 0, nullptr),
            g_free};
        if (!type || g_content_type_is_unknown(type.get())) {
            return {};
        }
        const std::unique_ptr<char, decltype(&g_free)> description{g_content_type_get_description(type.get()), g_free};
        return description ? std::string{description.get()} : std::string{};
    }

    void openFile(const std::filesystem::path &path) { runFileCommand({"xdg-open", path.string()}, true); }

    std::vector<FileApplication> listFileApplications(const std::filesystem::path &path) {
        const std::shared_ptr<GFile> file{g_file_new_for_path(path.c_str()), g_object_unref};
        GError *queryError{};
        const std::unique_ptr<GFileInfo, decltype(&g_object_unref)> info{
            g_file_query_info(
                file.get(),
                G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE,
                G_FILE_QUERY_INFO_NONE,
                nullptr,
                &queryError),
            g_object_unref};
        if (!info) {
            const std::unique_ptr<GError, decltype(&g_error_free)> error{queryError, g_error_free};
            throw std::runtime_error{error ? error->message : _T("etabli_launch_failed")};
        }
        const auto *type = g_file_info_get_content_type(info.get());
        if (!type) {
            return {};
        }
        const auto freeApplications = [](GList *list) { g_list_free_full(list, g_object_unref); };
        const std::unique_ptr<GList, decltype(freeApplications)> apps{
            g_app_info_get_all_for_type(type),
            freeApplications};
        std::vector<FileApplication> applications;
        for (auto *item = apps.get(); item; item = item->next) {
            auto *app = G_APP_INFO(item->data);
            const auto *label = g_app_info_get_display_name(app);
            if (!label || !*label || !g_app_info_should_show(app) ||
                (!g_app_info_supports_files(app) && !g_app_info_supports_uris(app))) {
                continue;
            }
            const std::shared_ptr<GAppInfo> application{G_APP_INFO(g_object_ref(app)), g_object_unref};
            applications.push_back(
                {label, [application, file] {
                     GList files{};
                     files.data = file.get();
                     GError *launchError{};
                     if (!g_app_info_launch(application.get(), &files, nullptr, &launchError)) {
                         const std::unique_ptr<GError, decltype(&g_error_free)> error{launchError, g_error_free};
                         throw std::runtime_error{error ? error->message : _T("etabli_launch_failed")};
                     }
                 }});
        }
        return applications;
    }

    std::vector<TrashEntry> listTrash(bool showHiddenFiles) {
        std::vector<std::string>
            arguments{"gio", "list", "--print-uris", "--long", "--attributes=trash::deletion-date"};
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
                const auto fields = std::string_view{line};
                const auto uri = fields.substr(0, fields.find('\t'));
                const auto encoded = uri.substr(uri.rfind('/') + 1);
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
                    constexpr std::string_view dateAttribute{"\ttrash::deletion-date="};
                    std::string deletionDate;
                    if (const auto attribute = fields.find(dateAttribute); attribute != std::string_view::npos) {
                        const auto value = fields.substr(attribute + dateAttribute.size());
                        deletionDate = value.substr(0, value.find('\t'));
                        if (deletionDate.size() == 19 && deletionDate[10] == 'T') {
                            deletionDate[10] = ' ';
                        }
                    }
                    entries.push_back(
                        {std::move(name),
                         std::string{uri},
                         std::move(deletionDate),
                         [uri = std::string{uri}](TrashAction action) {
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
