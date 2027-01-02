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

export module etabli.deferred_actions;

import std;

export namespace etabli {
    class DeferredActions {
    public:
        void push(std::function<void()> action) {
            auto lock = std::lock_guard(mutex);
            pending.push_back(std::move(action));
        }

        void process() {
            {
                auto lock = std::lock_guard(mutex);
                ready.splice(ready.end(), pending);
            }
            while (!ready.empty()) {
                auto action = std::move(ready.front());
                ready.pop_front();
                action();
            }
        }

    private:
        std::mutex mutex;
        std::list<std::function<void()>> pending;
        std::list<std::function<void()>> ready;
    };
}
