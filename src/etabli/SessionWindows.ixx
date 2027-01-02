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

export module etabli.app.session_windows;

import std;
import etabli.app.theme;
import etabli.app.workbench_window;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.window_backend;
import etabli.window_event;
import etabli.window_handles;

export namespace etabli {
    struct SessionWindowHost {
        WindowStateKey key;
        std::shared_ptr<ui::FloatingWindow> content;
        std::unique_ptr<NativeWindow> window;
        WindowSize normalSize;
    };

    class SessionWindows {
    public:
        SessionWindows(
            NativeWindow &desktop,
            const NativeWindowConfiguration &configuration,
            const theme::Theme &appearance,
            const WindowStateStore &states)
            : desktop{desktop},
              configuration{configuration},
              appearance{appearance},
              states{states} {}

        void attach(
            const std::shared_ptr<ui::FloatingWindow> &content,
            const WindowStateKey &identity,
            std::optional<WindowSize> parentClientSize = std::nullopt,
            std::optional<WindowState> locationGeometry = std::nullopt,
            const std::shared_ptr<ui::FloatingWindow> &source = {}) {
            content->subscribe(
                ui::UIEvent::OnGotFocus,
                content->id,
                [this, weak = std::weak_ptr{content}](const auto &) {
                    if (const auto focused = weak.lock(); focused && focused->hasWindowFocus()) {
                        activate(focused, &focused->getNativeWindow());
                    }
                });
            if (source && source->isAttached() && !source->isClosing() && replace(content, identity, source)) {
                return;
            }
            if (configuration.role != NativeWindowRole::DESKTOP || desktop.handles().system != WindowSystem::wayland) {
                desktop.addUiWindow(content);
                return;
            }

            WindowStateKey key{"wayland_" + identity.kind, identity.key};
            const auto saved = locationGeometry ? locationGeometry : states.load(key);
            const auto desktopSize = desktop.getClientSize();
            const auto &rect = saved ? saved->rect : content->getRect();
            const auto width = parentClientSize ? static_cast<float>(parentClientSize->width)
                               : saved          ? rect.width
                                                : rect.width * desktopSize.width / VECTOR_2D_SCREEN_SIZE;
            const auto height = parentClientSize ? static_cast<float>(parentClientSize->height)
                                : saved          ? rect.height
                                                 : rect.height * desktopSize.height / VECTOR_2D_SCREEN_SIZE;
            auto config = configuration;
            config.title = content->getTitle();
            config.role = NativeWindowRole::TOPLEVEL;
            config.rendererConfiguration.canvasUnitsPerPixel = VECTOR_2D_SCREEN_SIZE / std::max(1, desktopSize.height);
            config.resizable = content->isResizable();
            config.mode = config.resizable && !parentClientSize && saved &&
                                  (saved->selection == "maximized" || saved->selection == "maximized_positioned")
                              ? NativeWindowMode::MAXIMIZED
                              : NativeWindowMode::NORMAL;
            config.trackPosition = true;
            config.initialPosition.reset();
            if (saved && (saved->selection == "positioned" || saved->selection == "maximized_positioned")) {
                config.initialPosition = WindowPosition{
                    static_cast<int>(std::clamp(rect.x, -100000000.0f, 100000000.0f)),
                    static_cast<int>(std::clamp(rect.y, -100000000.0f, 100000000.0f)),
                };
            }
            config.size = {
                static_cast<int>(std::clamp(width, 1.0f, 65535.0f)),
                static_cast<int>(std::clamp(height, 1.0f, 65535.0f)),
            };

            auto native = std::make_unique<NativeWindow>(config);
            native->setMouseCursorOverride(mouseCursorOverride);
            native->setUiDefaultStyle(appearance.createStyle());
            native->setUiDefaultFontScale(appearance.getFontScale());
            if (const auto threshold = appearance.getFontSdfThreshold()) {
                native->setUiDefaultFontSdfThreshold(*threshold);
            }
            native->setUiDefaultFontSdfEdgeWidth(appearance.getFontSdfEdgeWidth());
            attachNative(*native, content);
            hosts.push_back({std::move(key), content, std::move(native), config.size});
        }

