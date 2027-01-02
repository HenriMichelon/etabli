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
#include <xcb/xcb.h>

module etabli.app.global_shortcuts;

import std;
import etabli.ui.key_chord;
import etabli.window_event;
import etabli.window_handles;

namespace etabli {
    namespace {

        struct X11Shortcuts {
            std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)> connection{nullptr, xcb_disconnect};
            xcb_window_t root{};
            xcb_window_t previousWindow{};
            std::array<std::pair<xcb_keycode_t, std::uint16_t>, GlobalShortcuts::desktopSlot + 1> grabs{};
            xcb_timestamp_t activationTime{};

            X11Shortcuts() {
                int screen{};
                connection.reset(xcb_connect(nullptr, &screen));
                if (xcb_connection_has_error(connection.get())) {
                    connection.reset();
                    return;
                }
                auto screens = xcb_setup_roots_iterator(xcb_get_setup(connection.get()));
                while (screen-- > 0 && screens.rem) {
                    xcb_screen_next(&screens);
                }
                if (screens.rem) {
                    root = screens.data->root;
                }
            }

            xcb_keycode_t keycode(const KeyChord &chord) const {
                if (const auto code = std::get_if<KeyCode>(&chord.key)) {
                    const auto value = static_cast<unsigned>(*code);
                    return value < 248 ? value + 8 : 0;
                }
                const auto character = upperAscii(std::get<char32_t>(chord.key));
                const auto symbol = character <= 0xff ? static_cast<xcb_keysym_t>(character)
                                                      : 0x01000000u | static_cast<xcb_keysym_t>(character);
                const auto *setup = xcb_get_setup(connection.get());
                const auto count = setup->max_keycode - setup->min_keycode + 1;
                const auto cookie = xcb_get_keyboard_mapping(connection.get(), setup->min_keycode, count);
                const std::unique_ptr<xcb_get_keyboard_mapping_reply_t, decltype(&std::free)> mapping{
                    xcb_get_keyboard_mapping_reply(connection.get(), cookie, nullptr),
                    std::free};
                if (!mapping) {
                    return 0;
                }
                const auto *symbols = xcb_get_keyboard_mapping_keysyms(mapping.get());
                for (int index = 0; index < count; ++index) {
                    const auto *keys = symbols + index * mapping->keysyms_per_keycode;
                    for (int level = 0; level < mapping->keysyms_per_keycode; ++level) {
                        if (keys[level] == symbol ||
                            (character >= U'A' && character <= U'Z' && keys[level] == symbol + ('a' - 'A'))) {
                            return setup->min_keycode + index;
                        }
                    }
                }
                return 0;
            }

            void update(const GlobalShortcuts::Bindings &bindings) {
                if (!root) {
                    return;
                }
                xcb_ungrab_key(connection.get(), XCB_GRAB_ANY, root, XCB_MOD_MASK_ANY);
                grabs = {};
                for (std::size_t slot = 0; slot < bindings.size(); ++slot) {
                    const auto &chord = bindings[slot];
                    if (!chord) {
                        continue;
                    }
                    const auto key = keycode(*chord);
                    if (!key) {
                        continue;
                    }
                    const auto &mods = chord->modifiers;
                    const auto mask = (mods.shift ? XCB_MOD_MASK_SHIFT : 0) | (mods.ctrl ? XCB_MOD_MASK_CONTROL : 0) |
                                      (mods.alt ? XCB_MOD_MASK_1 : 0) | (mods.super ? XCB_MOD_MASK_4 : 0);
                    grabs[slot] = {key, mask};
                    for (const auto locks :
                         {0, int{XCB_MOD_MASK_LOCK}, int{XCB_MOD_MASK_2}, XCB_MOD_MASK_LOCK | XCB_MOD_MASK_2}) {
                        const auto cookie = xcb_grab_key_checked(
                            connection.get(),
                            false,
                            root,
                            mask | locks,
                            key,
                            XCB_GRAB_MODE_ASYNC,
                            XCB_GRAB_MODE_ASYNC);
                        std::free(xcb_request_check(connection.get(), cookie));
                    }
                }
                xcb_flush(connection.get());
            }

