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

export module etabli.async_tasks_pool;

import std;
import etabli.types;

export namespace etabli {

    /**
     * %A pool of asynchronous tasks executed in background worker threads.
     */
    class AsyncTasksPool {
    public:
        /**
         * Creates a new pool with a given number of worker threads
         */
        AsyncTasksPool(std::size_t threadCount);

        /**
         * Pushes a task to the pool.
         * @tparam L The type of the task (usually a lambda).
         * @param lambda The task to be executed.
         */
        template <typename L> void push(L &&lambda) {
            {
                auto lock = std::lock_guard(mutex);
                pendingTasks.emplace(std::forward<L>(lambda));
                pendingTasksCount.fetch_add(1, std::memory_order_acq_rel);
            }
            queueCv.notify_one();
        }

        bool haveRunningTasks() const { return pendingTasksCount.load(std::memory_order_acquire) > 0; }

        void _waitAll();

        ~AsyncTasksPool();
        AsyncTasksPool(const AsyncTasksPool &) = delete;
        AsyncTasksPool &operator=(const AsyncTasksPool &) = delete;

    private:
        std::mutex mutex;
        std::condition_variable_any queueCv;
        std::queue<std::function<void()>> pendingTasks;
        std::atomic<std::size_t> pendingTasksCount{0};
        std::condition_variable idleCv;
        std::vector<std::jthread> workers;

        void worker(const std::stop_token &stopToken);
    };

}
