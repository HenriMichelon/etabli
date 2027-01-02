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

module etabli.edit.projects.cmake.helper;

import std;
import etabli.json;
import etabli.process_options;
import etabli.process_runner;
import etabli.locale;

import etabli.edit.projects.cmake.build_config;
import etabli.edit.projects.cmake.commands;

namespace etabli::edit {
    namespace {
        constexpr char NAMED_ALL_TARGET[] = "All (target)";

#ifdef __linux__
        std::string quoteProcessArgument(const std::string_view argument) {
            auto quoted = std::string{"\""};
            for (const auto character : argument) {
                if (character == '\\' || character == '"') {
                    quoted += '\\';
                }
                quoted += character;
            }
            quoted += '"';
            return quoted;
        }
#endif

        std::string cmakeProcessCommand(
            const std::string &command,
            [[maybe_unused]] etabli::ProcessEnvironment &environment) {
#ifdef __linux__
            const auto *shell = std::getenv("SHELL");
            if (shell != nullptr && *shell != '\0') {
                const auto fish = std::filesystem::path{shell}.filename() == "fish";
                auto result = quoteProcessArgument(shell) + " -ic " +
                              quoteProcessArgument(fish ? "exec env -- $argv" : "exec env -- \"$@\"");
                if (!fish) {
                    result += " edit-cmake";
                }
                for (const auto &[name, value] : environment) {
                    result += " " + quoteProcessArgument(name + "=" + value);
                }
                environment.clear();
                return result + " " + command;
            }
#endif
            return command;
        }
    }

    void CMakeHelper::build(
        const std::string &target,
        std::function<void(bool success)> onDone) {
        const auto cores = std::thread::hardware_concurrency();
        const auto threadCount = cores > 2u ? cores - 2u : 1u;
        const auto targetArgument = target == Commands::CMAKE_ALL_TARGET
                                        ? std::string{}
                                        : std::format(
                                              Commands::CMAKE_BUILD_TARGET,
                                              target == NAMED_ALL_TARGET ? Commands::CMAKE_ALL_TARGET : target);
        const auto command = std::format(
            Commands::CMAKE_BUILD,
            config.cmake,
            buildDir.string(),
            targetArgument,
            std::to_string(threadCount),
            buildType,
            CMAKE_BUILD_PARAMS);
        if (onBuildLine) {
            onBuildLine(etabli::ProcessStreamType::STDOUT, command);
        }
        auto environment = config.environment;
        auto processCommand = cmakeProcessCommand(command, environment);
        buildProcess = std::make_unique<etabli::ProcessRunner>(
            std::move(processCommand),
            directory,
            onBuildLine,
            [onDone](const int exitCode) {
                if (onDone) {
                    onDone(exitCode == 0);
                }
            },
            false,
            std::function<void(std::string_view)>{},
            std::move(environment));
    }

    void CMakeHelper::writeFileApiQuery() const {
        if (!std::filesystem::is_regular_file(directory / "CMakeLists.txt")) {
            return;
        }
        const auto queryDir = directory / buildDir / ".cmake/api/v1/query/client-etabli";
        const auto queryFile = queryDir / "query.json";
        if (std::filesystem::exists(queryFile)) {
            return;
        }
        std::filesystem::create_directories(queryDir);
        auto query = std::ofstream{queryFile};
        query << R"({"requests":[{"kind":"codemodel","version":2}]})";
        query.close();
        if (!query) {
            throw std::runtime_error(etabli::_T("cmake_file_api_query_error"));
        }
    }

