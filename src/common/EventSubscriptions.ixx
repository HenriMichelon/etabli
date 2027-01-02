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
