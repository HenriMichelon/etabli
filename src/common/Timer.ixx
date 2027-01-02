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

export module etabli.timer;

import std;

export namespace etabli {
    class Timer {
    public:
        using Clock = std::chrono::steady_clock;

        Timer(
            Clock::time_point deadline,
            std::function<void()> callback)
            : deadline{deadline},
              callback{std::move(callback)} {}

        void stop() { callback = {}; }
        bool isPending() const { return static_cast<bool>(callback); }

        void process(Clock::time_point now) {
            if (callback && now >= deadline) {
                auto ready = std::exchange(callback, {});
                ready();
            }
        }

    private:
        Clock::time_point deadline;
        std::function<void()> callback;
    };
}