    void CMakeHelper::configureFileApi(std::function<void(bool success)> onDone) {
        writeFileApiQuery();
        auto params = config.configureParams(buildType);
        auto cache = std::ifstream{directory / buildDir / "CMakeCache.txt"};
        auto line = std::string{};
        while (std::getline(cache, line)) {
            constexpr auto prefix = std::string_view{"CMAKE_GENERATOR:INTERNAL="};
            if (line.starts_with(prefix)) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (line.substr(prefix.size()) != config.generator) {
                    params = "--fresh " + params;
                }
                break;
            }
        }
        const auto command = std::format(Commands::CMAKE_CONFIGURE, config.cmake, buildDir.string(), params);
        if (onLine) {
            onLine(etabli::ProcessStreamType::STDOUT, command);
        }
        auto environment = config.environment;
        auto processCommand = cmakeProcessCommand(command, environment);
        configureProcess = std::make_unique<etabli::ProcessRunner>(
            std::move(processCommand),
            directory,
            onLine,
            [this, onDone](const int exitCode) {
                if (exitCode == 0) {
                    writeCompilationDatabase();
                }
                if (onDone) {
                    onDone(exitCode == 0);
                }
            },
            false,
            std::function<void(std::string_view)>{},
            std::move(environment));
    }

    static std::filesystem::path findIndexFile(const std::filesystem::path &replyDir) {
        if (!std::filesystem::exists(replyDir)) {
            return {};
        }
        auto latest = std::filesystem::path{};
        for (const auto &entry : std::filesystem::directory_iterator{replyDir}) {
            const auto filename = entry.path().filename().string();
            if (filename.starts_with("index-") && entry.path().extension() == ".json") {

                if (latest.empty() || filename > latest.filename().string()) {
                    latest = entry.path();
                }
            }
        }
        return latest;
    }

    void CMakeHelper::reportFileApiError(const std::exception &error) const {
        if (onLine) {
            const auto reason = std::string{error.what()};
            onLine(
                etabli::ProcessStreamType::STDERR,
                std::vformat(etabli::_T("log_cmake_reply_error"), std::make_format_args(reason)));
        }
    }

    void CMakeHelper::writeCompilationDatabase() const {

        if (!config.generator.starts_with("Visual Studio ")) {
            return;
        }
        try {
            const auto replyDir = directory / buildDir / ".cmake/api/v1/reply";
            const auto indexFile = findIndexFile(replyDir);
            if (indexFile.empty()) {
                return;
            }
            const auto index = etabli::JsonDocument::load(indexFile.string());
            const auto reference = index.getRoot()["reply"]["client-etabli"]["query.json"]["responses"][0];
            const auto filename = reference.getString("jsonFile", "");
            if (filename.empty()) {
                return;
            }
            const auto model = etabli::JsonDocument::load((replyDir / filename).string());
            const auto root = model.getRoot();
            const auto sourceRoot = std::filesystem::path{root["paths"].getString("source", directory.string())};
            const auto binaryRoot = std::filesystem::path{
                root["paths"].getString("build", (directory / buildDir).string())};
            const auto database = etabli::JsonDocument::parse("[]");
            auto seen = std::set<std::filesystem::path>{};
            const auto quote = [](const std::filesystem::path &path) {
                auto text = path.generic_string();
                auto result = std::string{"\""};
                for (const auto c : text) {
                    if (c == '"') {
                        result += '\\';
                    }
                    result += c;
                }
                return result + '"';
            };
            for (const auto &configuration : root["configurations"].getValues()) {
                if (configuration.getString("name", "") != buildType) {
                    continue;
                }
                for (const auto &target : configuration["targets"].getValues()) {
                    const auto targetDoc = etabli::JsonDocument::load(
                        (replyDir / target.getString("jsonFile", "")).string());
                    const auto data = targetDoc.getRoot();
                    const auto groups = data["compileGroups"];
                    for (const auto &source : data["sources"].getValues()) {
                        const auto groupIndex = source.getInteger("compileGroupIndex", -1);
                        if (groupIndex < 0 || groupIndex >= groups.getSize()) {
                            continue;
                        }
                        const auto group = groups[groupIndex];
                        const auto language = group.getString("language", "");
                        if (language != "C" && language != "CXX") {
                            continue;
                        }
                        const auto path = std::filesystem::path{source.getString("path", "")};
                        if (path.empty()) {
                            continue;
                        }
                        const auto file = (path.is_absolute() ? path : sourceRoot / path).lexically_normal();
                        if (!seen.insert(file).second) {
                            continue;
                        }
                        auto command = std::string{"clang-cl.exe /nologo "} + (language == "CXX" ? "/TP" : "/TC");
                        for (const auto &fragment : group["compileCommandFragments"].getValues()) {
                            command += ' ' + fragment.getString("fragment", "");
                        }
                        const auto extension = file.extension().string();
                        if (extension == ".ixx" || extension == ".cppm" || extension == ".mpp") {
                            command += " /clang:-x /clang:c++-module";
                        }
                        for (const auto &include : group["includes"].getValues()) {
                            command += " /I" + quote(include.getString("path", ""));
                        }
                        for (const auto &define : group["defines"].getValues()) {
                            auto text = define.getString("define", "");
                            auto escaped = std::string{};
                            for (const auto c : text) {
                                if (c == '\\' || c == '"') {
                                    escaped += '\\';
                                }
                                escaped += c;
                            }
                            command += " /D\"" + escaped + '"';
                        }
                        command += ' ' + quote(file);
                        const auto entry = database.getRoot().addObject();
                        entry.set("directory", binaryRoot.generic_string());
                        entry.set("file", file.generic_string());
                        entry.set("command", command);
                    }
                }
            }
            database.save((directory / buildDir / "compile_commands.json").string());
        } catch (const std::exception &e) {
            reportFileApiError(e);
        }
    }

    std::optional<std::filesystem::path> CMakeHelper::getTargetExecutable(const std::string &target) const {
        if (target == Commands::CMAKE_ALL_TARGET) {
            return std::nullopt;
        }
        const auto targetName = target == NAMED_ALL_TARGET ? Commands::CMAKE_ALL_TARGET : target;
        constexpr auto EXECUTABLE_TYPE{"EXECUTABLE"};
        const auto replyDir = directory / buildDir / ".cmake/api/v1/reply";
        try {
            const auto indexFile = findIndexFile(replyDir);
            if (indexFile.empty()) {
                return std::nullopt;
            }
            const auto indexDoc = etabli::JsonDocument::load(indexFile.string());
            const auto codemodelRef = indexDoc.getRoot()["reply"]["client-etabli"]["query.json"]["responses"][0];
            if (!codemodelRef.isValid()) {
                return std::nullopt;
            }
            const auto codemodelFile = replyDir / codemodelRef.getString("jsonFile", "");
            if (!std::filesystem::exists(codemodelFile)) {
                return std::nullopt;
            }
            const auto codemodelDoc = etabli::JsonDocument::load(codemodelFile.string());
            for (const auto &config : codemodelDoc.getRoot()["configurations"].getValues()) {
                const auto name = config.getString("name", "");
                if (!name.empty() && name != buildType) {
                    continue;
                }
                for (const auto &entry : config["targets"].getValues()) {
                    if (entry.getString("name", "") != targetName) {
                        continue;
                    }
                    const auto targetFile = replyDir / entry.getString("jsonFile", "");
                    if (!std::filesystem::exists(targetFile)) {
                        continue;
                    }
                    const auto targetDoc = etabli::JsonDocument::load(targetFile.string());
                    const auto targetRoot = targetDoc.getRoot();
                    if (targetRoot.getString("type", "") != EXECUTABLE_TYPE) {
                        continue;
                    }
                    const auto artifact = targetRoot["artifacts"][0].getString("path", "");
                    if (artifact.empty()) {
                        continue;
                    }
                    const auto path = std::filesystem::path{artifact};
                    return path.is_absolute() ? path : directory / buildDir / path;
                }
            }
        } catch (const std::exception &e) {
            reportFileApiError(e);
        }
        return std::nullopt;
    }

    std::vector<CMakeHelper::Dependency> CMakeHelper::getDependencies() const {
        auto dependencies = std::vector<Dependency>{};
        try {
            const auto replyDir = directory / buildDir / ".cmake/api/v1/reply";
            const auto indexFile = findIndexFile(replyDir);
            if (indexFile.empty()) {
                return dependencies;
            }
            const auto index = etabli::JsonDocument::load(indexFile.string());
            const auto reference = index.getRoot()["reply"]["client-etabli"]["query.json"]["responses"][0];
            const auto filename = reference.getString("jsonFile", "");
            if (filename.empty()) {
                return dependencies;
            }
            const auto document = etabli::JsonDocument::load((replyDir / filename).string());
            const auto root = document.getRoot();
            const auto source = std::filesystem::path{root["paths"].getString("source", directory.string())};

            auto excluded = std::vector<std::filesystem::path>{std::filesystem::weakly_canonical(directory / buildDir)};
            auto cache = std::ifstream{directory / buildDir / "CMakeCache.txt"};
            auto line = std::string{};
            while (std::getline(cache, line)) {
                const auto colon = line.find(':');
                const auto equals = line.find('=', colon);
                if (colon == std::string::npos || equals == std::string::npos) {
                    continue;
                }
                const auto key = line.substr(0, colon);
                if (key != "FETCHCONTENT_BASE_DIR" && !key.starts_with("FETCHCONTENT_SOURCE_DIR_")) {
                    continue;
                }
                const auto value = line.substr(equals + 1);
                if (value.empty()) {
                    continue;
                }
                excluded.push_back(std::filesystem::weakly_canonical(source / value));
            }
            auto seen = std::set<std::filesystem::path>{};
            for (const auto &configuration : root["configurations"].getValues()) {
                const auto directories = configuration["directories"];
                for (const auto &project : configuration["projects"].getValues()) {
                    if (!project.contains("parentIndex")) {
                        continue;
                    }
                    const auto indexes = project["directoryIndexes"];
                    if (indexes.getSize() == 0) {
                        continue;
                    }
                    const auto index = indexes[0].getInteger(-1);
                    if (index < 0 || index >= directories.getSize()) {
                        continue;
                    }
                    const auto path = directories[index].getString("source", "");
                    if (path.empty()) {
                        continue;
                    }
                    auto error = std::error_code{};
                    const auto resolved = std::filesystem::weakly_canonical(source / path, error);
                    if (error || !std::filesystem::is_directory(resolved, error)) {
                        continue;
                    }
                    const auto fetched = std::ranges::any_of(excluded, [&resolved](const auto &base) {
                        const auto relative = resolved.lexically_relative(base);
                        return !relative.empty() && *relative.begin() != "..";
                    });
                    const auto binary = std::filesystem::weakly_canonical(
                        directory / buildDir / directories[index].getString("build", ""),
                        error);
                    const auto fetchedBinary = !error && (std::ranges::find(binary, std::filesystem::path{"_deps"}) !=
                                                              binary.end() ||
                                                          std::ranges::any_of(
                                                              excluded | std::views::drop(1),
                                                              [&binary](const auto &base) {
                                                                  const auto relative = binary.lexically_relative(base);
                                                                  return !relative.empty() && *relative.begin() != "..";
                                                              }));
                    if (fetched || fetchedBinary ||
                        std::ranges::find(resolved, std::filesystem::path{"_deps"}) != resolved.end()) {
                        continue;
                    }
                    if (!seen.insert(resolved).second) {
                        continue;
                    }
                    dependencies.push_back({project.getString("name", resolved.filename().string()), resolved});
                }
            }
            std::ranges::sort(dependencies, {}, &Dependency::name);
        } catch (const std::exception &e) {
            reportFileApiError(e);
        }
        return dependencies;
    }

    std::list<std::string> CMakeHelper::getTargets() const {
        auto targets = std::list<std::string>{};
        const auto replyDir = directory / buildDir / ".cmake/api/v1/reply";
        try {
            const auto indexFile = findIndexFile(replyDir);
            if (indexFile.empty()) {
                return targets;
            }
            const auto indexDoc = etabli::JsonDocument::load(indexFile.string());
            const auto codemodelRef = indexDoc.getRoot()["reply"]["client-etabli"]["query.json"]["responses"][0];
            if (!codemodelRef.isValid()) {
                return targets;
            }

            const auto codemodelFile = replyDir / codemodelRef.getString("jsonFile", "");
            if (!std::filesystem::exists(codemodelFile)) {
                return targets;
            }

            const auto codemodelDoc = etabli::JsonDocument::load(codemodelFile.string());
            for (const auto &config : codemodelDoc.getRoot()["configurations"].getValues()) {
                const auto name = config.getString("name", "");
                if (!name.empty() && name != buildType) {
                    continue;
                }
                for (const auto &target : config["targets"].getValues()) {
                    auto targetName = target.getString("name", "");
                    if (!targetName.empty()) {
                        targets.push_back(std::move(targetName));
                    }
                }
            }
        } catch (const std::exception &e) {
            reportFileApiError(e);
        }

        targets.sort();
        targets.unique();
        if (const auto namedAll = std::ranges::find(targets, Commands::CMAKE_ALL_TARGET); namedAll != targets.end()) {
            *namedAll = NAMED_ALL_TARGET;
        }
        return targets;
    }
}
