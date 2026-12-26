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
