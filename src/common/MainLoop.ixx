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

export module etabli.main_loop;

export import etabli.event_manager;
export import etabli.signal_manager;
export import etabli.window_event;
import std;
import etabli.context;
import etabli.native_window;

export namespace etabli {
    class MainLoop {
    public:
        inline static const Signal<NativeWindow *> BEFORE_WINDOW_CLOSE;
        inline static const Signal<> QUIT;
        inline static const Signal<> PROCESS;

        EventManager &events = ctx().events;
        SignalManager &signals = ctx().signals;

        int run(
            NativeWindow &window,
            const std::function<bool()> &isInterrupted = {});
        int run(
            std::span<NativeWindow *const> windows,
            const std::function<bool()> &isInterrupted = {});
        int run(
            const std::function<std::vector<NativeWindow *>()> &getWindows,
            const std::function<bool()> &isInterrupted = {});
        void requestQuit() { quitRequested = true; }

    private:
        bool quitRequested = false;

        int runWindows(
            std::vector<NativeWindow *> active,
            const std::function<std::vector<NativeWindow *>()> &getWindows,
            const std::function<bool()> &isInterrupted);

        bool dispatch(
            NativeWindow &window,
            const NativeWindowEvent &event);
    };
}
