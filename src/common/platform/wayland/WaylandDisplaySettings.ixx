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

#ifdef USE_WAYLAND
#include "etabli-display-settings-client-protocol.h"
#include <errno.h>
#include <poll.h>
#endif

export module etabli.platform.wayland.display_settings;

import std;

export namespace etabli {
    enum class DisplaySettingsCommand {
        Preview,
        Confirm,
        Revert,
        Identify,
        Save,
        Load,
        Rename,
        Delete,
        Automatic,
        Prompt,
    };

    enum class IdleSetting : std::uint32_t {
        LockDelay,
        OutputDelay,
        LidLock,
        LidOutputOff,
    };

    class WaylandDisplaySettings {
    private:
#ifdef USE_WAYLAND
        std::unique_ptr<wl_display, decltype(&wl_display_disconnect)> display{nullptr, wl_display_disconnect};
        std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{nullptr, wl_registry_destroy};
        std::unique_ptr<etabli_display_settings_manager_v1, decltype(&etabli_display_settings_manager_v1_destroy)>
            manager{nullptr, etabli_display_settings_manager_v1_destroy};
        std::unique_ptr<etabli_idle_settings_manager_v1, decltype(&etabli_idle_settings_manager_v1_destroy)>
            idleManager{nullptr, etabli_idle_settings_manager_v1_destroy};
        std::string partialState;
        bool statePending{};

        static void global(
            void *data,
            wl_registry *registry,
            std::uint32_t name,
            const char *interface,
            std::uint32_t) {
            auto &self = *static_cast<WaylandDisplaySettings *>(data);
            if (std::string_view{interface} == etabli_idle_settings_manager_v1_interface.name && !self.idleManager) {
                self.idleManager.reset(static_cast<etabli_idle_settings_manager_v1 *>(
                    wl_registry_bind(registry, name, &etabli_idle_settings_manager_v1_interface, 1)));
                if (self.idleManager) {
                    static constexpr etabli_idle_settings_manager_v1_listener listener{
                        .idle_setting = [](void *data, etabli_idle_settings_manager_v1 *, std::uint32_t key,
                                           std::uint32_t value) {
                            auto &self = *static_cast<WaylandDisplaySettings *>(data);
                            if (key < self.idleSettings.size()) {
                                self.idleSettings[key] = value;
                                self.idleUpdates[key] = value;
                            }
                        },
                    };
                    etabli_idle_settings_manager_v1_add_listener(self.idleManager.get(), &listener, &self);
                }
                return;
            }
            if (self.manager || std::string_view{interface} != etabli_display_settings_manager_v1_interface.name) {
                return;
            }
            self.manager.reset(
                static_cast<etabli_display_settings_manager_v1 *>(
                    wl_registry_bind(registry, name, &etabli_display_settings_manager_v1_interface, 1)));
            if (!self.manager) {
                return;
            }
            static constexpr etabli_display_settings_manager_v1_listener listener{
                .new_display =
                    [](void *data, etabli_display_settings_manager_v1 *) {
                        static_cast<WaylandDisplaySettings *>(data)->newDisplay = true;
                    },
                .state_part =
                    [](void *data, etabli_display_settings_manager_v1 *, wl_array *part) {
                        auto &self = *static_cast<WaylandDisplaySettings *>(data);
                        if (part->size) {
                            self.partialState.append(static_cast<const char *>(part->data), part->size);
                        }
                    },
                .state_done =
                    [](void *data, etabli_display_settings_manager_v1 *, std::uint32_t revision) {
                        auto &self = *static_cast<WaylandDisplaySettings *>(data);
                        self.revision = revision;
                        self.state = std::exchange(self.partialState, {});
                        self.statePending = false;
                    },
                .result =
                    [](void *data, etabli_display_settings_manager_v1 *, std::uint32_t success) {
                        static_cast<WaylandDisplaySettings *>(data)->result = success != 0;
                    },
            };
            etabli_display_settings_manager_v1_add_listener(self.manager.get(), &listener, &self);
        }

        void disconnect() {
            idleManager.reset();
            manager.reset();
            registry.reset();
            display.reset();
        }
#endif
        std::optional<std::string> state;
        std::optional<bool> result;
        std::uint32_t revision{};
        bool newDisplay{};

        std::array<std::optional<std::uint32_t>, 4> idleSettings;
        std::array<std::optional<std::uint32_t>, 4> idleUpdates;
        bool idleRequested{};

