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

module;
#include "wlr-foreign-toplevel-management-client-protocol.h"

export module etabli.platform.wayland.toplevels;

import std;
import etabli.window_backend;

export namespace etabli {
    struct WaylandToplevelEntry {
        std::unique_ptr<zwlr_foreign_toplevel_handle_v1, decltype(&zwlr_foreign_toplevel_handle_v1_destroy)> handle;
        SessionToplevel pending;
        std::optional<SessionToplevel> published;
    };

    class WaylandToplevels {
    public:
        WaylandToplevels(
            wl_registry *registry,
            std::uint32_t name) {
            manager.reset(
                static_cast<zwlr_foreign_toplevel_manager_v1 *>(
                    wl_registry_bind(registry, name, &zwlr_foreign_toplevel_manager_v1_interface, 1)));
            if (!manager) {
                throw std::runtime_error("Cannot bind Wayland foreign toplevel manager");
            }
            static constexpr zwlr_foreign_toplevel_manager_v1_listener listener{
                .toplevel = onToplevel,
                .finished = onFinished,
            };
            zwlr_foreign_toplevel_manager_v1_add_listener(manager.get(), &listener, this);
        }

        std::optional<std::uint64_t> getRevision() const { return manager ? std::optional{revision} : std::nullopt; }

        std::vector<SessionToplevel> getWindows() const {
            std::vector<SessionToplevel> windows;
            windows.reserve(entries.size());
            for (const auto &entry : entries | std::views::values) {
                if (entry.published) {
                    windows.push_back(*entry.published);
                }
            }
            std::ranges::sort(windows, {}, &SessionToplevel::id);
            return windows;
        }

        void activate(
            std::uint64_t id,
            wl_seat *seat) const {
            if (!manager || !seat) {
                return;
            }
            const auto windows = entries | std::views::values;
            const auto entry = std::ranges::find_if(windows, [id](const auto &entry) {
                return entry.published && entry.published->id == id;
            });
            if (entry != windows.end()) {
                zwlr_foreign_toplevel_handle_v1_activate((*entry).handle.get(), seat);
            }
        }

        void checkDispatch() const {
            if (callbackError) {
                std::rethrow_exception(callbackError);
            }
        }

    private:
        std::unique_ptr<zwlr_foreign_toplevel_manager_v1, decltype(&zwlr_foreign_toplevel_manager_v1_destroy)> manager{
            nullptr, zwlr_foreign_toplevel_manager_v1_destroy};
        std::map<zwlr_foreign_toplevel_handle_v1 *, WaylandToplevelEntry> entries;
        std::exception_ptr callbackError;
        std::uint64_t revision{};
        std::uint64_t nextId = 1;

        static void onToplevel(
            void *context,
            zwlr_foreign_toplevel_manager_v1 *,
            zwlr_foreign_toplevel_handle_v1 *handle) {
            auto &self = *static_cast<WaylandToplevels *>(context);
            WaylandToplevelEntry entry{{handle, zwlr_foreign_toplevel_handle_v1_destroy}, {.id = self.nextId++}, {}};
            try {
                self.entries.emplace(handle, std::move(entry));
                static constexpr zwlr_foreign_toplevel_handle_v1_listener listener{
                    .title = onTitle,
                    .app_id = onAppId,
                    .output_enter = [](void *, zwlr_foreign_toplevel_handle_v1 *, wl_output *) {},
                    .output_leave = [](void *, zwlr_foreign_toplevel_handle_v1 *, wl_output *) {},
                    .state = onState,
                    .done = onDone,
                    .closed = onClosed,
                };
                zwlr_foreign_toplevel_handle_v1_add_listener(handle, &listener, &self);
            } catch (...) {
                self.callbackError = std::current_exception();
            }
        }

        static void onTitle(
            void *context,
            zwlr_foreign_toplevel_handle_v1 *handle,
            const char *title) {
            auto &self = *static_cast<WaylandToplevels *>(context);
            try {
                self.entries.at(handle).pending.title = title;
            } catch (...) {
                self.callbackError = std::current_exception();
            }
        }

        static void onAppId(
            void *context,
            zwlr_foreign_toplevel_handle_v1 *handle,
            const char *appId) {
            auto &self = *static_cast<WaylandToplevels *>(context);
            try {
                self.entries.at(handle).pending.appId = appId;
            } catch (...) {
                self.callbackError = std::current_exception();
            }
        }

        static void onState(
            void *context,
            zwlr_foreign_toplevel_handle_v1 *handle,
            wl_array *state) {
            auto &self = *static_cast<WaylandToplevels *>(context);
            const auto flags = std::span{
                static_cast<const std::uint32_t *>(state->data),
                state->size / sizeof(std::uint32_t)};
            self.entries.find(handle)->second.pending.active = std::ranges::find(
                                                                   flags,
                                                                   ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED) !=
                                                               flags.end();
        }

        static void onDone(
            void *context,
            zwlr_foreign_toplevel_handle_v1 *handle) {
            auto &self = *static_cast<WaylandToplevels *>(context);
            try {
                auto &entry = self.entries.at(handle);
                if (entry.published != entry.pending) {
                    entry.published = entry.pending;
                    ++self.revision;
                }
            } catch (...) {
                self.callbackError = std::current_exception();
            }
        }

        static void onClosed(
            void *context,
            zwlr_foreign_toplevel_handle_v1 *handle) {
            auto &self = *static_cast<WaylandToplevels *>(context);
            if (self.entries.erase(handle) != 0) {
                ++self.revision;
            }
        }

        static void onFinished(
            void *context,
            zwlr_foreign_toplevel_manager_v1 *) {
            auto &self = *static_cast<WaylandToplevels *>(context);
            self.entries.clear();
            self.manager.reset();
        }
    };
}
