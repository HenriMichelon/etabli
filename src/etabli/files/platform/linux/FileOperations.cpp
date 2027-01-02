/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module;
#include <cerrno>
#include <fcntl.h>
#include <gio/gdesktopappinfo.h>
#include <gio/gio.h>
#include <linux/fs.h>
#include <spawn.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

module etabli.app.file_operations;

import std;
import etabli.app.applications.application_icon_resolver;
import etabli.locale;
import etabli.process_runner;

namespace etabli {
    namespace {
        constexpr auto freeApplications = [](GList *list) { g_list_free_full(list, g_object_unref); };
        using ApplicationList = std::unique_ptr<GList, decltype(freeApplications)>;

        void launchApplicationForFile(
            GAppInfo *application,
            GFile *file) {
            GList files{file, nullptr, nullptr};
            GError *launchError{};
            if (!g_app_info_launch(application, &files, nullptr, &launchError)) {
                const std::unique_ptr<GError, decltype(&g_error_free)> error{launchError, g_error_free};
                throw std::runtime_error{error ? error->message : _T("etabli_launch_failed")};
            }
        }

        std::string queryContentType(GFile *file) {
            GError *queryError{};
            const std::unique_ptr<GFileInfo, decltype(&g_object_unref)> info{
                g_file_query_info(
                    file,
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
            return type ? type : "";
        }

        const char *visibleApplicationLabel(GAppInfo *application) {
            const auto *label = g_app_info_get_display_name(application);
            if (!label || !*label || !g_app_info_should_show(application) ||
                (!g_app_info_supports_files(application) && !g_app_info_supports_uris(application))) {
                return nullptr;
            }
            return label;
        }

        void setDefaultApplication(
            GAppInfo *application,
            const std::string &type) {
            GError *setError{};
            if (!g_app_info_set_as_default_for_type(application, type.c_str(), &setError)) {
                const std::unique_ptr<GError, decltype(&g_error_free)> error{setError, g_error_free};
                throw std::runtime_error{error ? error->message : _T("etabli_default_application_failed")};
            }
        }

        std::string setCustomCommand(
            const std::string &command,
            const std::string &type) {
            GError *parseError{};
            char **rawArguments{};
            const auto parsed = g_shell_parse_argv(command.c_str(), nullptr, &rawArguments, &parseError);
            const std::unique_ptr<char *, decltype(&g_strfreev)> arguments{rawArguments, g_strfreev};
            const std::unique_ptr<GError, decltype(&g_error_free)> error{parseError, g_error_free};
            if (!parsed || !arguments || !arguments.get()[0]) {
                throw std::runtime_error{error ? error->message : _T("etabli_custom_command_invalid")};
            }

            const std::unique_ptr<char, decltype(&g_free)> executable{
                g_find_program_in_path(arguments.get()[0]),
                g_free};
            if (!executable) {
                throw std::runtime_error{_T("etabli_custom_command_executable_missing")};
            }

            std::string exec;
            for (auto **argument = arguments.get(); *argument; ++argument) {
                if (!exec.empty()) {
                    exec += ' ';
                }
                std::string literal;
                for (const char character :
                     std::string_view{argument == arguments.get() ? executable.get() : *argument}) {
                    literal += character;
                    if (character == '%') {
                        literal += '%';
                    }
                }
                const std::unique_ptr<char, decltype(&g_free)> quoted{g_shell_quote(literal.c_str()), g_free};
                exec += quoted.get();
            }

            const auto label = command.substr(command.find_first_not_of(" \t\r\n"));
            GError *createError{};
            const std::unique_ptr<GAppInfo, decltype(&g_object_unref)> application{
                g_app_info_create_from_commandline(exec.c_str(), label.c_str(), G_APP_INFO_CREATE_NONE, &createError),
                g_object_unref};
            if (!application) {
                const std::unique_ptr<GError, decltype(&g_error_free)> failure{createError, g_error_free};
                throw std::runtime_error{failure ? failure->message : _T("etabli_custom_command_invalid")};
            }

            const auto *createdCommand = g_app_info_get_commandline(application.get());
            const ApplicationList registered{g_app_info_get_all_for_type(type.c_str()), freeApplications};
            for (auto *item = registered.get(); item; item = item->next) {
                auto *existing = G_APP_INFO(item->data);
                if (g_strcmp0(g_app_info_get_commandline(existing), createdCommand) == 0) {
                    setDefaultApplication(existing, type);
                    const auto *displayName = g_app_info_get_display_name(existing);
                    return displayName ? displayName : label;
                }
            }

            try {
                setDefaultApplication(application.get(), type);
            } catch (...) {
                if (g_app_info_can_delete(application.get())) {
                    g_app_info_delete(application.get());
                }
                throw;
            }
            return label;
        }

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

    std::vector<std::string> registeredFileTypes() {
        const std::unique_ptr<GList, void (*)(GList *)> types{g_content_types_get_registered(), [](GList *list) {
                                                                  g_list_free_full(list, g_free);
                                                              }};
        std::vector<std::string> result;
        for (auto *item = types.get(); item; item = item->next) {
            result.emplace_back(static_cast<const char *>(item->data));
        }
        std::ranges::sort(result);
        return result;
    }

    std::vector<InstalledFileApplication> installedFileApplications(const std::string &type) {
        if (type == WEB_APPLICATION) {
            std::vector<InstalledFileApplication> browsers;
            const auto addBrowser = [&browsers](std::initializer_list<const char *> ids) {
                for (const auto *id : ids) {
                    const std::unique_ptr<GDesktopAppInfo, decltype(&g_object_unref)> desktop{
                        g_desktop_app_info_new(id),
                        g_object_unref};
                    if (!desktop || g_desktop_app_info_get_is_hidden(desktop.get())) {
                        continue;
                    }
                    auto *application = G_APP_INFO(desktop.get());
                    const auto *executable = g_app_info_get_executable(application);
                    const std::unique_ptr<char, decltype(&g_free)> installed{
                        executable ? g_find_program_in_path(executable) : nullptr,
                        g_free};
                    if (installed) {
                        browsers.push_back({id, g_app_info_get_display_name(application)});
                        return;
                    }
                }
            };
            addBrowser({"google-chrome.desktop", "com.google.Chrome.desktop"});
            addBrowser(
                {"firefox.desktop", "firefox-esr.desktop", "org.mozilla.firefox.desktop", "firefox_firefox.desktop"});
            return browsers;
        }
        const bool role = type == MAIL_APPLICATION || type == DIRECTORY_APPLICATION;
        const ApplicationList applications{
            role ? g_app_info_get_all_for_type(type.c_str()) : g_app_info_get_all(),
            freeApplications};
        std::vector<InstalledFileApplication> result;
        for (auto *item = applications.get(); item; item = item->next) {
            auto *application = G_APP_INFO(item->data);
            const auto *id = g_app_info_get_id(application);
            const auto *label = g_app_info_get_display_name(application);
            if (!id || !label || !*label || !g_app_info_should_show(application)) {
                continue;
            }
            if (type == TERMINAL_APPLICATION) {
                if (!G_IS_DESKTOP_APP_INFO(application)) {
                    continue;
                }
                const auto *categories = g_desktop_app_info_get_categories(G_DESKTOP_APP_INFO(application));
                if (!categories || !std::string_view{categories}.contains("TerminalEmulator;")) {
                    continue;
                }
            }
            if (type != TERMINAL_APPLICATION && !role && !visibleApplicationLabel(application)) {
                continue;
            }
            result.push_back({id, label});
        }
        return result;
    }

    std::string systemFileApplication(const std::string &type) {
        const std::unique_ptr<GAppInfo, decltype(&g_object_unref)> application{
            g_app_info_get_default_for_type(type.c_str(), false),
            g_object_unref};
        const auto *label = application ? g_app_info_get_display_name(application.get()) : nullptr;
        return label ? label : "";
    }

    std::string fileAssociationType(const std::filesystem::path &path) {
        const std::unique_ptr<GFile, decltype(&g_object_unref)> file{g_file_new_for_path(path.c_str()), g_object_unref};
        return queryContentType(file.get());
    }

    bool launchFileApplication(
        const std::string &type,
        const std::string &id,
        const std::string &target) {
        if (type == WEB_APPLICATION &&
            !std::ranges::contains(installedFileApplications(type), id, &InstalledFileApplication::id)) {
            return false;
        }
        const std::unique_ptr<GDesktopAppInfo, decltype(&g_object_unref)> desktop{
            g_desktop_app_info_new(id.c_str()),
            g_object_unref};
        if (!desktop) {
            return false;
        }
        auto *application = G_APP_INFO(desktop.get());
        GError *launchError{};
        gboolean launched{};
        if (type == WEB_APPLICATION || type == MAIL_APPLICATION) {
            GList uri{const_cast<char *>(target.c_str()), nullptr, nullptr};
            launched = g_app_info_launch_uris(application, &uri, nullptr, &launchError);
        } else if (type == TERMINAL_APPLICATION) {
            launched = g_app_info_launch(application, nullptr, nullptr, &launchError);
        } else {
            const std::unique_ptr<GFile, decltype(&g_object_unref)> file{
                g_file_new_for_path(target.c_str()),
                g_object_unref};
            launchApplicationForFile(application, file.get());
            return true;
        }
        const std::unique_ptr<GError, decltype(&g_error_free)> error{launchError, g_error_free};
        if (!launched) {
            throw std::runtime_error{error ? error->message : _T("etabli_launch_failed")};
        }
        return true;
    }

    void openFile(const std::filesystem::path &path) {
        const std::unique_ptr<GFile, decltype(&g_object_unref)> file{g_file_new_for_path(path.c_str()), g_object_unref};
        const auto type = queryContentType(file.get());
        if (launchPreferredApplication(type, path.string())) {
            return;
        }
        const std::unique_ptr<GAppInfo, decltype(&g_object_unref)> application{
            type.empty() ? nullptr : g_app_info_get_default_for_type(type.c_str(), false),
            g_object_unref};
        if (application) {
            launchApplicationForFile(application.get(), file.get());
        } else {
            runFileCommand({"xdg-open", path.string()}, true);
        }
    }

    void openWebUrl(std::string_view url) {
        const auto type = url.starts_with("mailto:") ? MAIL_APPLICATION : WEB_APPLICATION;
        if (!launchPreferredApplication(type, std::string{url})) {
            runFileCommand({"xdg-open", std::string{url}}, true);
        }
    }

    void openTerminal() {
        if (!launchPreferredApplication(TERMINAL_APPLICATION, {})) {
            runFileCommand({"xdg-terminal-exec"}, true);
        }
    }

    std::vector<FileApplication> listFileApplications(const std::filesystem::path &path) {
        const std::shared_ptr<GFile> file{g_file_new_for_path(path.c_str()), g_object_unref};
        const auto type = queryContentType(file.get());
        if (type.empty()) {
            return {};
        }
        const ApplicationList apps{g_app_info_get_all_for_type(type.c_str()), freeApplications};
        std::vector<FileApplication> applications;
        for (auto *item = apps.get(); item; item = item->next) {
            auto *app = G_APP_INFO(item->data);
            const auto *label = visibleApplicationLabel(app);
            if (!label) {
                continue;
            }
            const std::shared_ptr<GAppInfo> application{G_APP_INFO(g_object_ref(app)), g_object_unref};
            applications.push_back(
                {label, [application, file] { launchApplicationForFile(application.get(), file.get()); }});
        }
        return applications;
    }

    FileAssociations readFileAssociations(const std::filesystem::path &path) {
        const auto type = fileAssociationType(path);
        if (type.empty()) {
            return {};
        }

        FileAssociations associations;
        associations.setCustomCommand = [type](const std::string &command) { return setCustomCommand(command, type); };
        const ApplicationIconResolver icons;
        const std::unique_ptr<char, decltype(&g_free)> description{
            g_content_type_get_description(type.c_str()),
            g_free};
        associations.typeLabel = description ? description.get() : type;
        const std::unique_ptr<GAppInfo, decltype(&g_object_unref)> current{
            g_app_info_get_default_for_type(type.c_str(), false),
            g_object_unref};
        if (current) {
            if (const auto *label = g_app_info_get_display_name(current.get())) {
                associations.defaultLabel = label;
                associations.defaultIcon.path = icons.resolve(g_app_info_get_icon(current.get()));
            }
        }

        const ApplicationList recommended{g_app_info_get_recommended_for_type(type.c_str()), freeApplications};
        const ApplicationList installed{g_app_info_get_all(), freeApplications};
        std::set<std::string> seen;
        const auto addChoices = [&](GList *items, bool isRecommended) {
            for (auto *item = items; item; item = item->next) {
                auto *app = G_APP_INFO(item->data);
                const auto *label = visibleApplicationLabel(app);
                const auto *id = g_app_info_get_id(app);
                if (!label || !id || !seen.insert(id).second) {
                    continue;
                }
                const std::shared_ptr<GAppInfo> application{G_APP_INFO(g_object_ref(app)), g_object_unref};
                associations.choices.push_back({
                    label,
                    isRecommended,
                    {.path = icons.resolve(g_app_info_get_icon(app))},
                    [application, type] { setDefaultApplication(application.get(), type); },
                });
            }
        };
        addChoices(recommended.get(), true);
        addChoices(installed.get(), false);
        return associations;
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
