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
#include <windows.h>
#endif

module etabli.edit.projects.flutter.helper;

import std;
import etabli.edit.launch_profile;
import etabli.edit.projects.flutter.actions;
import etabli.json;
import etabli.locale;
import etabli.process_runner;

namespace etabli::edit {
    namespace {
#ifdef _WIN32
        constexpr std::string_view flutter{"cmd.exe /d /v:off /c flutter.bat"};
#else
        constexpr std::string_view flutter{"flutter"};
#endif

        std::optional<JsonDocument> readDeviceList(const std::string &output) {
            for (std::size_t begin = 0; begin < output.size();) {
                const auto next = output.find('\n', begin);
                const auto line = std::string_view{output}.substr(begin, next - begin);
                if (line.starts_with('[')) {
                    const auto end = line == "[" ? output.find("\n]", next) : next;
                    if (end != std::string::npos) {
                        const auto length = end - begin + (line == "[" ? 2 : 0);
                        auto document = JsonDocument::tryParse(output.substr(begin, length));
                        if (document && document->getRoot().isArray()) {
                            return document;
                        }
                    }
                }
                if (next == std::string::npos) {
                    break;
                }
                begin = next + 1;
            }
            return std::nullopt;
        }

        FlutterDiscovery parseDevices(
            const std::string &output,
            int exitCode,
            bool hasWebDirectory) {
            FlutterDiscovery result{.exitCode = exitCode};
            if (exitCode != 0) {
                return result;
            }
            const auto document = readDeviceList(output);
            if (!document) {
                return result;
            }
            for (const auto device : document->getRoot().getValues()) {
                const auto id = device["id"].getString();
                if (id.empty() || !device["isSupported"].getBoolean(true) ||
                    std::ranges::contains(result.devices, id, &FlutterDevice::id)) {
                    continue;
                }
                result.devices.push_back({id, device["name"].getString(id), device["targetPlatform"].getString()});
            }
            if (hasWebDirectory &&
                !std::ranges::contains(result.devices, std::string{"web-server"}, &FlutterDevice::id)) {
                result.devices.push_back({"web-server", "Web Server", "web"});
            }
            result.parsed = true;
            return result;
        }
    }

    FlutterHelper::FlutterHelper(std::filesystem::path directory) : directory{std::move(directory)} {}

    std::unique_ptr<ProcessRunner> FlutterHelper::discover(
        ProcessRunner::LineCallback onLine,
        std::function<void(FlutterDiscovery)> onComplete) const {
        auto output = std::make_shared<std::string>();
        std::error_code error;
        const auto hasWebDirectory = std::filesystem::is_directory(directory / "web", error);
        return std::make_unique<ProcessRunner>(
            std::string{flutter} + " devices --machine",
            directory,
            [output, onLine = std::move(onLine)](ProcessStreamType stream, const std::string &line) {
                if (stream == ProcessStreamType::STDOUT) {
                    output->append(line);
                    output->push_back('\n');
                } else {
                    onLine(stream, line);
                }
            },
            [output, onComplete = std::move(onComplete), hasWebDirectory](int code) {
                onComplete(parseDevices(*output, code, hasWebDirectory));
            });
    }

    std::unique_ptr<ProcessRunner> FlutterHelper::run(
        const LaunchProfile &profile,
        ProcessRunner::LineCallback onLine,
        ProcessRunner::ExitCallback onExit) const {
        auto command = std::vector<std::string>{};
        auto environment = profile.environment;
#ifdef _WIN32
        if (profile.id.empty()) {
            constexpr auto deviceCharacters = std::string_view{
                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.:[]"};
            if (profile.device.find_first_not_of(deviceCharacters) != std::string::npos) {
                throw std::invalid_argument(_T("launch_target_invalid"));
            }
            return std::make_unique<ProcessRunner>(
                std::string{flutter} + " run --machine -d " + profile.device,
                profile.directory,
                std::move(onLine),
                std::move(onExit),
                true);
        }
        auto path = std::vector<wchar_t>(32768);
        const auto length = SearchPathW(
            nullptr,
            L"flutter.bat",
            nullptr,
            static_cast<DWORD>(path.size()),
            path.data(),
            nullptr);
        if (length > 0 && length < path.size()) {
            auto error = std::error_code{};
            const auto launcher = std::filesystem::canonical(std::filesystem::path{path.data()}, error);
            if (!error) {
                const auto cache = launcher.parent_path() / "cache";
                const auto dart = cache / "dart-sdk" / "bin" / "dart.exe";
                const auto snapshot = cache / "flutter_tools.snapshot";
                if (std::filesystem::is_regular_file(dart, error) &&
                    std::filesystem::is_regular_file(snapshot, error)) {
                    const auto executable = dart.u8string();
                    const auto tool = snapshot.u8string();
                    command = {
                        std::string{executable.begin(), executable.end()},
                        std::string{tool.begin(), tool.end()}};
                }
            }
        }
        if (command.empty()) {
            throw std::runtime_error(_T("launch_flutter_sdk_missing"));
        }
#else
        command.emplace_back("flutter");
#endif
        command.insert(command.end(), {"run", "--machine", "-d", profile.device, "--target", profile.target});
        command.insert(command.end(), profile.arguments.begin(), profile.arguments.end());
        return std::make_unique<ProcessRunner>(
            command,
            profile.directory,
            std::move(onLine),
            std::move(onExit),
            true,
            std::function<void(std::string_view)>{},
            std::move(environment));
    }

    std::string_view FlutterHelper::buildTarget(std::string_view platform) {
        if (platform.starts_with("android-")) {
            return "apk";
        }
        if (platform == "web" || platform == "web-javascript") {
            return "web";
        }
#if defined(_WIN32)
        if (platform.starts_with("windows-")) {
            return "windows";
        }
#elif defined(__linux__)
        if (platform.starts_with("linux-")) {
            return "linux";
        }
#endif
        return {};
    }

    std::unique_ptr<ProcessRunner> FlutterHelper::build(
        std::string_view platform,
        ProcessRunner::LineCallback onLine,
        ProcessRunner::ExitCallback onExit) const {
        const auto target = buildTarget(platform);
        if (target.empty()) {
            throw std::invalid_argument("Unsupported Flutter build platform");
        }
        return std::make_unique<ProcessRunner>(
            std::format("{} build {}", flutter, target),
            directory,
            std::move(onLine),
            std::move(onExit));
    }

    bool FlutterHelper::send(
        const ProcessRunner &process,
        int requestId,
        const char *method,
        const std::string &appId,
        bool hotRestart) {
        JsonDocument request;
        const auto message = request.getRoot();
        message.set("id", requestId);
        message.set("method", method);
        const auto params = message.setObject("params");
        params.set("appId", appId);
        if (hotRestart) {
            params.set("fullRestart", true);
            params.set("reason", "manual");
        }
        return process.writeInput("[" + request.dump(-1) + "]\n");
    }
}
