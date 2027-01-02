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

export module etabli.edit.projects.docker.compose_helper;

import std;
import etabli.edit.projects.docker.actions;
import etabli.edit.projects.docker.helper;
import etabli.process_runner;

export namespace etabli::edit {
    class ComposeHelper {
    public:
        static std::unique_ptr<ProcessRunner> readServices(
            const DockerHelper &docker,
            std::function<void(DockerServices)> onComplete);
    };
}
