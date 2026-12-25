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
