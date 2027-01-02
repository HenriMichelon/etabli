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

module etabli.main_loop;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.native_window;
import etabli.signal_manager;
import etabli.window_backend;
import etabli.window_event;

namespace etabli {
    int MainLoop::run(
        NativeWindow &window,
        const std::function<bool()> &isInterrupted) {
        const std::array windows{&window};
        return run(windows, isInterrupted);
    }

    int MainLoop::run(
        std::span<NativeWindow *const> windows,
        const std::function<bool()> &isInterrupted) {
        std::vector<NativeWindow *> active;
        for (auto *window : windows) {
            if (!window || std::ranges::find(active, window) != active.end()) {
                throw std::invalid_argument("MainLoop requires distinct native windows");
            }
            if (window->isOpen()) {
                active.push_back(window);
            }
        }
        return runWindows(std::move(active), {}, isInterrupted);
    }

    int MainLoop::run(
        const std::function<std::vector<NativeWindow *>()> &getWindows,
        const std::function<bool()> &isInterrupted) {
        return runWindows({}, getWindows, isInterrupted);
    }

    int MainLoop::runWindows(
        std::vector<NativeWindow *> active,
        const std::function<std::vector<NativeWindow *>()> &getWindows,
        const std::function<bool()> &isInterrupted) {
        while (!quitRequested && !(isInterrupted && isInterrupted())) {
            if (getWindows) {
                active = getWindows();
            }
            if (active.empty()) {
                break;
            }
            bool receivedEvent = false;
            for (auto current = active.begin(); current != active.end() && !quitRequested;) {
                auto &window = **current;
                if (!window.isOpen()) {
                    current = active.erase(current);
                    continue;
                }
                constexpr int MAX_EVENTS_PER_WINDOW{64};
                std::optional<NativeWindowEvent> mouseMove;
                bool keepWindow = true;
                for (int count = 0; count < MAX_EVENTS_PER_WINDOW && !quitRequested && window.isOpen(); ++count) {
                    const auto event = window.pollEvent();
                    if (!event) {
                        break;
                    }
                    receivedEvent = true;
                    if (event->type == NativeWindowEvent::Type::mouseMoved) {
                        mouseMove = event;
                        continue;
                    }
                    if (mouseMove) {
                        dispatch(window, *mouseMove);
                        mouseMove.reset();
                        if (quitRequested || !window.isOpen()) {
                            break;
                        }
                    }
                    keepWindow = dispatch(window, *event);
                    if (!keepWindow) {
                        break;
                    }
                }
                if (mouseMove && !quitRequested && window.isOpen()) {
                    dispatch(window, *mouseMove);
                }
                if (!keepWindow) {
                    if (window.handleCloseRequest()) {
                        ++current;
                        continue;
                    }
                    signals.fire(BEFORE_WINDOW_CLOSE, &window);
                    window.close();
                    current = active.erase(current);
                    continue;
                }
                ++current;
            }
            signals.fire(PROCESS);
            ctx().process();
            if (!quitRequested) {
                for (auto *window : active) {
                    if (window->isOpen()) {
                        window->renderUi();
                    }
                }
            }
            if (!receivedEvent && !quitRequested && !active.empty()) {
                std::this_thread::sleep_for(std::chrono::milliseconds{5});
            }
        }

        quitRequested = false;
        signals.fire(QUIT);
        return 0;
    }

    bool MainLoop::dispatch(
        NativeWindow &window,
        const NativeWindowEvent &event) {
        using Type = NativeWindowEvent::Type;
        if (event.type == Type::keyPressed) {
            if (event.key.code == KeyCode::escape && window.cancelUiFileDrag()) {
                return true;
            }
            bool handled = false;
            signals.fire(KeyEvent::GLOBAL_SHORTCUT, {window.id, event.key, handled});
            if (handled) {
                return true;
            }
        }
        const auto consumed = window.dispatchUiEvent(event);
        if (event.type == Type::keyReleased) {
            events.pushFrom(window.id, KeyEvent::KEY_RELEASED, event.key);
            return true;
        }
        if (consumed && event.type != Type::closeRequested) {
            return true;
        }
        switch (event.type) {
        case Type::closeRequested:
            events.pushFrom(window.id, WindowEvent::CLOSE_REQUESTED);
            return false;
        case Type::storageChanged:
            events.pushFrom(window.id, WindowEvent::STORAGE_CHANGED);
            break;
        case Type::resized:
            events.pushFrom(window.id, WindowEvent::RESIZED, {event.width, event.height});
            break;
        case Type::keyPressed:
            events.pushFrom(window.id, KeyEvent::KEY_PRESSED, event.key);
            break;
        case Type::keyReleased:
        case Type::fileDragMotion:
        case Type::fileDragDrop:
        case Type::fileDragCancelled:
            break;
        case Type::textInput:
            events.pushFrom(window.id, KeyEvent::TEXT_INPUT, event.text);
            break;
        case Type::mouseMoved:
            events.pushFrom(window.id, MouseEvent::MOUSE_MOVED, event.mouse);
            break;
        case Type::mouseButtonPressed:
            events.pushFrom(window.id, MouseEvent::MOUSE_BUTTON_PRESSED, event.mouse);
            break;
        case Type::mouseButtonReleased:
            events.pushFrom(window.id, MouseEvent::MOUSE_BUTTON_RELEASED, event.mouse);
            break;
        case Type::mouseScrolled:
            events.pushFrom(window.id, MouseEvent::MOUSE_SCROLLED, event.mouse);
            break;
        }
        return true;
    }
}
