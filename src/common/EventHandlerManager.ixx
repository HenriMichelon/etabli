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

export module etabli.event_handler_manager;

import std;
import etabli.types;

export namespace etabli {
    using EventId = unique_id;
    inline constexpr EventId INVALID_EVENT_ID = INVALID_ID;

    struct EventData {
        EventId id{INVALID_EVENT_ID};
        bool consumed{false};
        EventId handlerId{INVALID_EVENT_ID};
        EventId windowId{INVALID_EVENT_ID};
    };

    struct SignalData {
        EventId handlerId{INVALID_EVENT_ID};
    };

    template <typename Payload> struct EventMessage final : EventData {
        const Payload payload;
    };

    template <> struct EventMessage<void> final : EventData {};

    template <typename Payload> struct SignalMessage final : SignalData {
        const Payload payload;
    };

    template <> struct SignalMessage<void> final : SignalData {};

    inline std::atomic<EventId> eventHandlerManagerNextHandlerId{1};

    template <typename DataType, typename Callback> class EventHandlerManager {
    public:
        void unsubscribe(EventId id) {
            removeIf([id](const Handler &handler) { return handler.id == id; });
        }

        virtual ~EventHandlerManager() = default;

    protected:
        struct Handler {
            EventId id;
            Callback callback;
            std::atomic<bool> active{true};
        };

        using HandlerList = std::vector<std::shared_ptr<Handler>>;
        using Handlers = std::unordered_map<const void *, std::unordered_map<EventId, HandlerList>>;

        template <
            typename Payload,
            typename Function>
        static Callback eraseCallback(Function function) {
            using Message = std::
                conditional_t<std::is_same_v<DataType, EventData>, EventMessage<Payload>, SignalMessage<Payload>>;
            return [function = std::move(function)](void *message) mutable {
                std::invoke(function, *static_cast<Message *>(message));
            };
        }

        EventId add(
            const void *type,
            const std::vector<EventId> &targets,
            Callback callback) {
            auto handler = std::make_shared<Handler>(
                eventHandlerManagerNextHandlerId.fetch_add(1),
                std::move(callback));
            auto lock = std::lock_guard(mutex);
            for (const auto target : targets) {
                auto &list = handlers[type][target];
                if (std::ranges::find(list, handler) == list.end()) {
                    list.push_back(handler);
                }
            }
            return handler->id;
        }

        Handlers snapshot() {
            auto lock = std::lock_guard(mutex);
            return handlers;
        }

        static void dispatch(
            const Handlers &subscriptions,
            const void *type,
            DataType &state,
            void *event) {
            const auto types = subscriptions.find(type);
            if (types == subscriptions.end()) {
                return;
            }
            EventId targetId = INVALID_EVENT_ID;
            if constexpr (std::is_same_v<DataType, EventData>) {
                targetId = state.id;
            }
            const auto target = types->second.find(targetId);
            if (target == types->second.end()) {
                return;
            }
            for (const auto &handler : target->second) {
                if (!handler->active.load()) {
                    continue;
                }
                state.handlerId = handler->id;
                handler->callback(event);
                if constexpr (std::is_same_v<DataType, EventData>) {
                    if (state.consumed) {
                        return;
                    }
                }
            }
        }

    private:
        std::mutex mutex;
        Handlers handlers;

        template <typename Predicate> void removeIf(Predicate matches) {
            auto lock = std::lock_guard(mutex);
            for (auto &[type, targets] : handlers) {
                for (auto &[target, list] : targets) {
                    std::erase_if(list, [&matches](const auto &handler) {
                        if (!matches(*handler)) {
                            return false;
                        }
                        handler->active.store(false);
                        return true;
                    });
                }
                std::erase_if(targets, [](const auto &entry) { return entry.second.empty(); });
            }
            std::erase_if(handlers, [](const auto &entry) { return entry.second.empty(); });
        }
    };
}
