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
