module etabli.ui.core;

import std;
import etabli.context;
import etabli.window_backend;
#ifdef _WIN32
import etabli.platform.win32;
#endif
#ifdef USE_WAYLAND
import etabli.platform.wayland;
#endif
#ifdef USE_X11
import etabli.platform.x11;
#endif

namespace etabli {
    NativeWindow::NativeWindow(const NativeWindowConfiguration &configuration) {
        const auto [width, height] = configuration.size;
        if (width <= 0 || height <= 0 || width > 65535 || height > 65535 ||
            configuration.title.find('\0') != std::string::npos) {
            throw std::invalid_argument("Invalid native window size or title");
        }
        clientSize = configuration.size;
        openBackend(configuration);
        if (configuration.withUi) {
            configureUi(configuration);
        }
    }

    NativeWindow::NativeWindow(
        const std::string &title,
        int width,
        int height,
        WindowSystem system,
        bool withUi)
        : NativeWindow(
              NativeWindowConfiguration{
                  .title = title,
                  .size =
                      {width,
                       height},
                  .system = system,
                  .withUi = withUi}) {}

    void NativeWindow::openBackend(const NativeWindowConfiguration &configuration) {
        const auto &title = configuration.title;
        const auto [width, height] = configuration.size;
        const auto system = configuration.system;
        const auto maximized = configuration.mode == NativeWindowMode::MAXIMIZED;
#ifdef _WIN32
        if (system == WindowSystem::automatic || system == WindowSystem::win32) {
            backend = std::make_unique<Win32Window>(title, width, height, maximized);
            return;
        }
#else
#ifdef USE_WAYLAND
        if (system == WindowSystem::wayland) {
            backend = std::make_unique<WaylandWindow>(title, width, height, configuration.withUi, maximized);
            return;
        }
        if (system == WindowSystem::automatic) {
#ifdef USE_X11
            if (std::getenv("WAYLAND_DISPLAY") || std::getenv("WAYLAND_SOCKET")) {
                try {
                    backend = std::make_unique<WaylandWindow>(title, width, height, configuration.withUi, maximized);
                    return;
                } catch (const std::runtime_error &) {
                    if (!std::getenv("DISPLAY")) {
                        throw;
                    }
                }
            }
#else
            backend = std::make_unique<WaylandWindow>(title, width, height, configuration.withUi, maximized);
            return;
#endif
        }
#endif
#ifdef USE_X11
        if (system == WindowSystem::automatic || system == WindowSystem::x11) {
            backend = std::make_unique<X11Window>(title, width, height, maximized);
            return;
        }
#endif
#endif
        (void)system;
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

    void NativeWindow::setClipboardText(std::string text) {
        ctx().clipboardText = std::move(text);
        if (backend) {
            backend->setClipboardText(ctx().clipboardText);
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
        return uiState && processUiEvent(event);
    }
}
