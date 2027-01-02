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
import etabli.edit.launch_output_directory;
import etabli.edit.launch_profile;
import etabli.edit.projects.golang.workspace;
import etabli.edit.sources.dap_debug_session;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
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

    }

    DelveDebugSession::DelveDebugSession(
        std::filesystem::path directory,
        LaunchProfile profile,
        std::filesystem::path workspace)
        : DapDebugSession{"go"},
          directory{std::filesystem::absolute(directory)},
          profile{std::move(profile)},
          program{(this->directory / std::filesystem::path{std::u8string{
                                         this->profile.target.begin(),
                                         this->profile.target.end()}})
                      .lexically_normal()},
          workspace{std::move(workspace)} {}

    DelveDebugSession::~DelveDebugSession() {
        closeTransport();
        process.reset();
    }

    void DelveDebugSession::launch(const std::vector<Breakpoint> &locations) {
        buildDirectory = std::make_unique<LaunchOutputDirectory>();

        begin(locations);
        listenDeadline = std::chrono::steady_clock::now() + std::chrono::seconds{10};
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
                },
                false,
                std::function<void(std::string_view)>{},
                goWorkspaceEnvironment(workspace));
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

    void DelveDebugSession::closeTransport() {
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
        if (process) {
            process->terminate();
        }
    }

    void DelveDebugSession::pollTransport() {
        unsigned short listeningPort{};
        bool exited{};
        std::string diagnostics;
        {
            const auto lock = std::lock_guard{processMutex};
            diagnostics.swap(processOutput);
            listeningPort = port;
            exited = processExited;
        }

        appendOutput(diagnostics);
        if (getState() != State::TERMINATED && connection == INVALID_CONNECTION) {
            if (listeningPort && !exited && connectToDelve(listeningPort)) {
                initialize();
            } else if (listeningPort || exited || std::chrono::steady_clock::now() >= listenDeadline) {
                appendOutput(_T("go_debug_start_failed") + '\n');
                finish();
            }
        }
        const auto handle = static_cast<Socket>(connection);
        if (connection == INVALID_CONNECTION) {
            return;
        }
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

            receive({buffer, static_cast<std::size_t>(count)});
        }
    }

    bool DelveDebugSession::writePacket(std::string_view remaining) {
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
                return false;
            }
            remaining.remove_prefix(static_cast<std::size_t>(sent));
        }
        return true;
    }

    void DelveDebugSession::configureLaunch(const JsonValue args) const {
        args.set("mode", "debug");
        args.set("program", pathString(program));
        args.set("cwd", pathString(profile.directory));
        const auto arguments = args.setArray("args");
        for (const auto &argument : profile.arguments) {
            arguments.add(argument);
        }
        const auto environment = args.setObject("env");
        for (const auto &[name, value] : profile.environment) {
            environment.set(name, value);
        }
        for (const auto &[name, value] : goWorkspaceEnvironment(workspace)) {
            environment.set(name, value);
        }
#ifdef _WIN32
        args.set("output", pathString(buildDirectory->getPath() / "debug.exe"));
#else
        args.set("output", pathString(buildDirectory->getPath() / "debug"));
#endif
        args.set("outputMode", "remote");
    }
}
