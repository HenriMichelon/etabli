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
