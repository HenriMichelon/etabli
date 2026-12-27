module etabli.edit.projects.cmake.build_config;

import std;
import etabli.json;

namespace etabli::edit {

    namespace {
        bool isOnPath(const std::string &name) {
            const auto *paths = std::getenv("PATH");
            if (paths == nullptr) {
                return false;
            }
#ifdef _WIN32
            constexpr auto separator = ';';
#else
            constexpr auto separator = ':';
#endif
            const auto directories = std::string{paths};
            for (std::size_t start = 0; start <= directories.size();) {
                const auto end = std::min(directories.find(separator, start), directories.size());
                auto directory = directories.substr(start, end - start);
                if (directory.size() >= 2 && directory.front() == '"' && directory.back() == '"') {
                    directory = directory.substr(1, directory.size() - 2);
                }
                auto path = std::filesystem::path{directory} / name;
#ifdef _WIN32
                if (!path.has_extension()) {
                    path += ".exe";
                }
#endif
                auto error = std::error_code{};
                if (std::filesystem::is_regular_file(path, error)) {
                    return true;
                }
                start = end + 1;
            }
            return false;
        }
    }

    std::string BuildConfig::detectDefaultCompiler(const std::string &clangName) {
#ifdef _WIN32
        if (!detectVisualStudioGenerator().empty() || isOnPath(Commands::MSVC_EXECUTABLE)) {
            return Commands::MSVC_EXECUTABLE;
        }
#endif
        return detectLlvmTool(clangName);
    }

    std::string BuildConfig::detectDefaultDebugger() {
        if (isOnPath(Commands::GDB_EXECUTABLE)) {
            return "GDB";
        }
#ifdef _WIN32
        return "LLDB";
#else
        return isOnPath(detectLlvmTool(Commands::LLDB_EXECUTABLE)) ? "LLDB" : "GDB";
#endif
    }

    std::string BuildConfig::detectVisualStudioGenerator() {
#ifdef _WIN32
        return "Visual Studio 17 2022";
#else
        return {};
#endif
    }

    std::string BuildConfig::detectLlvmTool(const std::string &name) {
        for (const auto *suffix : {"-23", "-22", "-21"}) {
            const auto candidate = name + suffix;
            if (isOnPath(candidate)) {
                return candidate;
            }
        }
        return name;
    }

    std::string BuildConfig::configureParams(const std::string &buildType) const {
        if (generator.starts_with("Visual Studio ")) {
            return std::format(Commands::CMAKE_CONFIGURE_VISUAL_STUDIO_PARAMS, generator, buildType);
        }
        return std::format(Commands::CMAKE_CONFIGURE_PARAMS, generator, cCompiler, cxxCompiler, buildType);
    }

    std::filesystem::path BuildConfig::buildDirectory(const std::string &buildType) {
        if (buildType.empty()) {
            return DEFAULT_BUILD_DIRECTORY;
        }
        auto suffix = buildType;
        std::ranges::transform(suffix, suffix.begin(), [](const unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return DEFAULT_BUILD_DIRECTORY + "-" + suffix;
    }

    std::vector<BuildConfig> BuildConfig::CONFIGS{BuildConfig{}};

    std::vector<std::string> BuildConfig::names(const std::vector<BuildConfig> &configs) {
        auto names = std::vector<std::string>{};
        names.reserve(configs.size());
        for (const auto &config : configs) {
            names.push_back(config.name);
        }
        return names;
    }

    std::vector<std::string> BuildConfig::names() { return names(CONFIGS); }

    const BuildConfig &BuildConfig::get(const std::string &name) {
        const auto it = std::ranges::find(CONFIGS, name, &BuildConfig::name);
        if (it != CONFIGS.end()) {
            return *it;
        }
        if (CONFIGS.empty()) {
            CONFIGS.push_back(BuildConfig{});
        }
        return CONFIGS.front();
    }

    void BuildConfig::set(const std::vector<BuildConfig> &configs) {
        CONFIGS = configs;
        std::erase_if(CONFIGS, [](const auto &config) { return config.name.empty(); });
        if (CONFIGS.empty()) {
            CONFIGS.push_back(BuildConfig{});
        }
    }

    void BuildConfig::load(const etabli::JsonValue &root) {
        if (!root.contains(CONFIGS_KEY)) {
            return;
        }
        auto configs = std::vector<BuildConfig>{};
        for (const auto &entry : root[CONFIGS_KEY].getValues()) {
            const auto defaults = BuildConfig{};
            configs.push_back(
                {.name = entry.getString("name", defaults.name),
                 .cmake = entry.getString("cmake", defaults.cmake),
                 .generator = entry.getString("generator", defaults.generator),
                 .cCompiler = entry.getString("cCompiler", defaults.cCompiler),
                 .cxxCompiler = entry.getString("cxxCompiler", defaults.cxxCompiler),
                 .debugger = entry.getString("debugger", defaults.debugger),
                 .debuggerExecutable = entry.getString("debuggerExecutable", defaults.debuggerExecutable)});
#ifdef _WIN32
            auto &config = configs.back();
            if (root.getInteger("buildDebuggerDefaultsVersion", 0) < 1 && config.name == DEFAULT_NAME &&
                config.debugger == "GDB" &&
                (config.debuggerExecutable == Commands::GDB_EXECUTABLE || config.debuggerExecutable == "gdb.exe") &&
                DEFAULT_DEBUGGER == "LLDB") {
                config.debugger = DEFAULT_DEBUGGER;
                config.debuggerExecutable = DEFAULT_DEBUGGER_EXECUTABLE;
            }
            const auto legacyMsvc = config.cCompiler == Commands::MSVC_EXECUTABLE &&
                                    config.cxxCompiler == Commands::MSVC_EXECUTABLE;
            const auto legacyClang = config.cCompiler == Commands::CLANG_EXECUTABLE &&
                                     config.cxxCompiler == Commands::CLANGXX_EXECUTABLE;
            if (!root.contains("buildToolchainDefaultsVersion") && config.name == DEFAULT_NAME &&
                config.generator == GENERATOR_NINJA && (legacyMsvc || legacyClang) &&
                !GENERATOR_VISUAL_STUDIO.empty()) {
                config.generator = GENERATOR_VISUAL_STUDIO;
                config.cCompiler = Commands::MSVC_EXECUTABLE;
                config.cxxCompiler = Commands::MSVC_EXECUTABLE;
            }
#endif
        }
        set(configs);
    }

    void BuildConfig::save(const etabli::JsonValue &root) {
        root.set("buildDebuggerDefaultsVersion", 1);
        root.set("buildToolchainDefaultsVersion", 2);
        const auto configs = root.setArray(CONFIGS_KEY);
        for (const auto &config : CONFIGS) {
            const auto entry = configs.addObject();
            entry.set("name", config.name);
            entry.set("cmake", config.cmake);
            entry.set("generator", config.generator);
            entry.set("cCompiler", config.cCompiler);
            entry.set("cxxCompiler", config.cxxCompiler);
            entry.set("debugger", config.debugger);
            entry.set("debuggerExecutable", config.debuggerExecutable);
        }
    }

}
