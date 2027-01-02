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

export module etabli.event_manager;

import std;
export import etabli.event_handler_manager;

export namespace etabli {
    using EventCallback = std::function<void(void *)>;

    template <typename Payload = void> struct Event final {
        constexpr Event() = default;
        Event(const Event &) = delete;
        Event &operator=(const Event &) = delete;
    };

    class EventManager final : public EventHandlerManager<EventData, EventCallback> {
    public:
        EventManager(std::size_t reservedCapacity = 0);

        template <typename Payload>
        void push(
            const Event<Payload> &type,
            std::type_identity_t<Payload> payload,
            const EventId target = INVALID_EVENT_ID) {
            enqueue(&type, EventMessage<Payload>{{.id = target}, std::move(payload)});
        }

        void push(
            const Event<> &type,
            const EventId target = INVALID_EVENT_ID) {
            enqueue(&type, EventMessage<void>{{.id = target}});
        }

        template <typename Payload>
        void pushFrom(
            EventId windowId,
            const Event<Payload> &type,
            std::type_identity_t<Payload> payload) {
            enqueue(&type, EventMessage<Payload>{{.windowId = windowId}, std::move(payload)});
        }

        void pushFrom(
            EventId windowId,
            const Event<> &type) {
            enqueue(&type, EventMessage<void>{{.windowId = windowId}});
        }

        template <
            typename Payload,
            typename Function>
        EventId subscribe(
            const Event<Payload> &type,
            const EventId target,
            Function function) {
            return subscribe(type, std::vector{target}, std::move(function));
        }

        template <
            typename Payload,
            typename Function>
        EventId subscribe(
            const Event<Payload> &type,
            const std::vector<EventId> &targets,
            Function function) {
            return add(&type, targets, eraseCallback<Payload>(std::move(function)));
        }

        template <
            typename Payload,
            typename Function>
        EventId subscribe(
            const Event<Payload> &type,
            Function function) {
            return subscribe(type, INVALID_EVENT_ID, std::move(function));
        }

        void process();

        void cleanup();

    private:
        std::mutex queueMutex;
        bool closed{false};
        std::vector<std::function<void(const Handlers &)>> pending;
        std::vector<std::function<void(const Handlers &)>> processing;

        template <typename Payload>
        void enqueue(
            const void *type,
            EventMessage<Payload> event) {
            auto message = std::make_shared<EventMessage<Payload>>(std::move(event));
            auto lock = std::lock_guard(queueMutex);
            if (closed) return;
            pending.emplace_back([type, message = std::move(message)](const Handlers &subscriptions) {
                dispatch(subscriptions, type, *message, message.get());
            });
        }
    };
}
