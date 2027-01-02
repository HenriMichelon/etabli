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

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

import std;
import vireo;
import etabli.application_entry;
import etabli.context;
import etabli.geometry_2d;
import etabli.graphics_backend;
import etabli.locale;
import etabli.log;
import etabli.native_window;
#ifdef _WIN32
import etabli.app.applications.events;
import etabli.event_manager;
import etabli.preferences_store;
#endif
import etabli.utils;
import etabli.window_backend;
import etabli.window_handles;
import etabli.app;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.app.theme_preferences;

namespace {
    etabli::SessionMode getSessionMode(
        int argc,
        char **argv) {
        auto sessionMode = etabli::SessionMode::APPLICATION;
        for (int index = 1; index < argc; ++index) {
            const std::string_view argument{argv[index]};
            if (argument == "--session") {
                sessionMode = etabli::SessionMode::NESTED;
            } else if (argument == "--desktop-session") {
                sessionMode = etabli::SessionMode::LOGIN;
            }
        }
        return sessionMode;
    }

#ifdef _WIN32
    std::error_code startShellAppRuntime() {
        if (GetShellWindow()) {
            return {};
        }

        wchar_t systemDirectory[MAX_PATH]{};
        const auto length = GetSystemDirectoryW(systemDirectory, MAX_PATH);
        if (!length) {
            return {static_cast<int>(GetLastError()), std::system_category()};
        }
        if (length >= MAX_PATH) {
            return {ERROR_INSUFFICIENT_BUFFER, std::system_category()};
        }

        const auto executable = std::filesystem::path{systemDirectory} / L"ShellAppRuntime.exe";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(
                executable.c_str(),
                nullptr,
                nullptr,
                nullptr,
                FALSE,
                0,
                nullptr,
                nullptr,
                &startup,
                &process)) {
            const auto error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND) {
                return {};
            }
            return {static_cast<int>(error), std::system_category()};
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return {};
    }

    std::filesystem::path getSessionLogPath() {
        const etabli::PreferencesStore log{"etabli", "session.log"};
        return log.getPath();
    }

    void showSessionStartupError(const char *error) {
        const auto size = MultiByteToWideChar(CP_UTF8, 0, error, -1, nullptr, 0);
        std::wstring message = L"Établi could not start the Windows desktop session.";
        if (size > 1) {
            std::wstring detail(static_cast<std::size_t>(size), L'\0');
            if (MultiByteToWideChar(CP_UTF8, 0, error, -1, detail.data(), size)) {
                message += L"\n\n";
                message += detail.c_str();
            }
        }
        const auto logPath = getSessionLogPath();
        if (!logPath.empty()) {
            std::error_code directoryError;
            std::filesystem::create_directories(logPath.parent_path(), directoryError);
            std::ofstream log{logPath, std::ios::app};
            log << "Fatal desktop session error: " << error << '\n';
        }
        MessageBoxW(nullptr, message.c_str(), L"Établi", MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
    }
#endif
}

int etabliMain(
    int argc,
    char **argv) try {
    etabli::installInterruptHandler();

    const auto sessionMode = getSessionMode(argc, argv);
    const auto session = sessionMode != etabli::SessionMode::APPLICATION;
#ifdef _WIN32
    const auto sessionSystem = sessionMode == etabli::SessionMode::LOGIN ? etabli::WindowSystem::win32
                                                                         : etabli::WindowSystem::wayland;
    const auto paceWaylandFrames = false;
#else
    const auto sessionSystem = etabli::WindowSystem::wayland;
    const auto paceWaylandFrames = session;
#endif

    etabli::Locale::load("etabli");
    const auto backend = etabli::parseGraphicsBackend(argc, argv, vireo::Backend::VULKAN);
    etabli::ContextConfiguration contextConfiguration{
        .backendConfiguration = {.backend = backend},
        .loggingConfiguration =
            {.loggingMode = etabli::LOGGING_MODE_STDOUT | etabli::LOGGING_MODE_FILE | etabli::LOGGING_MODE_HISTORY},
    };
#ifdef _WIN32
    if (sessionSystem == etabli::WindowSystem::win32) {
        auto &logging = contextConfiguration.loggingConfiguration;
        logging.logFilePath = getSessionLogPath();
        logging.allowFileOpenFailure = true;
        if (logging.logFilePath.empty()) {
            logging.loggingMode &= ~etabli::LOGGING_MODE_FILE;
        } else {
            std::error_code error;
            std::filesystem::create_directories(logging.logFilePath.parent_path(), error);
        }
    }
#endif
    auto theme = std::make_unique<etabli::theme::Theme>(etabli::theme::loadPreferredAppearance());
    etabli::NativeWindowConfiguration configuration{
        .mode = session ? etabli::NativeWindowMode::NORMAL : etabli::NativeWindowMode::FULLSCREEN,
        .system = session ? sessionSystem : etabli::WindowSystem::automatic,
        .swapChainConfiguration = {.format = etabli::getSwapChainFormat(backend)},
        .appId = "etabli",
        .stackUiWindows = true,
        .role = session ? etabli::NativeWindowRole::DESKTOP : etabli::NativeWindowRole::TOPLEVEL,
        .paceWaylandFrames = paceWaylandFrames,
        .handleAltF4AsKey = true,
    };
    etabli::Context context{contextConfiguration};
#ifdef _WIN32
    auto shellRuntimeError = sessionMode == etabli::SessionMode::LOGIN ? startShellAppRuntime() : std::error_code{};
#endif
    while (true) {
        configuration.iconPath = theme->iconPath("etabli.png");
        configuration.title = etabli::_T("etabli_title");
        configuration.rendererConfiguration = {};
        if (const auto &color = theme->getDesktopBackground()) {
            configuration.rendererConfiguration.clearColor = {color->r, color->g, color->b, color->a};
        }

        std::unique_ptr<etabli::theme::Theme> nextTheme;
        {
            etabli::Etabli application{configuration, *theme, sessionMode};
#ifdef _WIN32
            if (const auto error = std::exchange(shellRuntimeError, {})) {
                const auto message = std::format(
                    "{} (0x{:08X})",
                    error.message(),
                    static_cast<unsigned>(error.value()));
                etabli::Log::warning("Could not start ShellAppRuntime.exe: ", message);
                context.events.push(etabli::TOOL_LAUNCH_FAILED, {"ShellAppRuntime.exe", message});
            }
#endif
            const auto result = application.run(etabli::isInterrupted);
            nextTheme = application.takeNextTheme();
            if (result != 0 || (!nextTheme && !application.hasLanguageChanged()) || etabli::isInterrupted()) {
                return result;
            }
        }
        if (nextTheme) {
            theme = std::move(nextTheme);
        }
    }
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
#ifdef _WIN32
    if (getSessionMode(argc, argv) == etabli::SessionMode::LOGIN) {
        showSessionStartupError(error.what());
    }
#endif
    return 1;
}
