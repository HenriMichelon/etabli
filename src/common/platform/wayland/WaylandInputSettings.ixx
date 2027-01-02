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
#include "etabli-input-settings-client-protocol.h"
#include <errno.h>
#include <poll.h>
#endif

export module etabli.platform.wayland.input_settings;

import std;

export namespace etabli {
    enum class InputSetting : std::size_t {
        RepeatRate,
        RepeatDelay,
        Acceleration,
        AccelerationProfile,
        Tap,
        NaturalScroll,
        TwoFingerScroll,
        DisableWhileTyping,
        Count,
    };

    using InputSettingValues = std::array<std::optional<int>, static_cast<std::size_t>(InputSetting::Count)>;

    struct InputSettingsDevice {
        std::uint32_t id{};
        std::string identity;
        std::string name;
        InputSettingValues values;
    };

    class WaylandInputSettings {
    private:
#ifdef USE_WAYLAND
        std::unique_ptr<wl_display, decltype(&wl_display_disconnect)> display{nullptr, wl_display_disconnect};
        std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{nullptr, wl_registry_destroy};
        std::unique_ptr<etabli_input_settings_manager_v1, decltype(&etabli_input_settings_manager_v1_destroy)> manager{
            nullptr, etabli_input_settings_manager_v1_destroy};
#endif
        std::vector<InputSettingsDevice> devices;
        bool ready{};
        bool failed{};

#ifdef USE_WAYLAND
        void disconnect() {
            manager.reset();
            registry.reset();
            display.reset();
            devices.clear();
            ready = false;
        }

        static void global(
            void *data,
            wl_registry *registry,
            std::uint32_t name,
            const char *interface,
            std::uint32_t) {
            auto &self = *static_cast<WaylandInputSettings *>(data);
            if (self.manager || std::string_view{interface} != etabli_input_settings_manager_v1_interface.name) {
                return;
            }
            self.manager.reset(
                static_cast<etabli_input_settings_manager_v1 *>(
                    wl_registry_bind(registry, name, &etabli_input_settings_manager_v1_interface, 1)));
            if (!self.manager) {
                return;
            }
            static constexpr etabli_input_settings_manager_v1_listener listener{
                .device =
                    [](void *data,
                       etabli_input_settings_manager_v1 *,
                       std::uint32_t id,
                       const char *identity,
                       const char *name) {
                        static_cast<WaylandInputSettings *>(data)->devices.push_back({id, identity, name, {}});
                    },
                .removed =
                    [](void *data, etabli_input_settings_manager_v1 *, std::uint32_t id) {
                        auto &devices = static_cast<WaylandInputSettings *>(data)->devices;
                        std::erase_if(devices, [id](const auto &device) { return device.id == id; });
                    },
                .setting =
                    [](void *data,
                       etabli_input_settings_manager_v1 *,
                       std::uint32_t id,
                       std::uint32_t setting,
                       std::int32_t value) {
                        auto &devices = static_cast<WaylandInputSettings *>(data)->devices;
                        const auto device = std::ranges::find(devices, id, &InputSettingsDevice::id);
                        if (device != devices.end() && setting < device->values.size()) {
                            device->values[setting] = value;
                        }
                    },
                .done =
                    [](void *data, etabli_input_settings_manager_v1 *) {
                        static_cast<WaylandInputSettings *>(data)->ready = true;
                    },
                .failed =
                    [](void *data, etabli_input_settings_manager_v1 *) {
                        static_cast<WaylandInputSettings *>(data)->failed = true;
                    },
            };
            etabli_input_settings_manager_v1_add_listener(self.manager.get(), &listener, &self);
        }
#endif

    public:
        WaylandInputSettings() {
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

        void poll() {
#ifdef USE_WAYLAND
            if (!display) {
                return;
            }
            if (wl_display_dispatch_pending(display.get()) < 0 || wl_display_prepare_read(display.get()) < 0) {
                disconnect();
                return;
            }
            if (wl_display_flush(display.get()) < 0 && errno != EAGAIN) {
                wl_display_cancel_read(display.get());
                disconnect();
                return;
            }
            pollfd descriptor{.fd = wl_display_get_fd(display.get()), .events = POLLIN, .revents = 0};
            if (::poll(&descriptor, 1, 0) <= 0) {
                wl_display_cancel_read(display.get());
                return;
            }
            if (wl_display_read_events(display.get()) < 0 || wl_display_dispatch_pending(display.get()) < 0) {
                disconnect();
            }
#endif
        }

        bool isReady() const { return ready; }

        bool takeFailure() { return std::exchange(failed, false); }

        const std::vector<InputSettingsDevice> &getDevices() const { return devices; }

        void set(
            std::uint32_t id,
            InputSetting setting,
            int value) {
#ifdef USE_WAYLAND
            if (ready && manager) {
                etabli_input_settings_manager_v1_set_setting(
                    manager.get(),
                    id,
                    static_cast<std::uint32_t>(setting),
                    value);
                wl_display_flush(display.get());
            }
#endif
        }
    };
}