    public:
        WaylandDisplaySettings() {
#ifdef USE_WAYLAND
            display.reset(wl_display_connect(nullptr));
            if (!display) {
                return;
            }
            registry.reset(wl_display_get_registry(display.get()));
            if (!registry) {
                disconnect();
                return;
            }
            static constexpr wl_registry_listener listener{
                .global = global,
                .global_remove = [](void *, wl_registry *, std::uint32_t) {},
            };
            wl_registry_add_listener(registry.get(), &listener, this);
#endif
        }

        bool connected() const {
#ifdef USE_WAYLAND
            return display != nullptr;
#else
            return false;
#endif
        }

        void poll(bool requestState = true) {
#ifdef USE_WAYLAND
            if (!display) {
                return;
            }
            if (wl_display_dispatch_pending(display.get()) < 0 || wl_display_prepare_read(display.get()) < 0) {
                disconnect();
                return;
            }
            const auto sent = wl_display_flush(display.get());
            if (sent < 0 && errno != EAGAIN) {
                wl_display_cancel_read(display.get());
                disconnect();
                return;
            }
            pollfd descriptor{.fd = wl_display_get_fd(display.get()), .events = POLLIN, .revents = 0};
            const auto ready = ::poll(&descriptor, 1, 0);
            if (ready > 0) {
                if (wl_display_read_events(display.get()) < 0 || wl_display_dispatch_pending(display.get()) < 0) {
                    disconnect();
                    return;
                }
            } else {
                wl_display_cancel_read(display.get());
            }
            if (requestState && manager && !statePending) {
                etabli_display_settings_manager_v1_get_state(manager.get());
                statePending = true;
            }
#endif
        }

        void pollIdleSettings() {
            poll(false);
#ifdef USE_WAYLAND
            if (idleManager && !idleRequested) {
                etabli_idle_settings_manager_v1_get_idle_settings(idleManager.get());
                idleRequested = true;
            }
#endif
        }

        std::optional<std::uint32_t> getIdleSetting(IdleSetting key) const {
            return idleSettings[static_cast<std::size_t>(key)];
        }

        std::optional<std::uint32_t> takeIdleUpdate(IdleSetting key) {
            return std::exchange(idleUpdates[static_cast<std::size_t>(key)], std::nullopt);
        }

        void setIdleSetting(IdleSetting key, std::uint32_t value) {
#ifdef USE_WAYLAND
            if (idleManager && idleRequested) {
                etabli_idle_settings_manager_v1_set_idle_setting(idleManager.get(), static_cast<std::uint32_t>(key), value);
            }
#endif
        }

        bool takeNewDisplay() { return std::exchange(newDisplay, false); }

        std::uint32_t getRevision() const { return revision; }

        std::optional<std::string> takeState() { return std::exchange(state, std::nullopt); }

        std::optional<bool> takeResult() { return std::exchange(result, std::nullopt); }

        bool send(
            DisplaySettingsCommand command,
            const std::string &value = {},
            const std::string &other = {}) {
#ifdef USE_WAYLAND
            if (!manager || (command == DisplaySettingsCommand::Preview && value.size() > 3800)) {
                return false;
            }
            auto *proxy = manager.get();
            switch (command) {
            case DisplaySettingsCommand::Preview:
                etabli_display_settings_manager_v1_preview(proxy, revision, value.c_str());
                break;
            case DisplaySettingsCommand::Confirm:
                etabli_display_settings_manager_v1_confirm(proxy);
                break;
            case DisplaySettingsCommand::Revert:
                etabli_display_settings_manager_v1_revert(proxy);
                break;
            case DisplaySettingsCommand::Identify:
                etabli_display_settings_manager_v1_identify(proxy);
                break;
            case DisplaySettingsCommand::Save:
                etabli_display_settings_manager_v1_save_profile(proxy, value.c_str());
                break;
            case DisplaySettingsCommand::Load:
                etabli_display_settings_manager_v1_load_profile(proxy, value.c_str());
                break;
            case DisplaySettingsCommand::Rename:
                etabli_display_settings_manager_v1_rename_profile(proxy, value.c_str(), other.c_str());
                break;
            case DisplaySettingsCommand::Delete:
                etabli_display_settings_manager_v1_delete_profile(proxy, value.c_str());
                break;
            case DisplaySettingsCommand::Automatic:
                etabli_display_settings_manager_v1_set_automatic_profile(proxy, value.c_str());
                break;
            case DisplaySettingsCommand::Prompt:
                etabli_display_settings_manager_v1_set_prompt(proxy, value == "1");
                break;
            }
            return true;
#else
            return false;
#endif
        }
    };
}
