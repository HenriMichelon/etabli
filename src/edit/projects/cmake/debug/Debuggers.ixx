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

export module etabli.edit.projects.cmake.debug.debuggers;

import std;
import etabli.edit.projects.cmake.debug.debugger;

export namespace etabli::edit {
    class Debuggers {
    public:
        static void add(const std::shared_ptr<Debugger> &debugger);

        static void remove(const std::string &name);

        static std::shared_ptr<Debugger> byName(const std::string &name);

        static std::vector<std::string> names();

        static const std::vector<std::shared_ptr<Debugger>> &getAll() { return registry(); }

    private:
        static std::vector<std::shared_ptr<Debugger>> &registry();
    };
}
