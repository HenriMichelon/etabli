module;
#ifdef _WIN32
#include <winsock2.h>
#else
#include <cerrno>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

module etabli.edit.projects.golang.debug.session;

import std;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.edit.sources.debug_types;
import etabli.json;
import etabli.locale;
import etabli.process_runner;

namespace etabli::edit {
    namespace {
#ifdef _WIN32
        using Socket = SOCKET;
        constexpr auto INVALID_SOCKET_VALUE = INVALID_SOCKET;
#else
        using Socket = int;
        constexpr auto INVALID_SOCKET_VALUE = -1;
#endif

        std::string pathString(const std::filesystem::path &path) {
            const auto utf8 = path.u8string();
            return {utf8.begin(), utf8.end()};
        }

        std::optional<std::int64_t> parseId(std::string_view text) {
            std::int64_t value{};
            const auto end = text.data() + text.size();
            const auto result = std::from_chars(text.data(), end, value);
            if (result.ec == std::errc{} && result.ptr == end) {
                return value;
            }
            return std::nullopt;
        }
    }

    DelveDebugSession::DelveDebugSession(
        std::filesystem::path directory,
        std::string command)
        : directory{std::filesystem::absolute(directory)},
          program{
              this->directory / "cmd" /
              std::filesystem::path{std::u8string{
                  command.begin(),
                  command.end()}}} {}

    DelveDebugSession::~DelveDebugSession() {
        closeConnection();
        process.reset();
        if (!buildDirectory.empty()) {
            std::error_code error;
            std::filesystem::remove_all(buildDirectory, error);
        }
    }

    void DelveDebugSession::launch(const std::vector<Breakpoint> &locations) {
        const auto temporary = std::filesystem::temp_directory_path();
        auto random = std::random_device{};
        for (auto attempt = 0; attempt < 16; ++attempt) {
            const auto candidate = temporary / std::format("etabli-delve-{:08x}{:08x}", random(), random());
            if (std::filesystem::create_directory(candidate)) {
                buildDirectory = candidate;
                break;
            }
        }
        if (buildDirectory.empty()) {
            throw std::runtime_error(_T("go_debug_build_directory_failed"));
        }

        for (const auto &[file, line] : locations) {
            breakpoints[file].insert(line);
        }
        setState(State::STARTING);
        deadline = std::chrono::steady_clock::now() + std::chrono::seconds{10};
        try {
            process = std::make_unique<ProcessRunner>(
                "dlv dap --listen=127.0.0.1:0",
                directory,
                [this](const ProcessStreamType stream, const std::string &line) {
                    const auto lock = std::lock_guard{processMutex};
                    constexpr auto prefix = std::string_view{"DAP server listening at: 127.0.0.1:"};
                    if (port == 0 && stream == ProcessStreamType::STDOUT && line.starts_with(prefix)) {
                        auto address = std::string_view{line}.substr(prefix.size());
                        if (address.ends_with('\r')) {
                            address.remove_suffix(1);
                        }
                        if (const auto value = parseId(address); value && *value > 0 && *value <= 65535) {
                            port = static_cast<unsigned short>(*value);
                            return;
                        }
                    }
                    processOutput += line + '\n';
                },
                [this](int) {
                    const auto lock = std::lock_guard{processMutex};
                    processExited = true;
                });
        } catch (const std::runtime_error &error) {
            throw std::runtime_error(_T("go_debug_start_failed") + " " + error.what());
        }
    }

    bool DelveDebugSession::connectToDelve(const unsigned short port) {
#ifdef _WIN32
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            return false;
        }
        winsockStarted = true;
        const auto handle = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, nullptr, 0, WSA_FLAG_NO_HANDLE_INHERIT);
#else
        const auto handle = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, IPPROTO_TCP);
#endif
        if (handle == INVALID_SOCKET_VALUE) {
            return false;
        }
        connection = static_cast<std::uintptr_t>(handle);
        auto address = sockaddr_in{};
        address.sin_family = AF_INET;
        address.sin_port = htons(port);
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
#ifdef _WIN32
        const DWORD timeout = 100;
        const auto *timeoutBytes = reinterpret_cast<const char *>(&timeout);
