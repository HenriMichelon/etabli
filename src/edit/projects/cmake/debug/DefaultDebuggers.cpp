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

module etabli.edit.projects.cmake.debug.debugger_defaults;

import std;
import etabli.edit.projects.cmake.debug.debuggers;
import etabli.edit.projects.cmake.debug.debugger_gdb;
import etabli.edit.projects.cmake.debug.debugger_lldb;

namespace etabli::edit {

    void registerDefaultDebuggers() {
        [[maybe_unused]] static const auto registered = [] {
            Debuggers::add(std::make_shared<GdbDebugger>());
            Debuggers::add(std::make_shared<LldbDebugger>());
            return true;
        }();
    }

}
