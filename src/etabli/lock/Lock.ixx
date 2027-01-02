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
#include <wayland-client.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon.h>

export module etabli.lock;

import std;
import etabli.app.theme;
import etabli.lock.authentication;
import etabli.lock.screen_window;
import etabli.native_window;

export namespace etabli {
    struct LockOutput {
        std::uint32_t name = 0;
        wl_output *output = nullptr;
        wl_surface *surface = nullptr;
        ext_session_lock_surface_v1 *role = nullptr;
        std::uint32_t serial = 0;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        bool configurePending = false;
        std::unique_ptr<NativeWindow> window;
        std::shared_ptr<LockScreenWindow> panel;
    };

    class Lock {
    private:
        const theme::Theme &appearance;
        Authentication authentication;
        wl_display *display = nullptr;
        wl_registry *registry = nullptr;
        etabli_session_actions_v1 *actions = nullptr;
        wl_compositor *compositor = nullptr;
        wl_seat *seat = nullptr;
        wl_keyboard *keyboard = nullptr;
        std::uint32_t seatName = 0;
        ext_session_lock_manager_v1 *manager = nullptr;
        ext_session_lock_v1 *lock = nullptr;
        xkb_context *xkbContext = nullptr;
        xkb_state *keyState = nullptr;
        xkb_compose_state *compose = nullptr;
        std::list<LockOutput> outputs;
        std::array<char, 512> password{};
        std::size_t passwordSize = 0;
        bool locked = false;
        bool registered = false;
        bool failed = false;
        bool authenticating = false;
        bool denied = false;
        bool dirty = true;
        bool french = false;

        void clearPassword();

        static void closeSurface(LockOutput &output);

        static void closeOutput(LockOutput &output);

        void addSurface(LockOutput &output);

        static void registryGlobal(
            void *data,
            wl_registry *registry,
            uint32_t name,
            const char *interfaceName,
            uint32_t version);

        static void registryRemoved(
            void *data,
            wl_registry *,
            uint32_t name);

        void removeKeyboard();

        static void seatCapabilities(
            void *data,
            wl_seat *seat,
            uint32_t capabilities);

        static void keyboardKeymap(
            void *data,
            wl_keyboard *,
            uint32_t format,
            int32_t fd,
            uint32_t size);

        static void keyboardModifiers(
            void *data,
            wl_keyboard *,
            uint32_t,
            uint32_t depressed,
            uint32_t latched,
            uint32_t locked,
            uint32_t group);

        static void keyboardKey(
            void *data,
            wl_keyboard *,
            uint32_t,
            uint32_t,
            uint32_t key,
            uint32_t state);

        void handleKey(xkb_keycode_t key);

        void appendKey(
            xkb_keycode_t key,
            xkb_keysym_t symbol);

        bool render(LockOutput &output) const;

        bool dispatch();

        void start();

    public:
        Lock(const theme::Theme &appearance);

        ~Lock();

        bool connect();

        bool process();
    };
}
