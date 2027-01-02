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
#ifdef _WIN32
#include <stdlib.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

module etabli.edit.sources.lsp_servers;

import etabli.main_loop;
import etabli.context;
import etabli.edit.events;
import etabli.edit.sources.lsp_server_installer;
import etabli.json;
import etabli.locale;
import etabli.log;

namespace etabli::edit {
    namespace {
        struct ServerDefaults {
            LanguageServerDescription description;
            const char *environment;
        };

        const std::vector<ServerDefaults> DEFAULTS{
            {{.language = "C++",
              .languageId = "cpp",
              .fileExtensions =
                  {"c",
                   "cc",
                   "cpp",
                   "cxx",
                   "c++",
                   "h",
                   "hh",
                   "hpp",
                   "hxx",
                   "h++",
                   "ixx",
                   "cppm",
                   "mpp",
                   "inl",
                   "ipp",
                   "tpp"},
              .command = {"clangd", "--background-index", "--completion-style=detailed", "--log=error"}},
             "CLANGD_LANGUAGE_SERVER"},
            {{.language = "Slang", .languageId = "slang", .fileExtensions = {"slang"}, .command = {"slangd"}},
             "SLANGD_LANGUAGE_SERVER"},
            {{.language = "HTML",
              .languageId = "html",
              .fileExtensions = {"html", "htm"},
              .command = {"superhtml", "lsp"}},
             "SUPERHTML_LANGUAGE_SERVER"},
            {{.language = "Go", .languageId = "go", .fileExtensions = {"go"}, .command = {"gopls"}},
             "GOPLS_LANGUAGE_SERVER"},
            {{.language = "Dart",
              .languageId = "dart",
              .fileExtensions = {"dart"},
              .command = {"dart", "language-server", "--protocol=lsp"}},
             "DART_LANGUAGE_SERVER"},
            {{.language = "Python", .languageId = "python", .fileExtensions = {"py", "pyi"}, .command = {"pylsp"}},
             "PYLSP_LANGUAGE_SERVER"},
            {{.language = "JavaScript",
              .languageId = "javascript",
              .fileExtensions = {"js", "mjs", "cjs", "jsx", "ts", "tsx"},
              .command = {"typescript-language-server", "--stdio"}},
             "TYPESCRIPT_LANGUAGE_SERVER"},
        };

        std::filesystem::path pathFromUtf8(const std::string_view text) {
            return std::filesystem::path{std::u8string{text.begin(), text.end()}};
        }

        std::filesystem::path resolveExecutable(const std::string &name) {
            auto program = pathFromUtf8(name);
#ifdef _WIN32
            if (program.extension().empty()) {
                program += L".exe";
            }
#endif
            const auto candidate = [](const std::filesystem::path &path) {
                std::error_code error;
                if (!std::filesystem::is_regular_file(path, error)) {
                    return std::filesystem::path{};
                }
#ifdef __linux__
                if (access(path.c_str(), X_OK) != 0) {
                    return std::filesystem::path{};
                }
#endif
                return std::filesystem::canonical(path, error);
            };
            if (program.has_parent_path()) {
                return candidate(program);
            }
#ifdef _WIN32
            const auto path = _wgetenv(L"PATH");
            constexpr wchar_t separator = L';';
#else
            const auto path = std::getenv("PATH");
            constexpr char separator = ':';
#endif
            if (path) {
                for (const auto directory : std::basic_string_view{path} | std::views::split(separator)) {
                    if (directory.empty()) {
                        continue;
                    }
                    const auto origin = std::filesystem::path{directory.begin(), directory.end()};
                    if (origin.is_absolute()) {
                        if (const auto executable = candidate(origin / program); !executable.empty()) {
                            return executable;
                        }
                    }
                }
            }
            return {};
        }
        constexpr std::string_view COMPILATION_DATABASE_OPTION{"--compile-commands-dir"};

        struct CompilationDatabase {
            std::filesystem::path directory;
            std::filesystem::path compiler;
            bool containsFile{};
        };

