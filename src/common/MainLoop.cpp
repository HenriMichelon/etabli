module etabli.main_loop;

import std;
import etabli.context;
import etabli.native_window;
import etabli.window_event;

namespace etabli {
    int MainLoop::run(NativeWindow &window) {
        const std::array windows{&window};
        return run(windows);
    }

    int MainLoop::run(std::span<NativeWindow *const> windows) {
        std::vector<NativeWindow *> active;
        for (auto *window : windows) {
            if (!window || std::ranges::find(active, window) != active.end()) {
                throw std::invalid_argument("MainLoop requires distinct native windows");
            }
            if (window->isOpen()) {
                active.push_back(window);
            }
        }

        while (!quitRequested && !active.empty()) {
            bool receivedEvent = false;
            for (auto current = active.begin(); current != active.end() && !quitRequested;) {
                auto &window = **current;
                if (!window.isOpen()) {
                    current = active.erase(current);
                    continue;
                }
                if (const auto event = window.pollEvent()) {
                    receivedEvent = true;
                    if (!dispatch(window, *event)) {
                        window.close();
                        current = active.erase(current);
                        continue;
                    }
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
        if (window.dispatchUiEvent(event) && event.type != Type::closeRequested) {
            return true;
        }
        switch (event.type) {
        case Type::closeRequested:
            events.pushFrom(window.id, WindowEvent::CLOSE_REQUESTED);
            return false;
        case Type::resized:
            events.pushFrom(window.id, WindowEvent::RESIZED, {event.width, event.height});
            break;
        case Type::keyPressed:
            events.pushFrom(window.id, KeyEvent::KEY_PRESSED, event.key);
            break;
        case Type::keyReleased:
            events.pushFrom(window.id, KeyEvent::KEY_RELEASED, event.key);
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
