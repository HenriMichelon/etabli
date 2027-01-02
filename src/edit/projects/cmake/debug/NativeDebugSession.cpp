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

module etabli.edit.projects.cmake.debug.native_session;

import std;
import etabli.process_options;
import etabli.edit.launch_output_directory;
import etabli.edit.projects.cmake.debug.debugger;
import etabli.edit.sources.debug_session;
import etabli.edit.term.emulator;
import etabli.edit.term.session;
import etabli.locale;

namespace etabli::edit {

    std::string NativeDebugSession::stripTerminalSequences(const std::string &text) {
        auto result = std::string{};
        result.reserve(text.size());
        for (auto index = std::size_t{0}; index < text.size();) {
            if (text[index] == '\r') {
                ++index;
                continue;
            }
            if ((text[index] == '\x1b') && ((index + 1) < text.size()) && (text[index + 1] == '[')) {
                index += 2;
                while ((index < text.size()) && ((text[index] < '@') || (text[index] > '~'))) {
                    index++;
                }
                if (index < text.size()) {
                    index++;
                }
                continue;
            }
            result += text[index++];
        }
        return result;
    }

    NativeDebugSession::NativeDebugSession(
        const std::shared_ptr<Debugger> &debugger,
        const std::string &debuggerExecutable,
        const std::filesystem::path &target,
        const std::filesystem::path &directory,
        const std::vector<std::string> &arguments,
        ProcessEnvironment environment)
        : terminal{std::make_shared<TerminalSession>()},
          directory{directory},
          debugger{debugger} {
        if (std::ranges::any_of(arguments, [](const auto &argument) {
                return argument.find_first_of("\r\n") != std::string::npos;
            })) {
            throw std::runtime_error(_T("launch_native_args_invalid"));
        }
#ifndef _WIN32
        if (debugger && debugger->getName() == "GDB") {
            for (const auto &argument : arguments) {
                if (!commandLineParams.empty()) {
                    commandLineParams += ' ';
                }
                commandLineParams += '\'';
                for (const auto character : argument) {
                    if (character == '\'') {
                        commandLineParams += "'\\''";
                    } else {
                        commandLineParams += character;
                    }
                }
                commandLineParams += '\'';
            }
        } else
#endif
        {
            commandLineParams = processCommandLine(arguments);
        }
        terminal->setEnvironment(std::move(environment));
        if (debugger != nullptr) {
            terminal->setCommand(debugger->command(debuggerExecutable, target));
        }
        terminal->setOnData([this](const std::string &data) { process(data); });
    }

    NativeDebugSession::~NativeDebugSession() {
        terminal->setOnData({});
        terminal->stop();
    }

    void NativeDebugSession::launch(const std::vector<Breakpoint> &breakpoints) {
        if (debugger == nullptr) {
            return;
        }
        setState(State::STARTING);
        if (!terminal->start(directory, TerminalEmulator::DEFAULT_COLUMNS, TerminalEmulator::DEFAULT_ROWS)) {
            throw std::runtime_error(_T("debug_process_failed"));
        }
        if (!outputDirectory) {
            outputDirectory = std::make_unique<LaunchOutputDirectory>();
        }
        outputFile = outputDirectory->getPath() / "stdout";
        auto stream = std::ofstream{outputFile, std::ios::binary | std::ios::trunc};
        if (!stream) {
            throw std::runtime_error(_T("message_cannot_create_debugger_output_file"));
        }
        stream.close();
        outputOffset = 0;
        for (const auto &command : debugger->setupCommands()) {
            enqueue(command);
        }
        for (const auto &breakpoint : breakpoints) {
            enqueue(debugger->setBreakpointCommand(breakpoint.file, breakpoint.line));
        }
        enqueue(debugger->runCommand(outputFile, commandLineParams), true);
    }

