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

module etabli.async_tasks_pool;

import std;

namespace etabli {

    AsyncTasksPool::AsyncTasksPool(const std::size_t threadCount) {
        workers.reserve(threadCount);
        for (auto i = 0; i < threadCount; i++) {
            workers.emplace_back([this](const std::stop_token &stopToken) { worker(stopToken); });
        }
    }

    void AsyncTasksPool::worker(const std::stop_token &stopToken) {
        while (true) {
            std::function<void()> task;
            {
                auto lock = std::unique_lock(mutex);
                queueCv.wait(lock, stopToken, [this] { return !pendingTasks.empty(); });
                if (pendingTasks.empty()) {
                    return;
                }
                task = std::move(pendingTasks.front());
                pendingTasks.pop();
            }
            task();
            {
                auto lock = std::lock_guard(mutex);
                if (pendingTasksCount.fetch_sub(1, std::memory_order_acq_rel) == 1) {
                    idleCv.notify_all();
                }
            }
        }
    }

    void AsyncTasksPool::_waitAll() {
        auto lock = std::unique_lock(mutex);
        idleCv.wait(lock, [this] { return pendingTasksCount.load(std::memory_order_acquire) == 0; });
    }

    AsyncTasksPool::~AsyncTasksPool() {
        _waitAll();
        for (auto &worker : workers) {
            worker.request_stop();
        }
        queueCv.notify_all();
        for (auto &worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

}
