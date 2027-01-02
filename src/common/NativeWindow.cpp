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
#if defined(_WIN32) || defined(USE_X11)
#include <png.h>
#endif

module etabli.ui.core;

import std;
import etabli.geometry_2d;
import etabli.context;
import etabli.deferred_actions;
import etabli.window_backend;
import etabli.window_event;
import etabli.window_handles;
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
#if defined(_WIN32) || defined(USE_X11)
    namespace {
        struct WindowIcon {
            WindowSize size{};
            std::vector<std::uint32_t> pixels;
        };

        WindowIcon loadWindowIcon(const std::filesystem::path &path) {
            if (path.empty()) {
                return {};
            }

            std::ifstream file{path, std::ios::binary};
            if (!file) {
                return {};
            }

            const std::vector<char> bytes{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
            png_image image{};
            image.version = PNG_IMAGE_VERSION;
            const std::unique_ptr<png_image, decltype(&png_image_free)> cleanup{&image, png_image_free};
            if (!png_image_begin_read_from_memory(&image, bytes.data(), bytes.size()) || image.width == 0 ||
                image.height == 0 || image.width > 256 || image.height > 256) {
                return {};
            }

            image.format = PNG_FORMAT_RGBA;
            std::vector<std::uint8_t> rgba(PNG_IMAGE_SIZE(image));
            if (!png_image_finish_read(&image, nullptr, rgba.data(), 0, nullptr)) {
                return {};
            }

            WindowIcon icon{{static_cast<int>(image.width), static_cast<int>(image.height)}, {}};
            icon.pixels.resize(rgba.size() / 4);
            for (std::size_t index = 0; index < icon.pixels.size(); ++index) {
                const auto *pixel = rgba.data() + index * 4;
                icon.pixels[index] = (std::uint32_t{pixel[3]} << 24) | (std::uint32_t{pixel[0]} << 16) |
                                     (std::uint32_t{pixel[1]} << 8) | pixel[2];
            }
            return icon;
        }
    }
#endif

    SessionLockResult NativeWindow::requestSessionLock() {
#ifdef USE_WAYLAND
        return WaylandWindow::requestSessionLock();
#else
        return SessionLockResult::COMPOSITOR_UNAVAILABLE;
#endif
    }

    void NativeWindow::setScreenshotShortcut(
        [[maybe_unused]] std::size_t slot,
        [[maybe_unused]] unsigned code,
        [[maybe_unused]] char32_t symbol,
        [[maybe_unused]] unsigned modifiers) {
#ifdef USE_WAYLAND
        if (auto *wayland = dynamic_cast<WaylandWindow *>(backend.get())) {
            wayland->setScreenshotShortcut(slot, code, symbol, modifiers);
        }
#endif
    }

    bool NativeWindow::takeScreenshotShortcut() {
#ifdef USE_WAYLAND
        if (auto *wayland = dynamic_cast<WaylandWindow *>(backend.get())) {
            return wayland->takeScreenshotShortcut();
        }
#endif
        return false;
    }

    std::optional<std::string> NativeWindow::getScreenshotWindows() {
#ifdef USE_WAYLAND
        if (auto *wayland = dynamic_cast<WaylandWindow *>(backend.get())) {
            return wayland->getScreenshotWindows();
        }
#endif
        return {};
    }

    NativeWindow::NativeWindow(const NativeWindowConfiguration &configuration)
        : appId{configuration.appId},
          role{configuration.role},
          swapChainConfiguration{configuration.swapChainConfiguration} {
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
        const auto desktop = configuration.role == NativeWindowRole::DESKTOP;
        if (configuration.role != NativeWindowRole::TOPLEVEL && system != WindowSystem::wayland &&
            !(desktop && system == WindowSystem::win32)) {
            throw std::invalid_argument("Unsupported window role for this window system");
        }
        if (const auto &surface = configuration.externalSurface) {
#ifdef USE_WAYLAND
            if (system == WindowSystem::wayland && surface->system == system && surface->connection &&
                surface->window) {
                backend = std::make_unique<WaylandWindow>(*surface, configuration.size);
                return;
            }
#endif
            throw std::invalid_argument("External surfaces require valid Wayland handles");
        }
        const auto maximized = configuration.mode == NativeWindowMode::MAXIMIZED;
        const auto fullscreen = configuration.mode == NativeWindowMode::FULLSCREEN;
#ifdef _WIN32
        if (system == WindowSystem::automatic || system == WindowSystem::win32) {
            const auto icon = loadWindowIcon(configuration.iconPath);
            backend = std::make_unique<Win32Window>(
                title,
                width,
                height,
                maximized,
                icon.size,
                icon.pixels,
                fullscreen,
                desktop,
                configuration.handleAltF4AsKey);
            return;
        }
#else
#ifdef USE_WAYLAND
        if (system == WindowSystem::wayland) {
            auto *popupParent = configuration.popupParent
                                    ? dynamic_cast<WaylandWindow *>(configuration.popupParent->backend.get())
                                    : nullptr;
            backend = std::make_unique<WaylandWindow>(
                title,
                width,
                height,
                configuration.withUi,
                maximized,
                configuration.appId,
                fullscreen,
                configuration.resizable,
                configuration.role,
                popupParent,
                configuration.popupAnchor,
                configuration.paceWaylandFrames,
                configuration.trackPosition,
                configuration.initialPosition);
            return;
        }
        if (system == WindowSystem::automatic) {
#ifdef USE_X11
            if (std::getenv("WAYLAND_DISPLAY") || std::getenv("WAYLAND_SOCKET")) {
                try {
                    backend = std::make_unique<WaylandWindow>(
                        title,
                        width,
                        height,
                        configuration.withUi,
                        maximized,
                        configuration.appId,
                        fullscreen,
                        configuration.resizable);
                    return;
                } catch (const std::runtime_error &) {
                    if (!std::getenv("DISPLAY")) {
                        throw;
                    }
                }
            }
#else
            backend = std::make_unique<WaylandWindow>(
                title,
                width,
                height,
                configuration.withUi,
                maximized,
                configuration.appId,
                fullscreen,
                configuration.resizable);
            return;
#endif
        }
#endif
#ifdef USE_X11
        if (system == WindowSystem::automatic || system == WindowSystem::x11) {
            const auto icon = loadWindowIcon(configuration.iconPath);
            backend = std::make_unique<
                X11Window>(title, width, height, maximized, icon.size, icon.pixels, configuration.appId, fullscreen);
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

    std::uint32_t NativeWindow::getLastInputTimestamp() const { return backend ? backend->getLastInputTimestamp() : 0; }

    WindowHandles NativeWindow::handles() const {
        return backend ? backend->handles() : WindowHandles{WindowSystem::automatic};
    }

    void NativeWindow::close() {
        if (closing || !backend) {
            return;
        }
        closing = true;
        layerPopup.reset();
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

    void NativeWindow::requestClipboardText(std::function<void(std::string)> receive) {
        if (backend) {
            backend->requestClipboardText([receive = std::move(receive)](std::string text) mutable {
                if (!text.empty()) {
                    ctx().defer.push(
                        [receive = std::move(receive), text = std::move(text)]() mutable { receive(std::move(text)); });
                }
            });
        }
    }

    void NativeWindow::setClipboardText(std::string text) {
        if (backend) {
            backend->setClipboardText(text);
        }
    }

    void NativeWindow::setTitle(const std::string &title) {
        if (backend) {
            backend->setTitle(title);
        }
    }

    void NativeWindow::setMouseCursor(MouseCursor cursor) {
        mouseCursor = cursor;
        if (backend && !mouseCursorOverride && !fileDragCursor) {
            backend->setMouseCursor(cursor);
        }
    }

    void NativeWindow::setMouseCursorOverride(std::optional<MouseCursor> cursor) {
        if (mouseCursorOverride == cursor) {
            return;
        }
        mouseCursorOverride = cursor;
        if (backend && !fileDragCursor) {
            backend->setMouseCursor(mouseCursorOverride.value_or(mouseCursor));
        }
    }

    void NativeWindow::setFileDragCursor(std::optional<MouseCursor> cursor) {
        if (fileDragCursor == cursor) {
            return;
        }
        fileDragCursor = cursor;
        if (backend) {
            backend->setMouseCursor(fileDragCursor.value_or(mouseCursorOverride.value_or(mouseCursor)));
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
        case Type::storageChanged:
            return false;
        case Type::fileDragMotion:
        case Type::fileDragDrop:
        case Type::fileDragCancelled:
        case Type::textInput:
        case Type::closeRequested:
            break;
        }
        return uiState && processUiEvent(event);
    }
}
