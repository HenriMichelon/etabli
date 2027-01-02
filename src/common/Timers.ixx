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

export module etabli.timers;

import std;
export import etabli.timer;

export namespace etabli {
    class Timers {
    public:
        std::shared_ptr<Timer> create(
            float seconds,
            std::function<void()> callback) {
            if (!std::isfinite(seconds) || seconds < 0 ||
                seconds >= std::chrono::duration<float>(Timer::Clock::duration::max() / 2).count()) {
                throw std::invalid_argument("Invalid timer delay");
            }
            const auto delay = std::chrono::duration_cast<Timer::Clock::duration>(
                std::chrono::duration<float>{seconds});
            auto timer = std::make_shared<Timer>(Timer::Clock::now() + delay, std::move(callback));
            pending.push_back(timer);
            return timer;
        }

        void process() {
            const auto now = Timer::Clock::now();
            ready.splice(ready.end(), pending);
            for (const auto &timer : ready) {
                timer->process(now);
            }
            std::erase_if(ready, [](const auto &timer) { return !timer->isPending(); });
        }

    private:
        std::list<std::shared_ptr<Timer>> pending;
        std::list<std::shared_ptr<Timer>> ready;
    };
}
