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

module etabli.edit.projects.flutter.debug.session;

import std;
import etabli.edit.launch_profile;
import etabli.edit.sources.dap_debug_session;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.json;
import etabli.locale;
import etabli.process_runner;

namespace etabli::edit {
    FlutterDebugSession::FlutterDebugSession(
        std::filesystem::path directory,
        LaunchProfile profile,
        std::function<void()> onClosed)
        : DapDebugSession{
              "flutter",
              true},
          directory{std::filesystem::absolute(directory)},
          profile{std::move(profile)},
          onClosed{std::move(onClosed)} {}

    FlutterDebugSession::~FlutterDebugSession() {
        closeTransport();
        process.reset();
    }

    void FlutterDebugSession::launch(const std::vector<Breakpoint> &locations) {
        if (!std::filesystem::is_regular_file(
                std::filesystem::path{std::u8string{profile.target.begin(), profile.target.end()}})) {
            throw std::runtime_error(_T("flutter_debug_missing_entry_point"));
        }

#ifdef _WIN32
        constexpr auto executable = "cmd.exe /d /v:off /c flutter.bat debug-adapter";
#else
        constexpr auto executable = "flutter debug-adapter";
#endif
        begin(locations);
        try {
            process = std::make_unique<ProcessRunner>(
                executable,
                directory,
                [this](ProcessStreamType, const std::string &line) {
                    const auto lock = std::lock_guard{processMutex};
                    if (diagnostics.size() < 1024 * 1024) {
                        diagnostics += line + '\n';
                    }
                },
                [this](const int code) {
                    const auto lock = std::lock_guard{processMutex};
                    exitCode = code;
                },
                true,
                [this](const std::string_view bytes) {
                    constexpr std::size_t maxPendingBytes = 32 * 1024 * 1024;
                    const auto lock = std::lock_guard{processMutex};
                    if (bytes.size() > maxPendingBytes - received.size()) {
                        receiveOverflow = true;
                    } else if (!receiveOverflow) {
                        received.append(bytes);
                    }
                });
        } catch (const std::runtime_error &error) {
            throw std::runtime_error(_T("flutter_debug_adapter_failed") + " " + error.what());
        }

        initialize();
    }

    void FlutterDebugSession::pollTransport() {
        std::string bytes;
        std::string messages;
        std::optional<int> exit;
        bool overflow{};
        {
            const auto lock = std::lock_guard{processMutex};
            bytes.swap(received);
            messages.swap(diagnostics);
            exit = std::exchange(exitCode, {});
            overflow = std::exchange(receiveOverflow, false);
        }
        appendOutput(messages);
        if (overflow) {
            appendOutput(_T("debug_dap_protocol_failed") + '\n');
            finish();
            return;
        }
        if (!bytes.empty() && getState() != State::TERMINATED) {
            receive(bytes);
        }
        if (exit && getState() != State::TERMINATED) {
            if (*exit != 0) {
                appendOutput(_T("flutter_debug_adapter_failed") + '\n');
            }
            finish();
        }
    }

    bool FlutterDebugSession::writePacket(const std::string_view packet) {
        return process && process->writeInput(packet);
    }

    void FlutterDebugSession::closeTransport() {
        if (process) {
            process->terminate();
        }
        if (auto callback = std::exchange(onClosed, {})) {
            callback();
        }
    }

    void FlutterDebugSession::configureLaunch(const JsonValue args) const {
        args.set("program", profile.target);
        args.set("cwd", pathString(profile.directory));
        const auto toolArgs = args.setArray("toolArgs");
        toolArgs.add("-d");
        toolArgs.add(profile.device);
        for (const auto &argument : profile.arguments) {
            toolArgs.add(argument);
        }
        const auto environment = args.setObject("env");
        for (const auto &[name, value] : profile.environment) {
            environment.set(name, value);
        }
    }
}