    std::string NativeDebugSession::readOutput() {
        if (getState() != State::TERMINATED && !terminal->isRunning()) {
            stop();
        }
        if (outputFile.empty()) {
            return {};
        }
        auto stream = std::ifstream{outputFile, std::ios::binary};
        if (!stream) {
            return {};
        }
        stream.seekg(outputOffset);
        auto data = std::string(TerminalSession::READ_BUFFER_SIZE, '\0');
        stream.read(data.data(), static_cast<std::streamsize>(data.size()));
        data.resize(static_cast<std::size_t>(stream.gcount()));
        outputOffset += static_cast<std::streamoff>(data.size());
        return data;
    }

    void NativeDebugSession::setBreakpoint(
        const std::filesystem::path &file,
        const std::size_t line,
        const bool enabled) {
        if (debugger == nullptr) {
            return;
        }
        enqueue(enabled ? debugger->setBreakpointCommand(file, line) : debugger->removeBreakpointCommand(file, line));
    }

    void NativeDebugSession::evaluate(
        const std::string &expression,
        const EvaluationCallback &callback) {
        if ((debugger == nullptr) || !stopped || expression.empty() || !callback) {
            if (callback) {
                callback({});
            }
            return;
        }
        commands.push_back(
            {.text = debugger->evaluateCommand(expression),
             .callback = [this, expression, callback](const std::string &response) {
                 callback(debugger->evaluationValue(expression, response));
             }});
        sendNext();
    }

    void NativeDebugSession::expandVariable(
        const std::string &expression,
        const std::function<void(std::optional<Variable>)> &callback) {
        if (!callback) {
            return;
        }
        if (!debugger || !stopped || expression.empty()) {
            callback(std::nullopt);
            return;
        }
        commands.push_back(
            {.text = debugger->dereferenceCommand(expression),
             .callback = [this, callback, expression](const std::string &response) {
                 auto values = debugger->variables(response);
                 if (values.empty()) {
                     callback(std::nullopt);
                     return;
                 }
                 auto value = std::move(values.front());
                 value.name = "*";
                 Debugger::setVariableExpansions(value, "(*(" + expression + "))");
                 callback(std::move(value));
             }});
        sendNext();
    }

    void NativeDebugSession::resume() {
        if (stopped) {
            enqueue(debugger->continueCommand(), true);
        }
    }

    void NativeDebugSession::pause() {
        if (!stopped && terminal->isRunning()) {
            terminal->write("\x03");
        }
    }

    void NativeDebugSession::stepInto() {
        if (stopped) {
            enqueue(debugger->stepIntoCommand(), true);
        }
    }

    void NativeDebugSession::stepOver() {
        if (stopped) {
            enqueue(debugger->stepOverCommand(), true);
        }
    }

    void NativeDebugSession::stepOut() {
        if (stopped) {
            enqueue(debugger->stepOutCommand(), true);
        }
    }

    void NativeDebugSession::selectFrame(const std::size_t index) {
        if (!stopped) {
            return;
        }
        commands.push_back(
            {.text = debugger->selectFrameCommand(index),
             .callback = [this](const std::string &) { requestVariables(); },
             .reportsLocation = true});
        sendNext();
    }

    void NativeDebugSession::selectThread(const std::string &id) {
        if (!stopped || id.empty()) {
            return;
        }
        commands.push_back({.text = debugger->selectThreadCommand(id), .callback = [this](const std::string &) {
                                requestVariables();
                                requestStackTrace();
                                commands.push_front({.text = debugger->selectFrameCommand(0), .reportsLocation = true});
                                requestThreads();
                            }});
        sendNext();
    }

    void NativeDebugSession::stop() {
        commands.clear();
        active.reset();
        stopped = false;
        terminal->stop();
        setState(State::TERMINATED);
        if (onThreads) {
            onThreads({});
        }
        if (onStack) {
            onStack({});
        }
        if (onVariables) {
            onVariables({});
        }
    }

    void NativeDebugSession::enqueue(
        const std::string &command,
        const bool resumes) {
        if (command.empty()) {
            return;
        }
        commands.push_back({.text = command, .resumes = resumes});
        sendNext();
    }

