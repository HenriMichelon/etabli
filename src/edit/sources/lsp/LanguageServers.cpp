module etabli.edit.sources.lsp_servers;

import etabli.main_loop;

namespace etabli::edit {
    namespace {
        struct ServerDefaults {
            LanguageServerDescription description;
            const char *environment;
        };

        const std::vector<ServerDefaults> DEFAULTS{
            {{.language = "C++",
              .languageId = "cpp",
              .fileExtensions = {"c",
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
    }

    LanguageServers::LanguageServers() {
        subscriptions.subscribe(MainLoop::PROCESS, [this](const auto &) {
            for (const auto &[key, client] : clients) {
                client->update();
            }
            std::erase_if(clients, [](const auto &entry) {
                return !entry.second->isRunning() || !entry.second->hasDocuments();
            });
        });
    }

    void LanguageServers::configure(std::map<std::string,
                                             std::vector<std::string>> commands) {
        this->commands = std::move(commands);
    }

    std::shared_ptr<LanguageClient> LanguageServers::forFile(const std::filesystem::path &root,
                                                             const std::filesystem::path &path) {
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
        if (const auto configured = commands.find(description.languageId); configured != commands.end()) {
            description.command = configured->second;
        } else if (const auto override = std::getenv(server->environment); override && *override) {
            description.command.front() = override;
        }
        if (description.command.empty()) {
            return {};
        }
        const auto executable = resolveExecutable(description.command.front());
        if (executable.empty()) {
            return {};
        }
        const auto utf8 = executable.u8string();
        description.command.front().assign(utf8.begin(), utf8.end());

        auto client = std::make_shared<LanguageClient>(description);
        if (!client->start(workspace)) {
            return {};
        }
        clients.insert_or_assign(key, client);
        return client;
    }
}
