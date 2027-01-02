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

export module etabli.app.launcher_file;

import std;
import etabli.event_manager;
import etabli.geometry_2d;

export namespace etabli {
    enum class LauncherKind { APPLICATION, LINK, WINDOWS_LINK, INTERNET_SHORTCUT };

    struct LauncherFields {
        LauncherKind kind;
        std::string name{};
        std::string comment{};
        std::string target{};
        std::string arguments{};
        std::string directory{};
        std::string icon{};
        bool startupNotification{};
        bool terminal{};
        int iconIndex{};
        bool managed{};
    };

    struct LauncherRequest {
        bool application;
        std::filesystem::path source{};
        std::string id{};
        std::optional<Point2D> position{};
    };

    inline constexpr Event<LauncherRequest> OPEN_LAUNCHER_EDITOR{};
    inline constexpr Event<> APPLICATION_LAUNCHERS_CHANGED{};

    LauncherFields readLauncher(const std::filesystem::path &file);
    bool isLauncherFile(const std::filesystem::path &file);
    std::filesystem::path writeDesktopLauncher(
        const std::filesystem::path &source,
        const std::filesystem::path &destination,
        const std::filesystem::path &directory,
        const LauncherFields &fields);
#ifdef _WIN32
    LauncherFields readWindowsShortcut(
        const std::filesystem::path &file,
        LauncherKind kind);
    std::filesystem::path writeWindowsShortcut(
        const std::filesystem::path &file,
        const LauncherFields &fields);
#endif
}
