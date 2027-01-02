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
#include <csignal>

export module etabli.application_entry;

import std;

namespace {
    std::atomic_flag interrupted;

    void handleInterrupt(int) { interrupted.test_and_set(std::memory_order_relaxed); }
}

export namespace etabli {
    void installInterruptHandler() {
        if (std::signal(SIGINT, handleInterrupt) == SIG_ERR) {
            throw std::runtime_error("Unable to install the SIGINT handler");
        }
    }

    bool isInterrupted() { return interrupted.test(std::memory_order_relaxed); }
}