        std::filesystem::path commandCompiler(const JsonValue &entry) {
            const auto arguments = entry["arguments"];
            if (arguments.isArray() && arguments.getSize() > 0) {
                return pathFromUtf8(arguments[std::size_t{0}].getString());
            }
            const auto command = entry["command"].getString();
            const auto start = command.find_first_not_of(" \t");
            if (start == std::string::npos) {
                return {};
            }
            if (command[start] == '"' || command[start] == '\'') {
                const auto end = command.find(command[start], start + 1);
                return pathFromUtf8(command.substr(start + 1, end - start - 1));
            }
            return pathFromUtf8(command.substr(start, command.find_first_of(" \t", start) - start));
        }

        CompilationDatabase readCompilationDatabase(
            const std::filesystem::path &directory,
            const std::filesystem::path &workspace,
            const std::filesystem::path &source) {
            const auto file = directory / "compile_commands.json";
            std::error_code error;
            if (!std::filesystem::is_regular_file(file, error)) {
                return {};
            }
            JsonDocument database;
            try {
                database = JsonDocument::load(file);
            } catch (const std::exception &) {
                return {};
            }
            const auto entries = database.getRoot();
            CompilationDatabase result;
            if (!entries.isArray()) {
                return result;
            }
            for (std::size_t index{}; index < entries.getSize(); ++index) {
                const auto entry = entries[index];
                const auto path = pathFromUtf8(entry["file"].getString());
                if (path.empty()) {
                    continue;
                }
                const auto workingDirectory = pathFromUtf8(entry["directory"].getString());
                const auto absolute = (directory / workingDirectory / path).lexically_normal();
                const auto relative = absolute.lexically_relative(workspace);
                if (relative.empty() || *relative.begin() == "..") {
                    continue;
                }
                if (result.directory.empty()) {
                    result = {directory, commandCompiler(entry), false};
                }
                if (absolute == source) {
                    return {directory, commandCompiler(entry), true};
                }
            }
            return result;
        }

        CompilationDatabase findCompilationDatabase(
            const std::filesystem::path &workspace,
            const std::filesystem::path &source) {
            for (auto directory = source.parent_path(); !directory.empty(); directory = directory.parent_path()) {
                const auto database = readCompilationDatabase(directory, workspace, source);
                if (!database.directory.empty()) {
                    return database;
                }
                if (directory == workspace || directory == directory.root_path()) {
                    break;
                }
            }

            std::vector<std::filesystem::path> directories;
            const auto collect = [&directories](const std::filesystem::path &parent) {
                std::error_code error;
                auto entry = std::filesystem::directory_iterator{parent, error};
                for (; !error && entry != std::filesystem::directory_iterator{}; entry.increment(error)) {
                    std::error_code status;
                    if (entry->is_directory(status)) {
                        directories.push_back(entry->path());
                    }
                }
            };
            collect(workspace);
            collect(workspace / "build");
            collect(workspace / "out" / "build");
            std::ranges::sort(directories);

            CompilationDatabase fallback;
            for (const auto &directory : directories) {
                auto database = readCompilationDatabase(directory, workspace, source);
                if (database.containsFile) {
                    return database;
                }
                if (fallback.directory.empty()) {
                    fallback = std::move(database);
                }
            }
            return fallback;
        }

        std::filesystem::path matchingClangd(const std::filesystem::path &compiler) {
            const auto stemUtf8 = compiler.stem().u8string();
            std::string_view stem{reinterpret_cast<const char *>(stemUtf8.data()), stemUtf8.size()};
            if (!stem.starts_with("clang")) {
                return {};
            }
            stem.remove_prefix(5);
            if (stem.starts_with("++") || stem.starts_with("-cl")) {
                stem.remove_prefix(stem.starts_with("++") ? 2 : 3);
            }
            if (!stem.empty() && (!stem.starts_with('-') || stem.size() == 1 ||
                                  stem.substr(1).find_first_not_of("0123456789") != std::string_view::npos)) {
                return {};
            }
            const auto name = std::string{"clangd"} + std::string{stem};
            if (compiler.is_absolute()) {
                const auto sibling = (compiler.parent_path() / name).u8string();
                if (auto executable = resolveExecutable({sibling.begin(), sibling.end()}); !executable.empty()) {
                    return executable;
                }
            }
            return resolveExecutable(name);
        }

