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

#include "etabli-window-actions-client-protocol.h"
#include "ext-session-lock-client-protocol.h"
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

module etabli.lock;

import std;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.lock.authentication;
import etabli.lock.screen_window;
import etabli.log;
import etabli.native_window;
import etabli.window_backend;
import etabli.window_event;
import etabli.window_handles;

namespace etabli {
    void Lock::clearPassword() {
        explicit_bzero(password.data(), password.size());
        passwordSize = 0;
        if (compose) {
            xkb_compose_state_reset(compose);
        }
    }

    void Lock::closeSurface(LockOutput &output) {
        output.window.reset();
        output.panel.reset();
        if (output.role) {
            ext_session_lock_surface_v1_destroy(output.role);
        }
        if (output.surface) {
            wl_surface_destroy(output.surface);
        }
        output = {.name = output.name, .output = output.output};
    }

    void Lock::closeOutput(LockOutput &output) {
        closeSurface(output);
        wl_output_destroy(output.output);
    }

    void Lock::addSurface(LockOutput &output) {
        output.surface = wl_compositor_create_surface(compositor);
        if (output.surface) {
            output.role = ext_session_lock_v1_get_lock_surface(lock, output.surface, output.output);
        }
        if (!output.role) {
            Log::warning("Could not create a Wayland lock surface for output ", output.name);
            failed = true;
            return;
        }
        static constexpr ext_session_lock_surface_v1_listener listener{
            [](void *data, ext_session_lock_surface_v1 *, uint32_t serial, uint32_t width, uint32_t height) {
                auto &output = *static_cast<LockOutput *>(data);
                output.serial = serial;
                output.width = width;
                output.height = height;
                output.configurePending = true;
            },
        };
        ext_session_lock_surface_v1_add_listener(output.role, &listener, &output);
    }

