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

module etabli.edit.projects.cmake.debug.debuggers;

import std;
import etabli.edit.projects.cmake.debug.debugger;

namespace etabli::edit {
    std::vector<std::shared_ptr<Debugger>> &Debuggers::registry() {
        static auto debuggers = std::vector<std::shared_ptr<Debugger>>{};
        return debuggers;
    }

    void Debuggers::add(const std::shared_ptr<Debugger> &debugger) {
        if (debugger == nullptr) {
            return;
        }
        remove(debugger->getName());
        registry().push_back(debugger);
    }

    void Debuggers::remove(const std::string &name) {
        std::erase_if(registry(), [&name](const auto &debugger) { return debugger->getName() == name; });
    }

    std::shared_ptr<Debugger> Debuggers::byName(const std::string &name) {
        const auto found = std::ranges::find_if(registry(), [&name](const auto &debugger) {
            return debugger->getName() == name;
        });
        return found == registry().end() ? nullptr : *found;
    }

    std::vector<std::string> Debuggers::names() {
        auto result = std::vector<std::string>{};
        result.reserve(registry().size());
        for (const auto &debugger : registry()) {
            result.push_back(debugger->getName());
        }
        return result;
    }

}