        std::filesystem::path resolveClangd(const std::filesystem::path &compiler) {
            if (auto executable = matchingClangd(compiler); !executable.empty()) {
                return executable;
            }
            for (const auto *name : {"clangd-23", "clangd-22", "clangd-21", "clangd"}) {
                if (auto executable = resolveExecutable(name); !executable.empty()) {
                    return executable;
                }
#ifdef _WIN32
                for (const auto *variable : {L"ProgramFiles", L"ProgramFiles(x86)"}) {
                    if (const auto root = _wgetenv(variable); root && *root) {
                        const auto path = (std::filesystem::path{root} / "LLVM" / "bin" / name).u8string();
                        if (auto executable = resolveExecutable({path.begin(), path.end()}); !executable.empty()) {
                            return executable;
                        }
                    }
                }
#endif
            }
            return {};
        }
    }

    LanguageServers::LanguageServers() {
        subscriptions.subscribe(MainLoop::PROCESS, [this](const auto &) {
            updateInstallations();
            for (const auto &[key, client] : clients) {
                client->update();
            }
            std::erase_if(clients, [](const auto &entry) {
                return !entry.second->isRunning() || !entry.second->hasDocuments();
            });
        });
    }

    LanguageServers::~LanguageServers() { installationStop.request_stop(); }

    void LanguageServers::requestInstallation(
        const std::string &name,
        const std::filesystem::path &node) {
        if (!attemptedInstallations.insert(name).second) {
            return;
        }
        std::filesystem::path python;
        std::filesystem::path npm;
        std::filesystem::path go;
        if (name == "pylsp") {
            python = resolveExecutable("python3");
            if (python.empty()) {
                python = resolveExecutable("python");
            }
        } else if (name == "gopls") {
            go = resolveExecutable("go");
        } else if (name == "typescript-language-server") {
#ifdef _WIN32
            if (!node.empty()) {
                const auto script = node.parent_path() / "node_modules" / "npm" / "bin" / "npm-cli.js";
                std::error_code error;
                if (std::filesystem::is_regular_file(script, error)) {
                    npm = script;
                }
            }
#else
            npm = resolveExecutable("npm");
#endif
        }
        installations.emplace(
            name,
            std::async(std::launch::async, [name, python, go, node, npm, stop = installationStop.get_token()] {
                ServerInstaller::install(name, python, go, node, npm, stop);
            }));
    }

    void LanguageServers::updateInstallations() {
        auto entry = installations.begin();
        while (entry != installations.end()) {
            auto &[name, result] = *entry;
            if (result.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
                ++entry;
                continue;
            }
            auto documents = pendingDocuments.extract(name);
            try {
                result.get();
                if (!documents.empty()) {
                    for (const auto &[windowId, root, path] : documents.mapped()) {
                        ctx().events.pushFrom(windowId, LANGUAGE_SERVER_INSTALLED, {root, path});
                    }
                }
            } catch (const std::exception &error) {
                const std::string reason{error.what()};
                ctx().events.push(
                    LOG_MESSAGE,
                    {LogLevel::ERROR,
                     std::vformat(_T("source_lsp_install_failed"), std::make_format_args(name, reason))});
            }
            entry = installations.erase(entry);
        }
    }

    void LanguageServers::configure(
        std::map<
            std::string,
            std::vector<std::string>> commands) {
        this->commands = std::move(commands);
    }