    void NativeDebugSession::process(const std::string &data) {
        output += data;
        if (active.has_value() && active->stackTrace) {
            const auto streamedFrames = parseStackTrace(output);
            if (!streamedFrames.empty() && onStack) {
                onStack(streamedFrames);
            }
        }
        const auto &marker = debugger->prompt();
        for (auto position = output.find(marker); position != std::string::npos; position = output.find(marker)) {
            auto response = output.substr(0, position);
            output.erase(0, position + marker.size());
            ready = true;
            stopped = true;
            const auto wasStackTrace = active.has_value() && active->stackTrace;
            const auto wasResume = active.has_value() && active->resumes;
            const auto reportsLocation = active && active->reportsLocation;
            const auto reportsExecutionLocation = active && (active->resumes || active->reportsExecutionLocation);
            const auto cleanResponse = stripTerminalSequences(response);
            static const auto inferiorStop = std::regex{R"((?:^|\n)Process [0-9]+ stopped(?:\r?\n|$))"};
            const auto reportsStop = std::regex_search(cleanResponse, inferiorStop);
            const auto waitsForStop = debugger->getName() == "LLDB";
            const auto refreshStop = !stopRefreshRequested &&
                                     ((!waitsForStop && !wasStackTrace && wasResume) || reportsStop);
            if (refreshStop) {
                stopRefreshRequested = true;
            }
            static const auto inferiorExit = std::regex{
                R"((?:^|\n)(?:\[Inferior [^\n]* exited (?:normally|with code)|Process [0-9]+ exited with status))"};
            if (wasResume && std::regex_search(cleanResponse, inferiorExit)) {
                stop();
                return;
            }
            completed(cleanResponse);
            if (waitsForStop && wasResume && !reportsStop) {
                stopped = false;
                setState(State::RUNNING);
                continue;
            }
            if (reportsExecutionLocation || reportsStop) {
                reportLocation(cleanResponse, onExecutionLocation);
            } else if (reportsLocation) {
                reportLocation(cleanResponse, onLocation);
            }
            if (refreshStop) {
                requestVariables();
                requestStackTrace();
                commands.push_front({.text = debugger->selectFrameCommand(0), .reportsExecutionLocation = true});
            }
            if (refreshStop) {
                requestThreads();
            }
            setState(State::STOPPED);
            sendNext();
        }
    }

    void NativeDebugSession::completed(const std::string &response) {
        if (!active.has_value()) {
            return;
        }
        if (active->callback) {
            active->callback(response);
        }
        active.reset();
    }

    void NativeDebugSession::sendNext() {
        if (!ready || active.has_value() || commands.empty() || !terminal->isRunning()) {
            return;
        }
        active = std::move(commands.front());
        commands.pop_front();
        if (active->resumes) {
            stopRefreshRequested = false;
            stopped = false;
            setState(State::RUNNING);
            if (onVariables) {
                onVariables({});
            }
        }
#ifdef _WIN32
        terminal->write(active->text + "\r");
#else
        terminal->write(active->text + "\n");
#endif
    }

    void NativeDebugSession::reportLocation(
        const std::string &response,
        const LocationCallback &callback) {
        if (!callback) {
            return;
        }
        static const auto location = std::regex{R"( at ([^\r\n]+?):([0-9]+)(?::[0-9]+)?(?:\r?\n|$))"};
        const auto clean = stripTerminalSequences(response);
        auto match = std::smatch{};
        auto begin = clean.cbegin();
        auto found = std::optional<std::pair<std::filesystem::path, std::size_t>>{};
        while (std::regex_search(begin, clean.cend(), match, location)) {
            try {
                found = std::pair{
                    std::filesystem::path{match[1].str()},
                    static_cast<std::size_t>(std::stoull(match[2].str()))};
            } catch (...) {
            }
            begin = match.suffix().first;
        }
        if (found && found->second > 0) {
            callback(found->first, found->second);
        }
    }

    void NativeDebugSession::requestThreads() {
        commands.push_front({.text = debugger->threadsCommand(), .callback = [this](const std::string &response) {
                                 if (onThreads) {
                                     onThreads(Debugger::threads(response));
                                 }
                             }});
    }

