export module etabli.event_subscriptions;

import std;
import etabli.event_handler_manager;
import etabli.event_manager;
import etabli.signal_manager;

export namespace etabli {
    class EventSubscriptions {
    public:
        EventSubscriptions();

        EventSubscriptions(
            EventManager &events,
            SignalManager &signals);

        ~EventSubscriptions();

        EventSubscriptions(const EventSubscriptions &) = delete;
        EventSubscriptions &operator=(const EventSubscriptions &) = delete;

        template <
            typename Payload,
            typename Function>
        EventId subscribe(
            const Event<Payload> &type,
            Function function) {
            return subscribe(type, INVALID_EVENT_ID, std::move(function));
        }

        template <
            typename Payload,
            typename Function>
        EventId subscribe(
            const Event<Payload> &type,
            EventId target,
            Function function) {
            return store(events.subscribe(type, target, std::move(function)), false);
        }

        template <
            typename Payload,
            typename Function>
        EventId subscribe(
            const Signal<Payload> &type,
            Function function) {
            return store(signals.subscribe(type, std::move(function)), true);
        }
        void unsubscribe(EventId id);

        void clear();

    private:
        struct Subscription {
            EventId id;
            bool signal;
        };
        EventManager &events;
        SignalManager &signals;
        std::vector<Subscription> handlers;

        EventId store(
            EventId id,
            bool signal);

        void remove(const Subscription &subscription);
    };
}