            GlobalShortcuts::Activations pollEvents() {
                GlobalShortcuts::Activations activated;
                if (!connection) {
                    return activated;
                }
                while (auto *event = xcb_poll_for_event(connection.get())) {
                    if ((event->response_type & 0x7f) == XCB_KEY_PRESS) {
                        const auto &key = *reinterpret_cast<xcb_key_press_event_t *>(event);
                        const auto modifiers = key.state & (XCB_MOD_MASK_SHIFT | XCB_MOD_MASK_CONTROL | XCB_MOD_MASK_1 |
                                                            XCB_MOD_MASK_4);
                        for (std::size_t slot = 0; slot < grabs.size(); ++slot) {
                            const auto [code, mask] = grabs[slot];
                            if (key.detail == code && modifiers == mask) {
                                activated.set(slot);
                                activationTime = key.time;
                            }
                        }
                    }
                    std::free(event);
                }
                return activated;
            }
        };
    }

    struct GlobalShortcuts::Backend {
        std::array<std::string, desktopSlot + 1> encoded;
        X11Shortcuts x11;
    };

    GlobalShortcuts::GlobalShortcuts(
        WindowSystem system,
        bool) {
        if (system == WindowSystem::x11) {
            backend = std::make_unique<Backend>();
        }
    }
    GlobalShortcuts::~GlobalShortcuts() = default;

    GlobalShortcuts::Activations GlobalShortcuts::poll(const Bindings &bindings) {
        if (!backend) {
            return {};
        }
        decltype(backend->encoded) encoded;
        std::ranges::transform(bindings, encoded.begin(), [](const auto &chord) { return encodeChord(chord); });
        if (encoded != backend->encoded) {
            backend->encoded = encoded;
            backend->x11.update(bindings);
        }
        return backend->x11.pollEvents();
    }

    void GlobalShortcuts::showDesktop(WindowHandles target) {
        if (!backend || !backend->x11.root || !target.x11Window) {
            return;
        }
        auto &x11 = backend->x11;
        constexpr std::string_view name = "_NET_ACTIVE_WINDOW";
        const auto cookie = xcb_intern_atom(x11.connection.get(), false, name.size(), name.data());
        const std::unique_ptr<xcb_intern_atom_reply_t, decltype(&std::free)> atom{
            xcb_intern_atom_reply(x11.connection.get(), cookie, nullptr),
            std::free};
        if (!atom) {
            return;
        }
        const auto activeWindowCookie = xcb_get_property(
            x11.connection.get(),
            false,
            x11.root,
            atom->atom,
            XCB_ATOM_WINDOW,
            0,
            1);
        const std::unique_ptr<xcb_get_property_reply_t, decltype(&std::free)> activeWindow{
            xcb_get_property_reply(x11.connection.get(), activeWindowCookie, nullptr),
            std::free};
        xcb_window_t foreground{};
        if (activeWindow && activeWindow->format == 32 && activeWindow->value_len == 1) {
            foreground = *static_cast<const xcb_window_t *>(xcb_get_property_value(activeWindow.get()));
        }

        xcb_window_t window = target.x11Window;
        if (foreground == window) {
            window = std::exchange(x11.previousWindow, XCB_WINDOW_NONE);
            if (!window) {
                return;
            }
            const auto attributesCookie = xcb_get_window_attributes(x11.connection.get(), window);
            const std::unique_ptr<xcb_get_window_attributes_reply_t, decltype(&std::free)> attributes{
                xcb_get_window_attributes_reply(x11.connection.get(), attributesCookie, nullptr),
                std::free};
            if (!attributes) {
                return;
            }
        } else {
            x11.previousWindow = foreground;
        }

        xcb_client_message_event_t event{};
        event.response_type = XCB_CLIENT_MESSAGE;
        event.format = 32;
        event.window = window;
        event.type = atom->atom;
        event.data.data32[0] = 2;
        event.data.data32[1] = x11.activationTime;
        xcb_send_event(
            x11.connection.get(),
            false,
            x11.root,
            XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
            reinterpret_cast<const char *>(&event));
        xcb_flush(x11.connection.get());
    }
}