    void NativeDebugSession::requestStackTrace() {
        commands.push_front(
            {.text = debugger->stackTraceCommand(),
             .callback =
                 [this](const std::string &response) {
                     const auto frames = parseStackTrace(response);
                     if (!frames.empty() && onStack) {
                         onStack(frames);
                     }
                 },
             .stackTrace = true});
    }

    void NativeDebugSession::requestVariables() {
        const auto variableCommands = debugger->variableCommands();
        if (variableCommands.empty()) {
            if (onVariables) {
                onVariables({});
            }
            return;
        }

        struct PendingVariables {
            std::size_t remaining{0};
            std::vector<Variable> values;
        };

        const auto pending = std::make_shared<PendingVariables>();
        pending->remaining = variableCommands.size();
        for (const auto &text : std::views::reverse(variableCommands)) {
            commands.push_front(
                {.text = text, .callback = [this, pending](const std::string &response) {
                     for (auto &variable : debugger->variables(response)) {
                         const auto found = std::ranges::find(pending->values, variable.name, &Variable::name);
                         if (found == pending->values.end()) {
                             pending->values.push_back(std::move(variable));
                         } else {

                             if ((variable.name == "this") && !found->value.contains('{') &&
                                 variable.value.starts_with('{')) {
                                 variable.value = found->value + " " + variable.value;
                             }
                             *found = std::move(variable);
                         }
                     }
                     if ((--pending->remaining == 0) && onVariables) {
                         onVariables(pending->values);
                     }
                 }});
        }
    }

    std::vector<NativeDebugSession::Frame> NativeDebugSession::parseStackTrace(const std::string &response) {
        const auto clean = stripTerminalSequences(response);
        auto frames = std::vector<Frame>{};
        auto stream = std::istringstream{clean};
        for (auto line = std::string{}; std::getline(stream, line);) {
            if (line.starts_with(" at ") && !frames.empty()) {
                reportLocation(line, [&frames](const auto &file, const auto sourceLine) {
                    frames.back().file = file;
                    frames.back().line = sourceLine;
                });
                continue;
            }
            auto marker = line.find("frame #");
            auto number = marker == std::string::npos ? line.find_first_not_of(" \t") : marker + 6;
            if (number == std::string::npos) {
                continue;
            }
            if (line[number] != '#') {
                continue;
            }
            if ((number + 1 >= line.size()) || !std::isdigit(static_cast<unsigned char>(line[number + 1]))) {
                continue;
            }

            const auto numberEnd = line.find_first_not_of("0123456789", number + 1);
            auto description = numberEnd == std::string::npos ? std::string{} : line.substr(numberEnd);
            const auto firstDescription = description.find_first_not_of(" :*\t");
            description = firstDescription == std::string::npos ? std::string{} : description.substr(firstDescription);

            auto file = std::filesystem::path{};
            auto sourceLine = std::size_t{0};
            if (const auto at = description.rfind(" at "); at != std::string::npos) {
                auto location = description.substr(at + 4);
                if (!location.empty() && (location.back() == '\r')) {
                    location.pop_back();
                }
                const auto lastColon = location.rfind(':');
                if (lastColon != std::string::npos) {
                    auto lineColon = lastColon;
                    const auto previousColon = location.rfind(':', lastColon - 1);
                    if ((previousColon != std::string::npos) &&
                        std::ranges::all_of(
                            location.substr(previousColon + 1, lastColon - previousColon - 1),
                            [](const unsigned char value) { return std::isdigit(value); })) {
                        lineColon = previousColon;
                    }
                    try {
                        sourceLine = static_cast<std::size_t>(std::stoull(location.substr(lineColon + 1)));
                        file = location.substr(0, lineColon);
                        description.resize(at);
                    } catch (...) {
                    }
                }
            }

            try {
                if (const auto symbol = description.find('`'); symbol != std::string::npos) {
                    description.erase(0, symbol + 1);
                }
                frames.push_back(
                    {.index = static_cast<std::size_t>(std::stoull(line.substr(number + 1, numberEnd - number - 1))),
                     .function = description,
                     .file = file,
                     .line = sourceLine});
            } catch (...) {
            }
        }
        return frames;
    }

}
