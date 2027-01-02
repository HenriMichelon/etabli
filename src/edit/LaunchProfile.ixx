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

export module etabli.edit.launch_profile;

import std;
import etabli.process_options;

export namespace etabli::edit {
    struct LaunchProfile {
        std::string id;
        std::string name;
        std::string target;
        std::string device;
        std::filesystem::path directory;
        std::vector<std::string> arguments;
        ProcessEnvironment environment;
        bool buildBeforeLaunch{};
        bool reloadOnChange{true};

        bool operator==(const LaunchProfile &) const = default;
    };

    struct LaunchProfileList {
        std::string selected;
        std::vector<LaunchProfile> profiles;
    };

    enum class LaunchProjectKind { CMAKE, GO, FLUTTER };

    struct LaunchProfileOptions {
        LaunchProjectKind kind;
        LaunchProfile defaults;
        std::vector<std::string> targets;
        std::vector<std::pair<std::string, std::string>> devices;
    };
}
