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

export module etabli.running_applications;

import std;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.window_handles;

export namespace etabli {
    struct RunningApplication {
        std::string id;
        std::string name;
        std::function<void(std::uint32_t)> activate;
        bool active{};
        bool isShell{};

        bool operator==(const RunningApplication &other) const {
            return id == other.id && name == other.name && active == other.active && isShell == other.isShell;
        }
    };

    struct ExternalApplicationWindow {
        std::uint64_t id;
        std::uint32_t processId;
        std::vector<std::string> applicationIds;
        std::string title;
        Rect rect;
        bool maximized;
        std::function<bool(Rect, bool)> place;
    };

    std::optional<std::vector<ExternalApplicationWindow>> getExternalApplicationWindows(WindowHandles source);

    std::optional<std::vector<RunningApplication>> getRunningApplications(
        WindowHandles source,
        std::string_view sourceAppId);

#ifdef _WIN32
    inline constexpr Event<> RUNNING_APPLICATION_FOREGROUND_CHANGED{};
    std::shared_ptr<void> watchRunningApplicationForeground(WindowHandles source);
#endif
}
