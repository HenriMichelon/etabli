export module etabli.signal_manager;

import std;
import etabli.event_handler_manager;

export namespace etabli {
    using SignalCallback = std::function<void(void *)>;

    template <typename Payload = void> struct Signal final {
        constexpr Signal() = default;
        Signal(const Signal &) = delete;
        Signal &operator=(const Signal &) = delete;
    };

    class SignalManager final : public EventHandlerManager<SignalData, SignalCallback> {
    public:
        template <
            typename Payload,
            typename Function>
        EventId subscribe(
            const Signal<Payload> &type,
            Function function) {
            return add(&type, {INVALID_EVENT_ID}, eraseCallback<Payload>(std::move(function)));
        }

        template <typename Payload>
        void fire(
            const Signal<Payload> &type,
            std::type_identity_t<Payload> payload) {
            SignalMessage<Payload> event{{}, std::move(payload)};
            dispatch(snapshot(), &type, event, &event);
        }

        void fire(const Signal<> &type) {
            SignalMessage<void> event{};
            dispatch(snapshot(), &type, event, &event);
        }
    };
}
