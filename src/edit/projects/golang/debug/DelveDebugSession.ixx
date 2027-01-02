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

export module etabli.edit.projects.golang.debug.session;

import std;
import etabli.edit.launch_output_directory;
import etabli.edit.launch_profile;
import etabli.edit.sources.dap_debug_session;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.json;
import etabli.process_runner;

export namespace etabli::edit {
    class DelveDebugSession final : public DapDebugSession {
    public:
        DelveDebugSession(
            std::filesystem::path directory,
            LaunchProfile profile,
            std::filesystem::path workspace);
        ~DelveDebugSession() override;

        void launch(const std::vector<Breakpoint> &breakpoints) override;

    private:
        static constexpr auto INVALID_CONNECTION = std::numeric_limits<std::uintptr_t>::max();

        std::filesystem::path directory;
        LaunchProfile profile;
        std::filesystem::path program;
        std::filesystem::path workspace;
        std::unique_ptr<LaunchOutputDirectory> buildDirectory;
        std::mutex processMutex;
        std::string processOutput;
        unsigned short port{};
        bool processExited{};
        std::unique_ptr<ProcessRunner> process;
        std::uintptr_t connection{INVALID_CONNECTION};
#ifdef _WIN32
        bool winsockStarted{};
#endif
        std::chrono::steady_clock::time_point listenDeadline;

        bool connectToDelve(unsigned short port);
        void pollTransport() override;
        bool writePacket(std::string_view packet) override;
        void closeTransport() override;
        void configureLaunch(JsonValue args) const override;
    };
}