    void Lock::registryGlobal(
        void *data,
        wl_registry *registry,
        uint32_t name,
        const char *interfaceName,
        uint32_t version) {
        auto &client = *static_cast<Lock *>(data);
        const std::string_view interface{interfaceName};
        if (interface == wl_compositor_interface.name) {
            client.compositor = static_cast<wl_compositor *>(
                wl_registry_bind(registry, name, &wl_compositor_interface, 1));
        } else if (interface == etabli_session_actions_v1_interface.name) {
            client.actions = static_cast<etabli_session_actions_v1 *>(
                wl_registry_bind(registry, name, &etabli_session_actions_v1_interface, 1));
            if (client.actions) {
                static constexpr etabli_session_actions_v1_listener listener{
                    [](void *, etabli_session_actions_v1 *, uint32_t) {},
                    [](void *data, etabli_session_actions_v1 *) { static_cast<Lock *>(data)->start(); },
                };
                etabli_session_actions_v1_add_listener(client.actions, &listener, &client);
            }
        } else if (interface == ext_session_lock_manager_v1_interface.name) {
            client.manager = static_cast<ext_session_lock_manager_v1 *>(
                wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1));
        } else if (interface == wl_output_interface.name) {
            auto *output = static_cast<wl_output *>(wl_registry_bind(registry, name, &wl_output_interface, 1));
            if (!output) {
                client.failed = true;
                return;
            }
            client.outputs.push_back({.name = name, .output = output});
            if (client.lock) {
                client.addSurface(client.outputs.back());
            }
        } else if (interface == wl_seat_interface.name && !client.seat) {
            client.seat = static_cast<wl_seat *>(
                wl_registry_bind(registry, name, &wl_seat_interface, std::min(version, 4u)));
            if (client.seat) {
                client.seatName = name;
                static constexpr wl_seat_listener listener{seatCapabilities, [](void *, wl_seat *, const char *) {}};
                wl_seat_add_listener(client.seat, &listener, &client);
            }
        }
    }

    void Lock::registryRemoved(
        void *data,
        wl_registry *,
        uint32_t name) {
        auto &client = *static_cast<Lock *>(data);
        const auto output = std::ranges::find(client.outputs, name, &LockOutput::name);
        if (output != client.outputs.end()) {
            closeOutput(*output);
            client.outputs.erase(output);
        } else if (name == client.seatName) {
            client.removeKeyboard();
            wl_seat_destroy(client.seat);
            client.seat = nullptr;
            client.seatName = 0;
        }
    }

    void Lock::removeKeyboard() {
        if (keyboard) {
            if (wl_keyboard_get_version(keyboard) >= WL_KEYBOARD_RELEASE_SINCE_VERSION) {
                wl_keyboard_release(keyboard);
            } else {
                wl_keyboard_destroy(keyboard);
            }
            keyboard = nullptr;
        }
        xkb_state_unref(keyState);
        keyState = nullptr;
        clearPassword();
        dirty = true;
    }

    void Lock::seatCapabilities(
        void *data,
        wl_seat *seat,
        uint32_t capabilities) {
        auto &client = *static_cast<Lock *>(data);
        if (!(capabilities & WL_SEAT_CAPABILITY_KEYBOARD)) {
            client.removeKeyboard();
            return;
        }
        if (client.keyboard) {
            return;
        }
        client.keyboard = wl_seat_get_keyboard(seat);
        if (!client.keyboard) {
            client.failed = true;
            return;
        }
        static constexpr wl_keyboard_listener listener{
            keyboardKeymap,
            [](void *, wl_keyboard *, uint32_t, wl_surface *, wl_array *) {},
            [](void *, wl_keyboard *, uint32_t, wl_surface *) {},
            keyboardKey,
            keyboardModifiers,
            [](void *, wl_keyboard *, int32_t, int32_t) {},
        };
        wl_keyboard_add_listener(client.keyboard, &listener, &client);
    }

    void Lock::keyboardKeymap(
        void *data,
        wl_keyboard *,
        uint32_t format,
        int32_t fd,
        uint32_t size) {
        auto &client = *static_cast<Lock *>(data);
        xkb_state_unref(client.keyState);
        client.keyState = nullptr;
        if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && size > 1) {
            void *mapping = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
            if (mapping != MAP_FAILED) {
                auto *keymap = xkb_keymap_new_from_buffer(
                    client.xkbContext,
                    static_cast<const char *>(mapping),
                    size - 1,
                    XKB_KEYMAP_FORMAT_TEXT_V1,
                    XKB_KEYMAP_COMPILE_NO_FLAGS);
                if (keymap) {
                    client.keyState = xkb_state_new(keymap);
                    xkb_keymap_unref(keymap);
                }
                munmap(mapping, size);
            }
        }
        close(fd);
    }

    void Lock::keyboardModifiers(
        void *data,
        wl_keyboard *,
        uint32_t,
        uint32_t depressed,
        uint32_t latched,
        uint32_t locked,
        uint32_t group) {
        auto &client = *static_cast<Lock *>(data);
        if (client.keyState) {
            xkb_state_update_mask(client.keyState, depressed, latched, locked, 0, 0, group);
        }
    }

    void Lock::keyboardKey(
        void *data,
        wl_keyboard *,
        uint32_t,
        uint32_t,
        uint32_t key,
        uint32_t state) {
        auto &client = *static_cast<Lock *>(data);
        if (state == WL_KEYBOARD_KEY_STATE_PRESSED && client.keyState && client.locked && !client.authenticating) {
            client.handleKey(key + 8);
        }
    }

    void Lock::handleKey(xkb_keycode_t key) {
        const auto symbol = xkb_state_key_get_one_sym(keyState, key);
        switch (symbol) {
        case XKB_KEY_Return:
        case XKB_KEY_KP_Enter:
            if (passwordSize) {
                authenticating = authentication.start({password.data(), passwordSize});
                denied = !authenticating;
                clearPassword();
            }
            break;
        case XKB_KEY_Escape:
            denied = false;
            clearPassword();
            break;
        case XKB_KEY_BackSpace:
            if (compose && xkb_compose_state_get_status(compose) == XKB_COMPOSE_COMPOSING) {
                xkb_compose_state_reset(compose);
                break;
            }
            if (passwordSize) {
                do {
                    --passwordSize;
                } while (passwordSize && (static_cast<unsigned char>(password[passwordSize]) & 0xC0) == 0x80);
                explicit_bzero(password.data() + passwordSize, password.size() - passwordSize);
            }
            break;
        default:
            appendKey(key, symbol);
            break;
        }
        dirty = true;
    }

    void Lock::appendKey(
        xkb_keycode_t key,
        xkb_keysym_t symbol) {
        std::array<char, 64> text{};
        int count = 0;
        if (compose && xkb_compose_state_feed(compose, symbol) == XKB_COMPOSE_FEED_ACCEPTED) {
            switch (xkb_compose_state_get_status(compose)) {
            case XKB_COMPOSE_COMPOSING:
                return;
            case XKB_COMPOSE_CANCELLED:
                xkb_compose_state_reset(compose);
                return;
            case XKB_COMPOSE_COMPOSED:
                count = xkb_compose_state_get_utf8(compose, text.data(), text.size());
                xkb_compose_state_reset(compose);
                break;
            case XKB_COMPOSE_NOTHING:
                break;
            }
        }
        if (!count) {
            count = xkb_state_key_get_utf8(keyState, key, text.data(), text.size());
        }
        if (count > 0 && static_cast<std::size_t>(count) < text.size() && static_cast<unsigned char>(text[0]) >= 0x20 &&
            text[0] != 0x7f && passwordSize + static_cast<std::size_t>(count) < password.size()) {
            std::memcpy(password.data() + passwordSize, text.data(), static_cast<std::size_t>(count));
            passwordSize += static_cast<std::size_t>(count);
            denied = false;
        }
        explicit_bzero(text.data(), text.size());
    }

    bool Lock::render(LockOutput &output) const {
        if (!output.width || !output.height || output.width > 65535 || output.height > 65535) {
            Log::warning(
                "Unsupported lock surface size on output ",
                output.name,
                ": ",
                output.width,
                "×",
                output.height);
            return false;
        }
        const WindowSize size{static_cast<int>(output.width), static_cast<int>(output.height)};
        const auto aspect = static_cast<float>(size.width) / static_cast<float>(size.height);
        if (output.configurePending) {
            ext_session_lock_surface_v1_ack_configure(output.role, output.serial);
            output.configurePending = false;
        }
        try {
            if (!output.window) {
                NativeWindowConfiguration configuration{
                    .size = size,
                    .system = WindowSystem::wayland,
                    .externalSurface = WindowHandles{WindowSystem::wayland, display, output.surface},
                };
                if (const auto &background = appearance.getDesktopBackground()) {
                    configuration.rendererConfiguration
                        .clearColor = {background->r, background->g, background->b, 1.0f};
                }
                output.window = std::make_unique<NativeWindow>(configuration);
                output.window->setUiDefaultStyle(appearance.createStyle());
                output.window->setUiDefaultFontScale(appearance.getFontScale());
                if (const auto threshold = appearance.getFontSdfThreshold()) {
                    output.window->setUiDefaultFontSdfThreshold(*threshold);
                }
                output.window->setUiDefaultFontSdfEdgeWidth(appearance.getFontSdfEdgeWidth());
                output.panel = std::make_shared<LockScreenWindow>(appearance, french, aspect);
                output.window->addUiWindow(output.panel);
                output.window->activateUiWindow(output.panel);
                output.panel->update(passwordSize != 0, authenticating, denied);
            } else {
                const auto current = output.window->getClientSize();
                if (current.width != size.width || current.height != size.height) {
                    output.window->dispatchUiEvent({
                        .type = NativeWindowEvent::Type::resized,
                        .width = size.width,
                        .height = size.height,
                    });
                    output.panel->setOutputAspect(aspect);
                }
                if (dirty) {
                    output.panel->update(passwordSize != 0, authenticating, denied);
                }
            }
            output.window->renderUi();
            return true;
        } catch (const std::exception &error) {
            Log::warning("Could not render the lock screen on output ", output.name, ": ", error.what());
            return false;
        }
    }

    bool Lock::dispatch() {
        if (wl_display_prepare_read(display) != 0) {
            return wl_display_dispatch_pending(display) >= 0;
        }
        const int flushed = wl_display_flush(display);
        if (flushed < 0 && errno != EAGAIN) {
            wl_display_cancel_read(display);
            return false;
        }
        pollfd descriptors[] = {
            {wl_display_get_fd(display), static_cast<short>(flushed < 0 ? POLLIN | POLLOUT : POLLIN), 0},
            {authentication.descriptor(), POLLIN, 0},
        };
        int ready;
        do {
            ready = poll(descriptors, 2, 0);
        } while (ready < 0 && errno == EINTR);
        if (ready > 0 && (descriptors[0].revents & POLLIN)) {
            if (wl_display_read_events(display) < 0 || wl_display_dispatch_pending(display) < 0) {
                return false;
            }
        } else {
            wl_display_cancel_read(display);
            if (ready < 0 || (descriptors[0].revents & (POLLERR | POLLHUP | POLLNVAL))) {
                return false;
            }
        }
        if (descriptors[1].revents & POLLIN) {
            authenticating = false;
            denied = !authentication.finish();
            if (!denied && locked && !failed) {
                ext_session_lock_v1_unlock_and_destroy(lock);
                lock = nullptr;
                locked = false;
                for (auto &output : outputs) {
                    closeSurface(output);
                }
            }
            dirty = true;
        }
        return true;
    }

    void Lock::start() {
        if (lock || failed) {
            return;
        }
        denied = false;
        dirty = true;
        lock = ext_session_lock_manager_v1_lock(manager);
        if (!lock) {
            Log::warning("Could not create the Wayland session lock");
            failed = true;
            return;
        }
        static constexpr ext_session_lock_v1_listener lockListener{
            [](void *data, ext_session_lock_v1 *) { static_cast<Lock *>(data)->locked = true; },
            [](void *data, ext_session_lock_v1 *) {
                Log::warning("The compositor ended the Wayland session lock");
                static_cast<Lock *>(data)->failed = true;
            },
        };
        ext_session_lock_v1_add_listener(lock, &lockListener, this);
        for (auto &output : outputs) {
            addSurface(output);
        }
    }

    Lock::Lock(const theme::Theme &appearance) : appearance{appearance} {}

    Lock::~Lock() {
        clearPassword();
        removeKeyboard();
        for (auto &output : outputs) {
            closeOutput(output);
        }
        if (lock) {
            if (locked) {
                wl_proxy_destroy(reinterpret_cast<wl_proxy *>(lock));
            } else {
                ext_session_lock_v1_destroy(lock);
            }
        }
        if (actions) {
            etabli_session_actions_v1_destroy(actions);
        }
        if (manager) {
            ext_session_lock_manager_v1_destroy(manager);
        }
        if (seat) {
            wl_seat_destroy(seat);
        }
        if (compositor) {
            wl_compositor_destroy(compositor);
        }
        if (registry) {
            wl_registry_destroy(registry);
        }
        if (display) {
            wl_display_disconnect(display);
        }
        xkb_compose_state_unref(compose);
        xkb_context_unref(xkbContext);
    }

    bool Lock::connect() {
        if (authentication.descriptor() < 0) {
            Log::warning("Could not initialize lock authentication for the current user");
            return false;
        }
        if (prctl(PR_SET_DUMPABLE, 0, 0, 0, 0) < 0) {
            Log::warning("Could not protect lock authentication from process dumps: ", std::strerror(errno));
            return false;
        }
        display = wl_display_connect(nullptr);
        xkbContext = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
        if (!display || !xkbContext) {
            Log::warning("Could not initialize the lock client's Wayland connection or keyboard");
            return false;
        }
        const auto localeFor = [](const char *category) {
            for (const auto *name : {"LC_ALL", category, "LANG"}) {
                if (const auto *value = std::getenv(name); value && *value) {
                    return value;
                }
            }
            return "C";
        };
        french = std::string_view{localeFor("LC_MESSAGES")}.starts_with("fr");
        auto *table = xkb_compose_table_new_from_locale(
            xkbContext,
            localeFor("LC_CTYPE"),
            XKB_COMPOSE_COMPILE_NO_FLAGS);
        if (table) {
            compose = xkb_compose_state_new(table, XKB_COMPOSE_STATE_NO_FLAGS);
            xkb_compose_table_unref(table);
        }
        registry = wl_display_get_registry(display);
        if (!registry) {
            return false;
        }
        static constexpr wl_registry_listener registryListener{registryGlobal, registryRemoved};
        return wl_registry_add_listener(registry, &registryListener, this) == 0;
    }

    bool Lock::process() {
        if (!failed && !dispatch()) {
            Log::warning("Could not dispatch the lock client's Wayland events: ", wl_display_get_error(display));
            failed = true;
        }
        if (failed) {
            if (authenticating) {
                pollfd completion{authentication.descriptor(), POLLIN, 0};
                if (poll(&completion, 1, 0) > 0) {
                    authentication.finish();
                    authenticating = false;
                }
            }
            return authenticating;
        }
        if (!registered && actions && manager && compositor) {
            etabli_session_actions_v1_register_locker(actions);
            registered = true;
        }
        if (lock) {
            for (auto &output : outputs) {
                if (output.width && output.height && !render(output)) {
                    etabli_session_actions_v1_lock_render_failed(actions);
                    wl_display_flush(display);
                    failed = true;
                    return authenticating;
                }
            }
            dirty = false;
        }
        return true;
    }
}
