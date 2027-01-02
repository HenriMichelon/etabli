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

module etabli.event_manager;

import std;

namespace etabli {
    EventManager::EventManager(const std::size_t reservedCapacity) {
        pending.reserve(reservedCapacity);
        processing.reserve(reservedCapacity);
    }

    void EventManager::process() {
        const auto subs = [this] {
            auto lock = std::lock_guard(queueMutex);
            auto subscriptions = snapshot();
            processing.swap(pending);
            return subscriptions;
        }();

        try {
            for (auto &deliver : processing) {
                deliver(subs);
            }
        } catch (...) {
            processing.clear();
            throw;
        }
        processing.clear();
    }

    void EventManager::cleanup() {
        decltype(pending) discarded;
        {
            auto lock = std::lock_guard(queueMutex);
            closed = true;
            discarded.swap(pending);
        }
    }
}
