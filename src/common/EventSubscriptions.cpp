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

module etabli.event_subscriptions;

import std;
import etabli.context;
import etabli.event_handler_manager;

namespace etabli {
    EventSubscriptions::EventSubscriptions()
        : EventSubscriptions{
              ctx().events,
              ctx().signals} {}

    EventSubscriptions::EventSubscriptions(
        EventManager &events,
        SignalManager &signals)
        : events{events},
          signals{signals} {}

    EventSubscriptions::~EventSubscriptions() { clear(); }

    EventId EventSubscriptions::store(
        const EventId id,
        const bool signal) {
        try {
            handlers.push_back({id, signal});
        } catch (...) {
            remove({id, signal});
            throw;
        }
        return id;
    }

    void EventSubscriptions::remove(const Subscription &subscription) {
        if (subscription.signal) {
            signals.unsubscribe(subscription.id);
        } else {
            events.unsubscribe(subscription.id);
        }
    }

    void EventSubscriptions::unsubscribe(const EventId id) {
        const auto handler = std::ranges::find(handlers, id, &Subscription::id);
        if (handler == handlers.end()) {
            return;
        }
        remove(*handler);
        handlers.erase(handler);
    }

    void EventSubscriptions::clear() {
        for (const auto &handler : handlers) {
            remove(handler);
        }
        handlers.clear();
    }
}
