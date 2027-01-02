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