        void activate(
            const std::shared_ptr<ui::Window> &content,
            NativeWindow *source = nullptr) {
            if (content->isAttached() && !content->isClosing()) {
                auto &native = content->getNativeWindow();
                native.activateUiWindow(content);
                if (&native != &desktop && &native != source) {
                    native.activateFrom(source ? *source : desktop);
                }
                lastActive = content;
            }
        }

        std::shared_ptr<ui::Window> getFocused() const {
            if (const auto active = lastActive.lock(); active && active->isAttached() && !active->isClosing()) {
                if (&active->getNativeWindow() != &desktop) {
                    return active;
                }
            }
            return desktop.getUiFocusedWindow();
        }

        NativeWindow *find(unique_id id) const {
            const auto host = std::ranges::find_if(hosts, [id](const SessionWindowHost &entry) {
                return entry.window->id == id;
            });
            return host == hosts.end() ? nullptr : host->window.get();
        }

        void appendWindows(std::vector<NativeWindow *> &windows) {
            for (auto host = hosts.begin(); host != hosts.end();) {
                if (host->content->isClosing() || !host->content->isAttached()) {
                    saveGeometry(*host);
                    host = hosts.erase(host);
                    continue;
                }
                rememberNormalSize(*host);
                windows.push_back(host->window.get());
                ++host;
            }
        }

        void saveGeometry() const {
            for (const auto &host : hosts) {
                saveGeometry(host);
            }
        }

        void setMouseCursorOverride(std::optional<MouseCursor> cursor) {
            mouseCursorOverride = cursor;
            desktop.setMouseCursorOverride(cursor);
            for (const auto &host : hosts) {
                host.window->setMouseCursorOverride(cursor);
            }
        }

    private:
        NativeWindow &desktop;
        const NativeWindowConfiguration configuration;
        const theme::Theme &appearance;
        const WindowStateStore &states;
        std::vector<SessionWindowHost> hosts;
        std::weak_ptr<ui::Window> lastActive;
        std::optional<MouseCursor> mouseCursorOverride;

        bool replace(
            const std::shared_ptr<ui::FloatingWindow> &content,
            const WindowStateKey &identity,
            const std::shared_ptr<ui::FloatingWindow> &source) {
            auto &native = source->getNativeWindow();
            if (&native == &desktop) {
                content->setRect(source->getRect());
                desktop.addUiWindow(content);
                source->requestClose();
                return true;
            }

            const auto host = std::ranges::find(hosts, source, &SessionWindowHost::content);
            if (host == hosts.end()) {
                return false;
            }

            rememberNormalSize(*host);
            saveGeometry(*host);
            attachNative(native, content);
            native.setTitle(content->getTitle());
            host->key = {"wayland_" + identity.kind, identity.key};
            host->content = content;
            source->requestClose();
            return true;
        }

        void attachNative(
            NativeWindow &native,
            const std::shared_ptr<ui::FloatingWindow> &content) {
            content->useNativeFrame();
            if (const auto workbench = std::dynamic_pointer_cast<WorkbenchWindow>(content)) {
                workbench->setReferencePixelWidth(VECTOR_2D_SCREEN_SIZE / std::max(1, desktop.getClientSize().width));
            }
            native.fitUiWindowToCanvas(content);
            native.addUiWindow(content);
            native.setCloseRequestHandler([weak = std::weak_ptr{content}] {
                if (const auto window = weak.lock(); window && !window->isClosing()) {
                    window->requestClose();
                }
            });
        }

        static void rememberNormalSize(SessionWindowHost &host) {
            if (!host.window->isMaximized()) {
                host.normalSize = host.window->getClientSize();
            }
        }

        void saveGeometry(const SessionWindowHost &host) const {
            const auto maximized = host.window->isMaximized();
            const auto size = maximized ? host.normalSize : host.window->getClientSize();
            const auto position = host.window->getNormalPosition();
            const auto origin = position.value_or(WindowPosition{});
            states.save(
                host.key,
                {.rect =
                     {static_cast<float>(origin.x),
                      static_cast<float>(origin.y),
                      static_cast<float>(size.width),
                      static_cast<float>(size.height)},
                 .selection = position ? (maximized ? "maximized_positioned" : "positioned")
                                       : (maximized ? "maximized" : "")});
        }
    };
}
