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

module etabli.edit.sources.dap_debug_session;

import std;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.edit.sources.debug_types;
import etabli.json;
import etabli.locale;

namespace etabli::edit {
    DapDebugSession::DapDebugSession(
        std::string adapterId,
        const bool allowStartupOutput)
        : adapterId{std::move(adapterId)},
          allowStartupOutput{allowStartupOutput} {}

    std::string DapDebugSession::pathString(const std::filesystem::path &path) {
        const auto utf8 = path.u8string();
        return {utf8.begin(), utf8.end()};
    }

    std::optional<std::int64_t> DapDebugSession::parseId(std::string_view text) {
        std::int64_t value{};
        const auto end = text.data() + text.size();
        const auto result = std::from_chars(text.data(), end, value);
        if (result.ec == std::errc{} && result.ptr == end) {
            return value;
        }
        return std::nullopt;
    }

    void DapDebugSession::begin(const std::vector<Breakpoint> &locations) {
        for (const auto &[file, line] : locations) {
            breakpoints[file].insert(line);
        }
        setState(State::STARTING);
    }

    std::string DapDebugSession::readOutput() {
        pollTransport();
        if (deadline && std::chrono::steady_clock::now() >= *deadline) {
            finish();
        }
        return std::exchange(output, {});
    }

    void DapDebugSession::appendOutput(const std::string_view text) { output.append(text); }

    void DapDebugSession::protocolError() {
        appendOutput(_T("debug_dap_protocol_failed") + '\n');
        finish();
    }

    void DapDebugSession::receive(const std::string_view bytes) {
        constexpr auto header = std::string_view{"Content-Length: "};
        constexpr std::size_t maxMessageSize = 16 * 1024 * 1024;
        input.append(bytes);
        while (connected) {
            if (allowStartupOutput && !input.starts_with(header)) {
                if (header.starts_with(input)) {
                    return;
                }
                const auto newline = input.find('\n');
                if (newline == std::string::npos) {
                    if (input.size() > maxMessageSize) {
                        protocolError();
                    }
                    return;
                }
                appendOutput(std::string_view{input}.substr(0, newline + 1));
                input.erase(0, newline + 1);
                continue;
            }

            const auto delimiter = input.find("\r\n\r\n");
            if (delimiter == std::string::npos && input.size() <= 128) {
                return;
            }
            std::optional<std::int64_t> size;
            if (delimiter <= 128) {
                auto headers = std::string_view{input}.substr(0, delimiter);
                while (!headers.empty()) {
                    const auto end = headers.find("\r\n");
                    const auto line = headers.substr(0, end);
                    if (line.starts_with(header)) {
                        size = parseId(line.substr(header.size()));
                        break;
                    }
                    if (end == std::string_view::npos) {
                        break;
                    }
                    headers.remove_prefix(end + 2);
                }
            }
            if (!size || *size <= 0 || static_cast<std::uint64_t>(*size) > maxMessageSize) {
                protocolError();
                return;
            }
            allowStartupOutput = false;
            const auto start = delimiter + 4;
            const auto length = static_cast<std::size_t>(*size);
            if (input.size() < start + length) {
                return;
            }
            const auto message = JsonDocument::tryParse(input.substr(start, length));
            input.erase(0, start + length);
            if (!message) {
                protocolError();
                return;
            }
            dispatch(message->getRoot());
        }
    }

    void DapDebugSession::request(
        const std::string &command,
        const Arguments &arguments,
        const Response &response) {
        if (!connected) {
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

        const auto body = message.dump(-1);
        const auto packet = std::format("Content-Length: {}\r\n\r\n{}", body.size(), body);
        if (!writePacket(packet)) {
            protocolError();
        }
    }

    void DapDebugSession::initialize() {
        connected = true;
        request(
            "initialize",
            [this](const JsonValue args) {
                args.set("adapterID", adapterId);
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
                    [this](const JsonValue args) { configureLaunch(args); },
                    [this](JsonValue, const bool launched) {
                        if (!launched) {
                            finish();
                        }
                    });
            });
    }

    void DapDebugSession::dispatch(const JsonValue message) {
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

    void DapDebugSession::setBreakpoint(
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

    void DapDebugSession::sendBreakpoints(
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
                            point["message"].getString(_T("debug_breakpoint_unverified")));
                    }
                }
            });
    }

    void DapDebugSession::moveExecution(const std::string &command) {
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

    void DapDebugSession::resume() { moveExecution("continue"); }
    void DapDebugSession::stepInto() { moveExecution("stepIn"); }
    void DapDebugSession::stepOver() { moveExecution("next"); }
    void DapDebugSession::stepOut() { moveExecution("stepOut"); }

    void DapDebugSession::pause() {
        if (getState() != State::RUNNING || stopping) {
            return;
        }
        if (threadId > 0) {
            request("pause", [this](const JsonValue args) { args.set("threadId", threadId); });
            return;
        }
        request("threads", {}, [this](const JsonValue body, const bool success) {
            if (success && getState() == State::RUNNING && !stopping) {
                const auto threads = body["threads"];
                const auto id = threads[std::size_t{0}]["id"].getInteger(-1);
                request("pause", [id](const JsonValue args) { args.set("threadId", id); });
            }
        });
    }

    void DapDebugSession::stop() {
        if (stopping || getState() == State::TERMINATED) {
            return;
        }
        if (!connected) {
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

    void DapDebugSession::finish() {
        if (getState() == State::TERMINATED) {
            return;
        }
        connected = false;
        closeTransport();
        stopping = true;
        deadline.reset();
        ++revision;
        responses.clear();
        setState(State::TERMINATED);
    }

    void DapDebugSession::requestThreads() {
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

    void DapDebugSession::publishThreads() {
        const auto current = std::to_string(threadId);
        for (auto &thread : threads) {
            thread.current = thread.id == current;
        }
        if (onThreads) {
            onThreads(threads);
        }
    }

    void DapDebugSession::selectThread(const std::string &id) {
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

    void DapDebugSession::requestStack() {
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

    void DapDebugSession::selectFrame(const std::size_t index) {
        if (isStopped() && !stopping && index < frames.size()) {
            const auto &frame = frames[index];
            if (onLocation && !frame.file.empty() && frame.line) {
                onLocation(frame.file, frame.line);
            }
            inspectFrame(index);
        }
    }

    void DapDebugSession::inspectFrame(const std::size_t index) {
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

    void DapDebugSession::expandVariable(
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

    void DapDebugSession::evaluate(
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
