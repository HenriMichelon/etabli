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

export module etabli.edit.projects.flutter.actions;

import std;
import etabli.event_manager;
import etabli.process_runner;

export namespace etabli::edit {
    enum class FlutterOperation { REFRESH, RUN, DEBUG, BUILD, STOP, RESTART, HOT_RESTART, SELECT };

    struct FlutterDevice {
        std::string id;
        std::string name;
        std::string platform;

        bool operator==(const FlutterDevice &) const = default;
    };

    struct FlutterCommand {
        FlutterOperation operation;
        std::string device;
    };

    struct FlutterState {
        std::vector<FlutterDevice> devices;
        std::string selectedDevice;
        bool discovering{};
        bool running{};
        bool stopping{};
        bool canHotRestart{};
        bool building{};
        bool debugging{};
        bool canLaunch{};
        bool deviceLocked{};
    };

    struct FlutterDiscovery {
        std::vector<FlutterDevice> devices;
        int exitCode{};
        bool parsed{};
    };

    struct FlutterOutput {
        ProcessStreamType stream;
        std::string line;
    };

    inline constexpr Event<> FLUTTER_REQUEST_STATE;
    inline constexpr Event<FlutterCommand> FLUTTER_COMMAND;
    inline constexpr Event<FlutterState> FLUTTER_STATE_CHANGED;
    inline constexpr Event<FlutterDiscovery> FLUTTER_DEVICES;
    inline constexpr Event<FlutterOutput> FLUTTER_OUTPUT;
    inline constexpr Event<int> FLUTTER_EXIT;
    inline constexpr Event<int> FLUTTER_BUILD_EXIT;
    inline constexpr Event<> FLUTTER_DEBUG_CLOSED;
}
