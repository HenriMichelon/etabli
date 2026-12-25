export module etabli.resources.unique;

import std;
import etabli.event_handler_manager;

export namespace etabli {
    class UniqueResource {
    public:
        const EventId id = nextId.fetch_add(1, std::memory_order_relaxed);

        UniqueResource() = default;
        virtual ~UniqueResource() = default;
        UniqueResource(const UniqueResource &) : UniqueResource{} {}
        UniqueResource &operator=(const UniqueResource &) { return *this; }

    private:
        inline static std::atomic<EventId> nextId{1};
    };
}
