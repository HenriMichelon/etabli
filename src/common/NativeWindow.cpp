module etabli.ui.core;

import std;
import etabli.window_backend;
#ifdef _WIN32
import etabli.platform.win32;
#else
import etabli.platform.wayland;
import etabli.platform.x11;
#endif

namespace etabli {
    NativeWindow::NativeWindow(
        const std::string &title,
        int width,
        int height,
        WindowSystem system) {
        if (width <= 0 || height <= 0 || width > 65535 || height > 65535 || title.find('\0') != std::string::npos) {
            throw std::invalid_argument("Invalid native window size or title");
        }
        clientSize = {width, height};

#ifdef _WIN32
        if (system == WindowSystem::automatic || system == WindowSystem::win32) {
            backend = std::make_unique<Win32Window>(title, width, height);
            return;
        }
#else
        if (system == WindowSystem::automatic) {
            if (std::getenv("WAYLAND_DISPLAY") || std::getenv("WAYLAND_SOCKET")) {
                try {
                    backend = std::make_unique<WaylandWindow>(title, width, height);
                    return;
                } catch (const std::runtime_error &) {
                    if (!std::getenv("DISPLAY")) {
                        throw;
                    }
                }
            }
            system = WindowSystem::x11;
        }
        if (system == WindowSystem::wayland) {
            backend = std::make_unique<WaylandWindow>(title, width, height);
            return;
        }
        if (system == WindowSystem::x11) {
            backend = std::make_unique<X11Window>(title, width, height);
            return;
        }
#endif
        throw std::invalid_argument("Window system is unavailable on this platform");
    }

    NativeWindow::~NativeWindow() {
        try {
            close();
        } catch (...) {
            // Closing still releases the native handles and UI resources.
        }
    }

    std::optional<NativeWindowEvent> NativeWindow::pollEvent() {
        return backend ? backend->nextEvent(false) : std::nullopt;
    }

    NativeWindowEvent NativeWindow::waitEvent() {
        return backend ? backend->nextEvent(true).value() : NativeWindowEvent{NativeWindowEvent::Type::closeRequested};
    }

    WindowHandles NativeWindow::handles() const {
        return backend ? backend->handles() : WindowHandles{WindowSystem::automatic};
    }

    void NativeWindow::close() {
        if (closing || !backend) {
            return;
        }
        closing = true;
        handleUiEvent = nullptr;
        std::exception_ptr error;
        try {
            detachUi();
        } catch (...) {
            error = std::current_exception();
        }
        uiState.reset();
        backend.reset();
        closing = false;
        if (error) {
            std::rethrow_exception(error);
        }
    }

    void NativeWindow::setMouseCursor(MouseCursor cursor) {
        if (backend) {
            backend->setMouseCursor(cursor);
        }
    }

    bool NativeWindow::dispatchUiEvent(const NativeWindowEvent &event) {
        using Type = NativeWindowEvent::Type;
        switch (event.type) {
        case Type::resized:
            clientSize = {event.width, event.height};
            break;
        case Type::keyPressed:
        case Type::keyReleased:
            inputModifiers = event.key.modifiers;
            break;
        case Type::mouseMoved:
        case Type::mouseButtonPressed:
        case Type::mouseButtonReleased:
        case Type::mouseScrolled:
            inputModifiers = event.mouse.modifiers;
            break;
        case Type::textInput:
        case Type::closeRequested:
            break;
        }
        return handleUiEvent && handleUiEvent(*this, event);
    }
}