    std::shared_ptr<LanguageClient> LanguageServers::forFile(
        const std::filesystem::path &root,
        const std::filesystem::path &path,
        const unique_id windowId) {
        const auto filename = path.filename().u8string();
        const std::string name{filename.begin(), filename.end()};
        const auto server = std::ranges::find_if(DEFAULTS, [&name](const auto &entry) {
            return entry.description.matches(name);
        });
        if (server == DEFAULTS.end()) {
            return {};
        }
        const auto workspace = root.empty() ? path.parent_path() : root;
        const auto key = std::pair{workspace, server->description.languageId};
        if (const auto found = clients.find(key); found != clients.end() && found->second->isRunning()) {
            return found->second;
        }

        auto description = server->description;
        const auto configured = commands.find(description.languageId);
        const auto override = std::getenv(server->environment);
        const auto hasOverride = override && *override;
        if (configured != commands.end()) {
            description.command = configured->second;
        } else if (hasOverride) {
            description.command.front() = override;
        }
        if (description.command.empty()) {
            return {};
        }
        CompilationDatabase database;
        const auto cpp = description.languageId == "cpp";
        const auto databaseArgument = std::ranges::find_if(description.command, [](const auto &argument) {
            return argument == COMPILATION_DATABASE_OPTION || (argument.starts_with(COMPILATION_DATABASE_OPTION) &&
                                                               argument.size() > COMPILATION_DATABASE_OPTION.size() &&
                                                               argument[COMPILATION_DATABASE_OPTION.size()] == '=');
        });
        if (cpp) {
            if (databaseArgument == description.command.end()) {
                database = findCompilationDatabase(workspace, path);
            } else {
                const auto value = *databaseArgument == COMPILATION_DATABASE_OPTION
                                       ? (std::next(databaseArgument) == description.command.end()
                                              ? std::string_view{}
                                              : std::string_view{*std::next(databaseArgument)})
                                       : std::string_view{*databaseArgument}.substr(
                                             COMPILATION_DATABASE_OPTION.size() + 1);
                if (!value.empty()) {
                    database = readCompilationDatabase(workspace / pathFromUtf8(value), workspace, path);
                }
            }
        }
        const auto explicitDatabase = databaseArgument != description.command.end();
        const auto defaultClangd = cpp && configured == commands.end() && !hasOverride;
        auto executable = defaultClangd ? resolveClangd(database.compiler)
                                        : resolveExecutable(description.command.front());
        if (!defaultClangd && cpp && executable.empty()) {
            executable = resolveClangd(database.compiler);
            description.command.front() = server->description.command.front();
        }
#ifdef _WIN32
        if (executable.empty() && description.command.front() == "typescript-language-server") {
            executable = resolveExecutable("typescript-language-server.cmd");
        }
#endif
        if (!executable.empty()) {
#ifdef _WIN32
            if (executable.extension() == ".cmd" && server->description.languageId == "javascript") {
                const auto node = resolveExecutable("node");
                const auto cli = executable.parent_path() / "node_modules" / "typescript-language-server" / "lib" /
                                 "cli.mjs";
                std::error_code error;
                if (!node.empty() && std::filesystem::is_regular_file(cli, error)) {
                    const auto program = node.u8string();
                    const auto script = cli.u8string();
                    description.command.front().assign(program.begin(), program.end());
                    description.command.insert(std::next(description.command.begin()), {script.begin(), script.end()});
                } else {
                    executable.clear();
                }
            } else
#endif
            {
                const auto utf8 = executable.u8string();
                description.command.front().assign(utf8.begin(), utf8.end());
            }
        }
        if (executable.empty()) {
            const auto &name = server->description.command.front();
            const auto node = name == "typescript-language-server" ? resolveExecutable("node")
                                                                   : std::filesystem::path{};
            auto installed = ServerInstaller::installedCommand(name, node);
            if (installed.empty()) {
                requestInstallation(name, node);
                if (installations.contains(name)) {
                    pendingDocuments[name].emplace(windowId, workspace, path);
                }
                return {};
            }
            const auto &arguments = cpp ? description.command : server->description.command;
            installed.insert(installed.end(), std::next(arguments.begin()), arguments.end());
            description.command = std::move(installed);
        }

        if (cpp && !explicitDatabase && !database.directory.empty()) {
            const auto directory = database.directory.u8string();
            description.command.push_back(
                std::string{COMPILATION_DATABASE_OPTION} + "=" + std::string{directory.begin(), directory.end()});
        }

        auto client = std::make_shared<LanguageClient>(description);
        if (!client->start(workspace)) {
            return {};
        }
        clients.insert_or_assign(key, client);
        return client;
    }
}