#else
        const auto timeout = timeval{0, 100000};
        const auto *timeoutBytes = &timeout;
#endif
        return setsockopt(handle, SOL_SOCKET, SO_SNDTIMEO, timeoutBytes, sizeof(timeout)) == 0 &&
               connect(handle, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) == 0;
    }

    void DelveDebugSession::closeConnection() {
        if (connection != INVALID_CONNECTION) {
#ifdef _WIN32
            closesocket(static_cast<Socket>(connection));
#else
            close(static_cast<Socket>(connection));
#endif
            connection = INVALID_CONNECTION;
        }
#ifdef _WIN32
        if (winsockStarted) {
            WSACleanup();
            winsockStarted = false;
        }
#endif
    }

    std::string DelveDebugSession::readOutput() {
        unsigned short listeningPort{};
        bool exited{};
        {
            const auto lock = std::lock_guard{processMutex};
            output += std::exchange(processOutput, {});
            listeningPort = port;
            exited = processExited;
        }

        if (getState() != State::TERMINATED && connection == INVALID_CONNECTION) {
            if (listeningPort && !exited && connectToDelve(listeningPort)) {
                deadline.reset();
                initialize();
            } else if (listeningPort || exited || (deadline && std::chrono::steady_clock::now() >= *deadline)) {
                output += _T("go_debug_start_failed") + '\n';
                finish();
            }
        }
        if (connection != INVALID_CONNECTION) {
            receive();
        }
        if (stopping && deadline && std::chrono::steady_clock::now() >= *deadline) {
            finish();
        }
        return std::exchange(output, {});
    }

    void DelveDebugSession::receive() {
        constexpr auto header = std::string_view{"Content-Length: "};
        constexpr std::size_t maxMessageSize = 16 * 1024 * 1024;
        const auto handle = static_cast<Socket>(connection);
        for (auto chunk = 0; chunk < 32 && connection != INVALID_CONNECTION; ++chunk) {
#ifdef _WIN32
            auto readable = fd_set{};
            FD_SET(handle, &readable);
            auto timeout = timeval{};
            const auto ready = select(0, &readable, nullptr, nullptr, &timeout);
#else
            auto descriptor = pollfd{handle, POLLIN, 0};
            const auto ready = poll(&descriptor, 1, 0);
            if (ready < 0 && errno == EINTR) {
                return;
            }
#endif
            if (ready == 0) {
                return;
            }
            char buffer[8192];
            const auto count = ready > 0 ? recv(handle, buffer, sizeof(buffer), 0) : -1;
            if (count <= 0) {
#ifndef _WIN32
                if (ready > 0 && errno == EINTR && count < 0) {
                    return;
                }
#endif
                finish();
                return;
            }

            input.append(buffer, static_cast<std::size_t>(count));
            while (connection != INVALID_CONNECTION) {
                const auto delimiter = input.find("\r\n\r\n");
                if (delimiter == std::string::npos && input.size() <= 128) {
                    break;
                }
                const auto size = input.starts_with(header) && delimiter <= 128 && delimiter >= header.size()
                                      ? parseId(
                                            std::string_view{input}.substr(header.size(), delimiter - header.size()))
                                      : std::nullopt;
                if (!size || *size <= 0 || static_cast<std::uint64_t>(*size) > maxMessageSize) {
                    output += _T("go_debug_protocol_failed") + '\n';
                    finish();
                    return;
                }
                const auto start = delimiter + 4;
                const auto length = static_cast<std::size_t>(*size);
                if (input.size() < start + length) {
                    break;
                }
                const auto message = JsonDocument::tryParse(input.substr(start, length));
                input.erase(0, start + length);
                if (!message) {
                    output += _T("go_debug_protocol_failed") + '\n';
                    finish();
                    return;
                }
                dispatch(message->getRoot());
            }
        }
    }

    void DelveDebugSession::request(
        const std::string &command,
        const Arguments &arguments,
        const Response &response) {
        if (connection == INVALID_CONNECTION) {
            if (response) {
                response({}, false);
            }
            return;
        }

        auto message = JsonDocument{};
        const auto root = message.getRoot();
        root.set("seq", ++sequence);
        root.set("type", "request");
        root.set("command", command);
        const auto params = root.setObject("arguments");
        if (arguments) {
            arguments(params);
        }
        if (response) {
            responses.emplace(sequence, response);
        }

        const auto body = message.dump();
        const auto packet = std::format("Content-Length: {}\r\n\r\n{}", body.size(), body);
        auto remaining = std::string_view{packet};
        while (!remaining.empty()) {
            const auto size = static_cast<int>(std::min<std::size_t>(remaining.size(), 8192));
#ifdef _WIN32
            const auto sent = send(static_cast<Socket>(connection), remaining.data(), size, 0);
#else
            const auto sent = send(static_cast<Socket>(connection), remaining.data(), size, MSG_NOSIGNAL);
            if (sent < 0 && errno == EINTR) {
                continue;
            }
#endif
            if (sent <= 0) {
                output += _T("go_debug_protocol_failed") + '\n';
                finish();
                return;
            }
            remaining.remove_prefix(static_cast<std::size_t>(sent));
        }
    }

    void DelveDebugSession::initialize() {
        request(
            "initialize",
            [](const JsonValue args) {
                args.set("adapterID", "go");
                args.set("linesStartAt1", true);
                args.set("columnsStartAt1", true);
                args.set("pathFormat", "path");
            },
            [this](JsonValue, const bool success) {
                if (stopping) {
                    return;
                }
                if (!success) {
                    finish();
                    return;
                }
                request(
                    "launch",
                    [this](const JsonValue args) {
                        args.set("mode", "debug");
                        args.set("program", pathString(program));
                        args.set("cwd", pathString(directory));
#ifdef _WIN32
                        args.set("output", pathString(buildDirectory / "debug.exe"));
#else
                        args.set("output", pathString(buildDirectory / "debug"));
#endif
                        args.set("outputMode", "remote");
                    },
                    [this](JsonValue, const bool launched) {
                        if (!launched) {
                            finish();
                        }
                    });
            });
    }

    void DelveDebugSession::dispatch(const JsonValue message) {
        const auto type = message["type"].getString();
        const auto body = message["body"];
        if (type == "response") {
            const auto success = message["success"].getBoolean();
            if (!success && !stopping) {
                output += message["command"].getString() + ": " +
                          body["error"]["format"].getString(message["message"].getString()) + '\n';
            }
            auto entry = responses.extract(message["request_seq"].getInteger());
            if (!entry.empty()) {
                entry.mapped()(body, success);
            }
            return;
        }
        if (type != "event") {
            return;
        }

        const auto event = message["event"].getString();
        if (event == "output") {
            output += body["output"].getString();
        } else if (event == "terminated") {
            stop();
        } else if (!stopping && event == "initialized") {
            initialized = true;
            for (const auto &[file, lines] : breakpoints) {
                sendBreakpoints(file, lines);
            }
            const auto snapshot = revision;
            request("configurationDone", {}, [this, snapshot](JsonValue, const bool success) {
                if (!success) {
                    finish();
                } else if (!stopping && snapshot == revision) {
                    setState(State::RUNNING);
                }
            });
        } else if (!stopping && event == "stopped") {
            ++revision;
            frameId.reset();
            frames.clear();
            frameIds.clear();
            threadId = body["threadId"].getInteger(-1);
            setState(State::STOPPED);
            if (onStack) {
                onStack({});
            }
            if (onVariables) {
                onVariables({});
            }
            requestThreads();
        } else if (!stopping && event == "continued" && isStopped()) {
            ++revision;
            setState(State::RUNNING);
        }
    }

    void DelveDebugSession::setBreakpoint(
        const std::filesystem::path &file,
        const std::size_t line,
        const bool enabled) {
        auto &lines = breakpoints[file];
        if (enabled) {
            lines.insert(line);
        } else {
            lines.erase(line);
        }
        if (initialized && !stopping) {
            sendBreakpoints(file, lines);
        }
        if (lines.empty()) {
            breakpoints.erase(file);
        }
    }

    void DelveDebugSession::sendBreakpoints(
        const std::filesystem::path &file,
        const std::set<std::size_t> &lines) {
        request(
            "setBreakpoints",
            [&file, &lines](const JsonValue args) {
                args.setObject("source").set("path", pathString(file));
                const auto points = args.setArray("breakpoints");
                for (const auto line : lines) {
                    points.addObject().set("line", line);
                }
            },
            [this, file](const JsonValue body, const bool success) {
                if (!success) {
                    return;
                }
                for (const auto point : body["breakpoints"].getValues()) {
                    if (!point["verified"].getBoolean()) {
                        output += std::format(
                            "{}:{} {}\n",
                            pathString(file),
                            point["line"].getInteger(),
                            point["message"].getString(_T("go_debug_breakpoint_unverified")));
                    }
                }
            });
    }

    void DelveDebugSession::moveExecution(const std::string &command) {
        if (!isStopped() || stopping || threadId <= 0) {
            return;
        }
        const auto snapshot = ++revision;
        setState(State::RUNNING);
        request(
            command,
            [this](const JsonValue args) { args.set("threadId", threadId); },
            [this, snapshot](JsonValue, const bool success) {
                if (!success && !stopping && revision == snapshot) {
                    setState(State::STOPPED);
                    if (onExecutionLocation && !frames.empty() && !frames.front().file.empty() && frames.front().line) {
                        onExecutionLocation(frames.front().file, frames.front().line);
                    }
                    requestThreads();
                }
            });
    }

    void DelveDebugSession::resume() { moveExecution("continue"); }
    void DelveDebugSession::stepInto() { moveExecution("stepIn"); }
    void DelveDebugSession::stepOver() { moveExecution("next"); }
    void DelveDebugSession::stepOut() { moveExecution("stepOut"); }

    void DelveDebugSession::pause() {
        if (getState() == State::RUNNING && !stopping) {
            request("pause", [this](const JsonValue args) { args.set("threadId", threadId); });
        }
    }

    void DelveDebugSession::stop() {
        if (stopping || getState() == State::TERMINATED) {
            return;
        }
        if (connection == INVALID_CONNECTION) {
            finish();
            return;
        }
        stopping = true;
        ++revision;
        deadline = std::chrono::steady_clock::now() + std::chrono::seconds{2};
        request(
            "disconnect",
            [](const JsonValue args) { args.set("terminateDebuggee", true); },
            [this](JsonValue, bool) { finish(); });
    }

    void DelveDebugSession::finish() {
        closeConnection();
        if (process) {
            process->terminate();
        }
        stopping = true;
        deadline.reset();
        ++revision;
        responses.clear();
        setState(State::TERMINATED);
    }

    void DelveDebugSession::requestThreads() {
        const auto snapshot = revision;
        request("threads", {}, [this, snapshot](const JsonValue body, const bool success) {
            if (!success || !isStopped() || snapshot != revision) {
                return;
            }
            threads.clear();
            for (const auto thread : body["threads"].getValues()) {
                threads.push_back({std::to_string(thread["id"].getInteger()), thread["name"].getString()});
            }
            if (threadId <= 0 && !threads.empty()) {
                threadId = parseId(threads.front().id).value_or(-1);
            }
            publishThreads();
            requestStack();
        });
    }

    void DelveDebugSession::publishThreads() {
        const auto current = std::to_string(threadId);
        for (auto &thread : threads) {
            thread.current = thread.id == current;
        }
        if (onThreads) {
            onThreads(threads);
        }
    }

    void DelveDebugSession::selectThread(const std::string &id) {
        const auto selected = parseId(id);
        if (!isStopped() || stopping || !selected || *selected <= 0 || *selected == threadId) {
            return;
        }
        threadId = *selected;
        ++revision;
        frameId.reset();
        frames.clear();
        frameIds.clear();
        if (onStack) {
            onStack({});
        }
        if (onVariables) {
            onVariables({});
        }
        publishThreads();
        requestStack();
    }

    void DelveDebugSession::requestStack() {
        if (threadId <= 0) {
            return;
        }
        const auto snapshot = revision;
        request(
            "stackTrace",
            [this](const JsonValue args) {
                args.set("threadId", threadId);
                args.set("levels", 100);
            },
            [this, snapshot](const JsonValue body, const bool success) {
                if (!success || !isStopped() || snapshot != revision) {
                    return;
                }
                frames.clear();
                frameIds.clear();
                for (const auto frame : body["stackFrames"].getValues()) {
                    const auto path = frame["source"]["path"].getString();
                    const auto line = std::max<std::int64_t>(0, frame["line"].getInteger());
                    frames.push_back(
                        {frames.size(),
                         frame["name"].getString(),
                         std::filesystem::path{std::u8string{path.begin(), path.end()}}.lexically_normal(),
                         static_cast<std::size_t>(line)});
                    frameIds.push_back(frame["id"].getInteger());
                }
                if (onStack) {
                    onStack(frames);
                }
                if (!frames.empty()) {
                    const auto &top = frames.front();
                    if (onExecutionLocation && !top.file.empty() && top.line) {
                        onExecutionLocation(top.file, top.line);
                    }
                    inspectFrame(0);
                }
            });
    }

    void DelveDebugSession::selectFrame(const std::size_t index) {
        if (isStopped() && !stopping && index < frames.size()) {
            const auto &frame = frames[index];
            if (onLocation && !frame.file.empty() && frame.line) {
                onLocation(frame.file, frame.line);
            }
            inspectFrame(index);
        }
    }

    void DelveDebugSession::inspectFrame(const std::size_t index) {
        frameId = frameIds[index];
        const auto snapshot = ++revision;
        if (onVariables) {
            onVariables({});
        }
        request(
            "scopes",
            [this](const JsonValue args) { args.set("frameId", *frameId); },
            [this, snapshot](const JsonValue body, const bool success) {
                if (!success || !isStopped() || snapshot != revision || !onVariables) {
                    return;
                }
                auto scopes = std::vector<Variable>{};
                for (const auto scope : body["scopes"].getValues()) {
                    const auto reference = scope["variablesReference"].getInteger();
                    if (reference > 0) {
                        scopes.push_back({scope["name"].getString(), {}, {}, std::to_string(reference)});
                    }
                }
                onVariables(scopes);
            });
    }

    void DelveDebugSession::expandVariable(
        const std::string &reference,
        const std::function<void(std::optional<Variable>)> &callback) {
        if (!callback) {
            return;
        }
        const auto id = parseId(reference);
        if (!isStopped() || stopping || !id || *id <= 0) {
            callback(std::nullopt);
            return;
        }
        const auto snapshot = revision;
        request(
            "variables",
            [id = *id](const JsonValue args) { args.set("variablesReference", id); },
            [this, snapshot, callback](const JsonValue body, const bool success) {
                if (!isStopped() || snapshot != revision) {
                    return;
                }
                if (!success) {
                    callback(std::nullopt);
                    return;
                }
                auto values = std::vector<Variable>{};
                for (const auto variable : body["variables"].getValues()) {
                    auto child = Variable{variable["name"].getString(), variable["value"].getString(), {}, {}};
                    const auto reference = variable["variablesReference"].getInteger();
                    if (reference > 0) {
                        child.expansion = std::to_string(reference);
                    }
                    values.push_back(std::move(child));
                }
                callback(Variable{_T("debug_variables"), {}, std::move(values), {}});
            });
    }

    void DelveDebugSession::evaluate(
        const std::string &expression,
        const EvaluationCallback &callback) {
        if (!callback) {
            return;
        }
        if (!isStopped() || stopping || !frameId) {
            callback({});
            return;
        }
        const auto snapshot = revision;
        request(
            "evaluate",
            [this, &expression](const JsonValue args) {
                args.set("expression", expression);
                args.set("frameId", *frameId);
                args.set("context", "watch");
            },
            [this, snapshot, callback](const JsonValue body, const bool success) {
                if (snapshot == revision) {
                    callback(success ? body["result"].getString() : std::string{});
                }
            });
    }
}
