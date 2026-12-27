module etabli.edit.projects.flutter.helper;

import std;
import etabli.edit.projects.flutter.actions;
import etabli.json;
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
        const std::string &device,
        ProcessRunner::LineCallback onLine,
        ProcessRunner::ExitCallback onExit) const {
        std::ostringstream command;
        command << flutter << " run --machine -d ";
#ifdef _WIN32
        constexpr std::string_view deviceCharacters{
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.:[]"};
        if (device.find_first_not_of(deviceCharacters) != std::string::npos) {
            throw std::invalid_argument("Invalid Flutter device identifier");
        }
        command << device;
#else
        command << std::quoted(device);
#endif
        return std::make_unique<ProcessRunner>(command.str(), directory, std::move(onLine), std::move(onExit), true);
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
