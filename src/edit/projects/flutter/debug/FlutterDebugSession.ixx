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

export module etabli.edit.projects.flutter.debug.session;

import std;
import etabli.edit.launch_profile;
import etabli.edit.sources.dap_debug_session;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.json;
import etabli.process_runner;

export namespace etabli::edit {
    class FlutterDebugSession final : public DapDebugSession {
    public:
        FlutterDebugSession(
            std::filesystem::path directory,
            LaunchProfile profile,
            std::function<void()> onClosed);
        ~FlutterDebugSession() override;

        void launch(const std::vector<Breakpoint> &locations) override;

    private:
        std::filesystem::path directory;
        LaunchProfile profile;
        std::function<void()> onClosed;
        std::mutex processMutex;
        std::string received;
        std::string diagnostics;
        std::optional<int> exitCode;
        bool receiveOverflow{};
        std::unique_ptr<ProcessRunner> process;

        void pollTransport() override;
        bool writePacket(std::string_view packet) override;
        void closeTransport() override;
        void configureLaunch(JsonValue args) const override;
    };
}
