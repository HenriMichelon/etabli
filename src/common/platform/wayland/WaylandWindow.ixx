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
#include "wlr-layer-shell-client-protocol.h"
#include "xdg-activation-client-protocol.h"
#include "xdg-decoration-client-protocol.h"
#include "xdg-shell-client-protocol.h"
#include <cerrno>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>
#include <wayland-cursor.h>
#include <xkbcommon/xkbcommon.h>

export module etabli.platform.wayland;

import std;
import etabli.web_link;
import etabli.geometry_2d;
import etabli.log;
import etabli.platform.wayland.popup;
import etabli.platform.wayland.toplevels;
import etabli.resources.cursor_images;
import etabli.window_backend;
import etabli.window_event;
import etabli.window_handles;

export namespace etabli {
    class WaylandWindow final : public WindowBackend {
    public:
        static SessionLockResult requestSessionLock() {
            const std::unique_ptr<wl_display, decltype(&wl_display_disconnect)> display{
                wl_display_connect(nullptr),
                wl_display_disconnect};
            if (!display) {
                Log::warning("Could not connect to Wayland to request a session lock");
                return SessionLockResult::CONNECTION_FAILED;
            }
            const std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{
                wl_display_get_registry(display.get()),
                wl_registry_destroy};
            if (!registry) {
                Log::warning("Could not get the Wayland registry to request a session lock");
                return SessionLockResult::CONNECTION_FAILED;
            }
            using Actions = std::unique_ptr<etabli_session_actions_v1, decltype(&etabli_session_actions_v1_destroy)>;
            Actions actions{nullptr, etabli_session_actions_v1_destroy};
            static constexpr wl_registry_listener registryListener{
                [](void *data, wl_registry *source, uint32_t name, const char *interfaceName, uint32_t) {
                    if (std::string_view{interfaceName} == etabli_session_actions_v1_interface.name) {
                        static_cast<Actions *>(data)->reset(
                            static_cast<etabli_session_actions_v1 *>(
                                wl_registry_bind(source, name, &etabli_session_actions_v1_interface, 1)));
                    }
                },
                [](void *, wl_registry *, uint32_t) {},
            };
            wl_registry_add_listener(registry.get(), &registryListener, &actions);
            if (wl_display_roundtrip(display.get()) < 0) {
                Log::warning("Could not read the Wayland registry to request a session lock");
                return SessionLockResult::CONNECTION_FAILED;
            }
            if (!actions) {
                return SessionLockResult::COMPOSITOR_UNAVAILABLE;
            }
            std::optional<std::uint32_t> status;
            static constexpr etabli_session_actions_v1_listener listener{
                [](void *data, etabli_session_actions_v1 *, uint32_t result) {
                    *static_cast<std::optional<std::uint32_t> *>(data) = result;
                },
                [](void *, etabli_session_actions_v1 *) {},
            };
            etabli_session_actions_v1_add_listener(actions.get(), &listener, &status);
            etabli_session_actions_v1_lock(actions.get());
            if (wl_display_roundtrip(display.get()) < 0) {
                Log::warning("Could not send the Wayland session lock request");
                return SessionLockResult::CONNECTION_FAILED;
            }
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{8};
            while (!status) {
                const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(
                    deadline - std::chrono::steady_clock::now());
                if (remaining.count() <= 0) {
                    return SessionLockResult::NO_RESPONSE;
                }
                pollfd descriptor{wl_display_get_fd(display.get()), POLLIN, 0};
                const int ready = poll(&descriptor, 1, static_cast<int>(remaining.count()));
                if (ready < 0 && errno == EINTR) {
                    continue;
                }
                if (ready == 0) {
                    return SessionLockResult::NO_RESPONSE;
                }
                if (ready < 0 || !(descriptor.revents & POLLIN) || wl_display_dispatch(display.get()) < 0) {
                    Log::warning("The Wayland connection failed while waiting for session lock confirmation");
                    return SessionLockResult::CONNECTION_FAILED;
                }
            }
            switch (*status) {
            case ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_LOCKED:
                return SessionLockResult::LOCKED;
            case ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_LOCKER_UNAVAILABLE:
                return SessionLockResult::LOCKER_UNAVAILABLE;
            case ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_SURFACE_UNAVAILABLE:
                return SessionLockResult::SURFACE_UNAVAILABLE;
            case ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_PRESENTATION_TIMEOUT:
                return SessionLockResult::PRESENTATION_TIMEOUT;
            case ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_RENDER_FAILED:
                return SessionLockResult::RENDER_FAILED;
            case ETABLI_SESSION_ACTIONS_V1_LOCK_STATUS_LOCKER_DISCONNECTED:
                return SessionLockResult::LOCKER_DISCONNECTED;
            default:
                return SessionLockResult::REJECTED;
            }
        }

        WaylandWindow(
            WindowHandles handles,
            WindowSize size)
            : display{
                  static_cast<wl_display *>(handles.connection),
                  [](wl_display *) {}},
              screenshotClient{false},
              externalSurface{static_cast<wl_surface *>(handles.window)},
              useVulkan{true},
              trackToplevels{false},
              isPopup{false},
              paceFrames{true},
              width{size.width},
              height{size.height},
              pendingWidth{size.width},
              pendingHeight{size.height},
              configured{true} {}

        WaylandWindow(
            const std::string &title,
            int width,
            int height,
            bool useVulkan,
            bool maximized = false,
            const std::string &appId = {},
            bool fullscreen = false,
            bool resizable = true,
            NativeWindowRole role = NativeWindowRole::TOPLEVEL,
            WaylandWindow *popupParent = nullptr,
            const Rect &popupAnchor = {},
            bool paceFrames = false,
            bool trackPosition = false,
            std::optional<WindowPosition> initialPosition = std::nullopt)
            : display{popupParent ? popupParent->display
                                  : std::shared_ptr<wl_display>{wl_display_connect(nullptr), wl_display_disconnect}},
              screenshotClient{role == NativeWindowRole::DESKTOP || appId == "etabli"},
              useVulkan{useVulkan},
              trackToplevels{role == NativeWindowRole::TOP_BAR},
              isPopup{role == NativeWindowRole::POPUP},
              paceFrames{paceFrames || (popupParent && popupParent->paceFrames)},
              width(width),
              height(height),
              pendingWidth(width),
              pendingHeight(height) {
            if (!display) {
                throw std::runtime_error("Cannot connect to Wayland");
            }
            registry.reset(wl_display_get_registry(display.get()));
            if (!registry) {
                throw std::runtime_error("Cannot get Wayland registry");
            }
            static constexpr wl_registry_listener registryListener{onGlobal, onGlobalRemoved};
            wl_registry_add_listener(registry.get(), &registryListener, this);
            checkDispatch(wl_display_roundtrip(display.get()));
            if (!compositor || !shell || !shm) {
                throw std::runtime_error("Wayland compositor lacks wl_compositor, wl_shm or xdg_wm_base");
            }
            static constexpr xdg_wm_base_listener shellListener{
                [](void *, xdg_wm_base *shell, uint32_t serial) { xdg_wm_base_pong(shell, serial); }};
            xdg_wm_base_add_listener(shell.get(), &shellListener, this);
            surface.reset(wl_compositor_create_surface(compositor.get()));
            if (!surface) {
                throw std::runtime_error("Cannot create Wayland surface");
            }
#ifdef WL_SURFACE_PREFERRED_BUFFER_SCALE_SINCE_VERSION
            static constexpr wl_surface_listener surfaceScaleListener{
                .enter = [](void *, wl_surface *, wl_output *){},
                .leave = [](void *, wl_surface *, wl_output *){},
                .preferred_buffer_scale =
                    [](void *context, wl_surface *, int32_t scale) {
                        auto &self = *static_cast<WaylandWindow *>(context);
                        self.cursorScale = std::clamp(scale, 1, MAX_CURSOR_SIZE);
                        self.setMouseCursor(self.mouseCursor);
                    },
                .preferred_buffer_transform = [](void *, wl_surface *, uint32_t) {}};
            wl_surface_add_listener(surface.get(), &surfaceScaleListener, this);
#endif
            if (role == NativeWindowRole::TOPLEVEL) {
                configureToplevel(title, appId, maximized, fullscreen, resizable);
            } else if (role == NativeWindowRole::POPUP) {
                if (!popupParent) {
                    throw std::invalid_argument("Wayland popup requires a parent bar");
                }
                configurePopup(*popupParent, popupAnchor);
            } else {
                configureLayer(role);
            }
            wl_surface_commit(surface.get());
            while (!configured && !closeRequested) {
                checkDispatch(wl_display_dispatch(display.get()));
            }
            if (trackPosition && configured && !closeRequested && toplevel && decorationActionsManager &&
                wl_proxy_get_version(reinterpret_cast<wl_proxy *>(decorationActionsManager.get())) >=
                    ETABLI_WINDOW_ACTIONS_MANAGER_V1_TRACK_POSITION_SINCE_VERSION) {
                positionProtocol.reset(
                    etabli_window_actions_manager_v1_track_position(decorationActionsManager.get(), surface.get()));
                if (positionProtocol) {
                    static constexpr etabli_window_position_v1_listener listener{
                        .position = [](void *user, etabli_window_position_v1 *, int32_t x, int32_t y) {
                            static_cast<WaylandWindow *>(user)->normalPosition = WindowPosition{x, y};
                        }};
                    etabli_window_position_v1_add_listener(positionProtocol.get(), &listener, this);
                    if (initialPosition) {
                        normalPosition = initialPosition;
                        etabli_window_position_v1_restore(
                            positionProtocol.get(),
                            initialPosition->x,
                            initialPosition->y,
                            width,
                            height);
                    }
                }
            }
        }

        std::optional<WindowPosition> getNormalPosition() const override { return normalPosition; }

        std::optional<NativeWindowEvent> nextEvent(bool wait) override {
            do {
                checkDispatch(wl_display_dispatch_pending(display.get()));
                if (auto event = takeEvent()) {
                    return event;
                }
                readEvents(wait);
                checkDispatch(wl_display_dispatch_pending(display.get()));
                if (events.empty()) {
                    queueKeyboardRepeat();
                    checkDispatch(0);
                }
            } while (wait && events.empty());
            return takeEvent();
        }

        std::optional<std::uint64_t> getSessionToplevelRevision() const override {
            return toplevels ? toplevels->getRevision() : std::nullopt;
        }

        std::vector<SessionToplevel> getSessionToplevels() const override {
            return toplevels ? toplevels->getWindows() : std::vector<SessionToplevel>{};
        }

        void activateSessionToplevel(std::uint64_t id) override {
            if (toplevels) {
                toplevels->activate(id, seat.get());
            }
        }

        void setTitle(const std::string &title) override {
            if (toplevel) {
                xdg_toplevel_set_title(toplevel.get(), title.c_str());
            }
        }

        bool setDecorationActions(
            bool listView,
            WindowDecorationHandler handler) override {
            if (!handler) {
                decorationActions.reset();
                decorationHandler = {};
                return false;
            }
            if (!decorationActionsManager || !toplevel) {
                return false;
            }
            if (!decorationActions) {
                decorationActions.reset(
                    etabli_window_actions_manager_v1_get_actions(decorationActionsManager.get(), surface.get()));
                if (!decorationActions) {
                    return false;
                }
                static constexpr etabli_window_actions_v1_listener listener{.activate = onDecorationAction};
                etabli_window_actions_v1_add_listener(decorationActions.get(), &listener, this);
            }
            decorationHandler = std::move(handler);
            updateDecorationListView(listView);
            return true;
        }

        void updateDecorationListView(bool listView) override {
            if (decorationActions) {
                etabli_window_actions_v1_set_list_view(decorationActions.get(), listView);
            }
        }

        void updateDecorationSummary(const std::string &summary) override {
            if (decorationActions && wl_proxy_get_version(reinterpret_cast<wl_proxy *>(decorationActions.get())) >=
                                         ETABLI_WINDOW_ACTIONS_V1_SET_SUMMARY_SINCE_VERSION) {
                etabli_window_actions_v1_set_summary(decorationActions.get(), summary.c_str());
            }
        }

        void setBarAtBottom(bool bottom) override {
            if (layerSurface && trackToplevels) {
                zwlr_layer_surface_v1_set_anchor(layerSurface.get(), barAnchors(bottom));
                wl_surface_commit(surface.get());
            }
        }

        void resizePopup(WindowSize size) override {
            if (popup && !closeRequested) {
                popup->resize(size);
            }
        }

        bool isFrameReady() const override { return !frameCallback; }

        void requestNextFrame() override {
            if (!paceFrames || frameCallback) {
                return;
            }
            frameCallback.reset(wl_surface_frame(externalSurface ? externalSurface : surface.get()));
            if (!frameCallback) {
                return;
            }
            static constexpr wl_callback_listener listener{.done = [](void *context, wl_callback *, std::uint32_t) {
                static_cast<WaylandWindow *>(context)->frameCallback.reset();
            }};
            wl_callback_add_listener(frameCallback.get(), &listener, this);
        }

        void setScreenshotShortcut(
            std::size_t slot,
            unsigned code,
            char32_t symbol,
            unsigned modifiers) {
            const std::array binding{code, static_cast<unsigned>(symbol), modifiers};
            if (screenshotProtocol && slot < screenshotBindings.size() && screenshotBindings[slot] != binding) {
                screenshotBindings[slot] = binding;
                etabli_screenshot_v1_set_shortcut(screenshotProtocol.get(), slot, code, symbol, modifiers);
            }
        }

        bool takeScreenshotShortcut() { return std::exchange(screenshotActivated, false); }

        std::optional<std::string> getScreenshotWindows() {
            if (!screenshotProtocol) {
                return {};
            }
            screenshotWindows.clear();
            screenshotWindowsListed = false;
            etabli_screenshot_v1_list_windows(screenshotProtocol.get());
            if (wl_display_roundtrip(display.get()) < 0 || !screenshotWindowsListed) {
                return {};
            }
            return std::move(screenshotWindows);
        }

        WindowHandles handles() const override {
            return {WindowSystem::wayland, display.get(), externalSurface ? externalSurface : surface.get()};
        }

        void activateFrom(WindowBackend &source) override {
            auto *origin = dynamic_cast<WaylandWindow *>(&source);
            if (keyboardFocused || !toplevel || !activation || !origin || !origin->activation || !origin->seat ||
                !origin->clipboardSerial) {
                return;
            }

            const std::unique_ptr<xdg_activation_token_v1, decltype(&xdg_activation_token_v1_destroy)> request{
                xdg_activation_v1_get_activation_token(origin->activation.get()),
                xdg_activation_token_v1_destroy};
            if (!request) {
                return;
            }
            struct ActivationTarget {
                WaylandWindow &window;
            };
            ActivationTarget target{*this};
            static constexpr xdg_activation_token_v1_listener listener{
                .done = [](void *context, xdg_activation_token_v1 *, const char *token) {
                    const auto &target = static_cast<ActivationTarget *>(context)->window;
                    xdg_activation_v1_activate(target.activation.get(), token, target.surface.get());
                }};
            xdg_activation_token_v1_add_listener(request.get(), &listener, &target);
            xdg_activation_token_v1_set_serial(request.get(), *origin->clipboardSerial, origin->seat.get());
            xdg_activation_token_v1_set_surface(request.get(), origin->surface.get());
            xdg_activation_token_v1_commit(request.get());
            origin->checkDispatch(wl_display_roundtrip(origin->display.get()));
        }

        bool canResizeFromBottomRight() const override {
            return toplevel && !maximized && !fullscreen && !closeRequested;
        }

        bool beginResizeFromBottomRight() override {
            if (!canResizeFromBottomRight() || !seat || !pointer || !leftPressSerial) {
                return false;
            }
            xdg_toplevel_resize(toplevel.get(), seat.get(), *leftPressSerial, XDG_TOPLEVEL_RESIZE_EDGE_BOTTOM_RIGHT);
            leftPressSerial.reset();
            return true;
        }

        bool isMaximized() const override { return maximized; }

        std::optional<WindowSize> getConfiguredSize() const override {
            if (!configured) {
                return std::nullopt;
            }
            return WindowSize{width, height};
        }

        void requestClipboardText(std::function<void(std::string)> receive) override {
            if (!selection.offer || !selection.mime) {
                return;
            }
            receiveOfferText(selection.offer.get(), selection.mime, std::move(receive));
        }

        void setWebLinkDropHandler(WebLinkDropHandler handler) override { webLinkDropHandler = std::move(handler); }

        void setClipboardText(const std::string &text) override {
            if (!dataDevice || !clipboardSerial) {
                return;
            }
            auto data = std::make_shared<const std::string>(text);
            auto *source = wl_data_device_manager_create_data_source(dataDeviceManager.get());
            if (!source) {
                return;
            }
            static constexpr wl_data_source_listener listener{
                .target = [](void *, wl_data_source *, const char *) {},
                .send = onClipboardSend,
                .cancelled =
                    [](void *context, wl_data_source *cancelled) {
                        auto &self = *static_cast<WaylandWindow *>(context);
                        if (cancelled == self.dataSource.get()) {
                            self.dataSource.reset();
                            self.clipboardText.reset();
                        }
                    }};
            wl_data_source_add_listener(source, &listener, this);
            wl_data_source_offer(source, CLIPBOARD_MIME);
            wl_data_source_offer(source, "text/plain");
            wl_data_device_set_selection(dataDevice.get(), source, *clipboardSerial);
            dataSource.reset(source);
            clipboardText = std::move(data);
            wl_display_flush(display.get());
        }

        ~WaylandWindow() override {
            if (fileDragOwner == this) {
                fileDragOwner = nullptr;
            }
            if (fileDragTarget == this) {
                fileDragTarget = nullptr;
            }
        }

        bool startFileDrag(bool copy) override {
            if (!dataDevice || !pointer || !pointerSerial || !leftPressSerial || fileDragOwner ||
                wl_data_device_get_version(dataDevice.get()) < WL_DATA_OFFER_FINISH_SINCE_VERSION) {
                return false;
            }
            auto mime = "application/x-etabli-file-drag-" + std::to_string(getpid()) + "-" +
                        std::to_string(std::random_device{}());
            auto *source = wl_data_device_manager_create_data_source(dataDeviceManager.get());
            if (!source) {
                return false;
            }
            dragIcon.reset(createCursorSurface());
            if (!dragIcon) {
                wl_data_source_destroy(source);
                return false;
            }
            static constexpr wl_data_source_listener listener{
                .target = [](void *, wl_data_source *, const char *) {},
                .send = [](void *, wl_data_source *, const char *, int fd) { close(fd); },
                .cancelled = [](void *context,
                                wl_data_source *) { static_cast<WaylandWindow *>(context)->endFileDrag(); },
                .dnd_drop_performed = [](void *, wl_data_source *) {},
                .dnd_finished = [](void *context,
                                   wl_data_source *) { static_cast<WaylandWindow *>(context)->endFileDrag(); },
                .action = [](void *, wl_data_source *, uint32_t) {}};
            fileDragMime = std::move(mime);
            dragSource.reset(source);
            fileDragOwner = this;
            fileDragTarget = nullptr;
            fileDragCopy = copy;
            wl_data_source_add_listener(source, &listener, this);
            wl_data_source_offer(source, fileDragMime.c_str());
            wl_data_source_set_actions(
                source,
                WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY | WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE);
            wl_pointer_set_cursor(pointer.get(), *pointerSerial, nullptr, 0, 0);
            wl_data_device_start_drag(dataDevice.get(), source, surface.get(), dragIcon.get(), *leftPressSerial);
            drawFileDragIcon(MouseCursor::dragForbidden);
            leftPressSerial.reset();
            wl_display_flush(display.get());
            return true;
        }

        void updateFileDrop(
            bool accepted,
            bool copy,
            bool dropped,
            std::optional<MouseCursor> cursor) override {
            if (!dragOffer.offer || !dragOffer.fileDrag) {
                return;
            }
            if (dropped) {
                if (dragOfferAccepted) {
                    wl_data_offer_finish(dragOffer.offer.get());
                }
                dragOffer = {};
            } else if (!dragOfferDropped) {
                const auto action = copy ? WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY
                                         : WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE;
                if (dragOfferAction != action) {
                    wl_data_offer_set_actions(dragOffer.offer.get(), action, action);
                    dragOfferAction = action;
                }
                dragOfferAccepted = accepted && fileDragOwner;
                if (fileDragOwner && fileDragTarget == this) {
                    fileDragOwner->drawFileDragIcon(cursor.value_or(fileDragMouseCursor(dragOfferAccepted, copy)));
                }
                wl_data_offer_accept(
                    dragOffer.offer.get(),
                    dragEnterSerial,
                    dragOfferAccepted ? fileDragMime.c_str() : nullptr);
            }
            wl_display_flush(display.get());
        }

        void setMouseCursor(MouseCursor cursor) override {
            mouseCursor = cursor;
            if (!pointerSerial || !pointer || fileDragOwner == this) {
                return;
            }
            if (!cursorSurface) {
                cursorSurface.reset(createCursorSurface());
            }
            if (!cursorSurface) {
                return;
            }
            const auto logicalSize = getLinuxCursorSize();
            const auto scale = std::min(cursorScale, MAX_CURSOR_SIZE / logicalSize);
            const auto size = logicalSize * scale;
            const auto image = getCursorImage(cursorSet, cursor, size);
            auto [entry, inserted] = cursorBuffers.try_emplace({cursorSet, cursor, size}, nullptr, wl_buffer_destroy);
            if (inserted && image) {
                entry->second.reset(createCursorBuffer(*image));
            }
            if (entry->second && image) {
                applyCursor(entry->second.get(), size, image->hotX / scale, image->hotY / scale, scale);
                return;
            }
            if (!cursorTheme) {
                cursorTheme.reset(wl_cursor_theme_load(nullptr, logicalSize, shm.get()));
            }
            if (!cursorTheme) {
                return;
            }
            const char *name = "left_ptr";
            const char *fallback = nullptr;
            switch (cursor) {
            case MouseCursor::resizeHorizontal:
                name = "ew-resize";
                fallback = "sb_h_double_arrow";
                break;
            case MouseCursor::resizeVertical:
                name = "ns-resize";
                fallback = "sb_v_double_arrow";
                break;
            case MouseCursor::hand:
                name = "pointer";
                fallback = "hand2";
                break;
            case MouseCursor::resizeDiagonalNWSE:
                name = "nwse-resize";
                fallback = "bottom_right_corner";
                break;
            case MouseCursor::dragMove:
                name = "move";
                fallback = "fleur";
                break;
            case MouseCursor::dragShortcut:
            case MouseCursor::dragCopy:
                name = "copy";
                fallback = "plus";
                break;
            case MouseCursor::dragForbidden:
                name = "not-allowed";
                fallback = "X_cursor";
                break;
            case MouseCursor::text:
                name = "text";
                fallback = "xterm";
                break;
            case MouseCursor::wait:
                name = "wait";
                fallback = "watch";
                break;
            case MouseCursor::arrow:
                break;
            }
            auto *imageCursor = wl_cursor_theme_get_cursor(cursorTheme.get(), name);
            if (!imageCursor && fallback) {
                imageCursor = wl_cursor_theme_get_cursor(cursorTheme.get(), fallback);
            }
            if (!imageCursor || !imageCursor->image_count) {
                return;
            }
            auto *themeImage = imageCursor->images[0];
            if (auto *buffer = wl_cursor_image_get_buffer(themeImage)) {
                applyCursor(
                    buffer,
                    std::max(themeImage->width, themeImage->height),
                    themeImage->hotspot_x,
                    themeImage->hotspot_y,
                    1);
            }
        }

    private:
        struct ClipboardOffer {
            std::unique_ptr<wl_data_offer, decltype(&wl_data_offer_destroy)> offer{nullptr, wl_data_offer_destroy};
            const char *mime = nullptr;
            const char *linkMime = nullptr;
            uint32_t action = WL_DATA_DEVICE_MANAGER_DND_ACTION_NONE;
            bool fileDrag{};
        };

        struct ClipboardRead {
            std::function<void(std::string)> receive;
            std::string text;
            int fd = -1;
            std::size_t limit = std::string::npos;

            ~ClipboardRead() {
                if (fd >= 0) {
                    close(fd);
                }
            }
        };

        std::shared_ptr<wl_display> display;
        const bool screenshotClient;
        std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{nullptr, wl_registry_destroy};
        std::unique_ptr<wl_compositor, decltype(&wl_compositor_destroy)> compositor{nullptr, wl_compositor_destroy};
        std::unique_ptr<wl_shm, decltype(&wl_shm_destroy)> shm{nullptr, wl_shm_destroy};
        std::unique_ptr<xdg_wm_base, decltype(&xdg_wm_base_destroy)> shell{nullptr, xdg_wm_base_destroy};
        std::unique_ptr<wl_surface, decltype(&wl_surface_destroy)> surface{nullptr, wl_surface_destroy};
        wl_surface *externalSurface = nullptr;
        std::unique_ptr<xdg_surface, decltype(&xdg_surface_destroy)> shellSurface{nullptr, xdg_surface_destroy};
        std::unique_ptr<xdg_toplevel, decltype(&xdg_toplevel_destroy)> toplevel{nullptr, xdg_toplevel_destroy};
        std::unique_ptr<etabli_window_actions_manager_v1, decltype(&etabli_window_actions_manager_v1_destroy)>
            decorationActionsManager{nullptr, etabli_window_actions_manager_v1_destroy};
        std::unique_ptr<etabli_window_actions_v1, decltype(&etabli_window_actions_v1_destroy)> decorationActions{
            nullptr, etabli_window_actions_v1_destroy};
        std::unique_ptr<etabli_screenshot_v1, decltype(&etabli_screenshot_v1_destroy)> screenshotProtocol{
            nullptr, etabli_screenshot_v1_destroy};
        std::array<std::array<unsigned, 3>, 3> screenshotBindings{};
        std::string screenshotWindows;
        bool screenshotActivated{};
        bool screenshotWindowsListed{};
        std::unique_ptr<etabli_window_position_v1, decltype(&etabli_window_position_v1_destroy)> positionProtocol{
            nullptr, etabli_window_position_v1_destroy};
        std::optional<WindowPosition> normalPosition;
        WindowDecorationHandler decorationHandler;
        std::unique_ptr<WaylandPopup> popup;
        std::unique_ptr<xdg_activation_v1, decltype(&xdg_activation_v1_destroy)> activation{
            nullptr, xdg_activation_v1_destroy};
        std::unique_ptr<zxdg_decoration_manager_v1, decltype(&zxdg_decoration_manager_v1_destroy)> decorationManager{
            nullptr, zxdg_decoration_manager_v1_destroy};
        std::unique_ptr<zxdg_toplevel_decoration_v1, decltype(&zxdg_toplevel_decoration_v1_destroy)> decoration{
            nullptr, zxdg_toplevel_decoration_v1_destroy};
        std::unique_ptr<zwlr_layer_shell_v1, decltype(&zwlr_layer_shell_v1_destroy)> layerShell{
            nullptr, zwlr_layer_shell_v1_destroy};
        std::unique_ptr<zwlr_layer_surface_v1, decltype(&zwlr_layer_surface_v1_destroy)> layerSurface{
            nullptr, zwlr_layer_surface_v1_destroy};
        std::unique_ptr<wl_callback, decltype(&wl_callback_destroy)> frameCallback{nullptr, wl_callback_destroy};
        std::exception_ptr callbackError;
        std::unique_ptr<WaylandToplevels> toplevels;
        const bool useVulkan;
        const bool trackToplevels;
        const bool isPopup;
        const bool paceFrames;
        int width;
        int height;
        int pendingWidth;
        int pendingHeight;
        bool maximized = false;
        bool fullscreen = false;
        bool configured = false;
        bool closeRequested = false;
        std::unique_ptr<wl_seat, decltype(&wl_seat_destroy)> seat{nullptr, wl_seat_destroy};
        ClipboardOffer pendingOffer;
        ClipboardOffer selection;
        std::list<ClipboardRead> clipboardReads;
        WebLinkDropHandler webLinkDropHandler;
        inline static WaylandWindow *fileDragOwner{};
        inline static WaylandWindow *fileDragTarget{};
        inline static std::string fileDragMime;
        inline static bool fileDragCopy{};
        std::unique_ptr<wl_data_source, decltype(&wl_data_source_destroy)> dragSource{nullptr, wl_data_source_destroy};
        std::unique_ptr<wl_surface, decltype(&wl_surface_destroy)> dragIcon{nullptr, wl_surface_destroy};
        std::optional<MouseCursor> displayedDragCursor;
        ClipboardOffer dragOffer;
        Mouse dragPosition;
        uint32_t dragEnterSerial{};
        uint32_t dragOfferAction{};
        bool dragOfferAccepted{};
        bool dragOfferDropped{};
        static constexpr char MOZILLA_LINK_MIME[] = "text/x-moz-url";
        static constexpr char URI_LIST_MIME[] = "text/uri-list";
        static constexpr char CLIPBOARD_MIME[] = "text/plain;charset=utf-8";
        std::unique_ptr<wl_data_device_manager, decltype(&wl_data_device_manager_destroy)> dataDeviceManager{
            nullptr, wl_data_device_manager_destroy};
        std::unique_ptr<wl_data_device, decltype(&wl_data_device_destroy)> dataDevice{nullptr, wl_data_device_destroy};
        std::unique_ptr<wl_data_source, decltype(&wl_data_source_destroy)> dataSource{nullptr, wl_data_source_destroy};
        std::optional<uint32_t> clipboardSerial;
        std::shared_ptr<const std::string> clipboardText;
        std::list<std::pair<std::shared_ptr<std::atomic<bool>>, std::jthread>> clipboardTransfers;
        std::unique_ptr<wl_keyboard, decltype(&wl_keyboard_destroy)> keyboard{nullptr, wl_keyboard_destroy};
        std::unique_ptr<wl_pointer, decltype(&wl_pointer_destroy)> pointer{nullptr, wl_pointer_destroy};
        std::unique_ptr<wl_cursor_theme, decltype(&wl_cursor_theme_destroy)> cursorTheme{
            nullptr, wl_cursor_theme_destroy};
        std::unique_ptr<wl_surface, decltype(&wl_surface_destroy)> cursorSurface{nullptr, wl_surface_destroy};
        std::map<std::tuple<std::string, MouseCursor, int>, std::unique_ptr<wl_buffer, decltype(&wl_buffer_destroy)>>
            cursorBuffers;
        int cursorScale = 1;
        std::optional<uint32_t> pointerSerial;
        std::optional<uint32_t> leftPressSerial;
        bool keyboardFocused = false;
        int32_t repeatRate = 0;
        int32_t repeatDelay = 0;
        std::optional<uint32_t> repeatingKey;
        std::chrono::steady_clock::time_point repeatDeadline;
        std::unique_ptr<xkb_context, decltype(&xkb_context_unref)> keyContext{
            xkb_context_new(XKB_CONTEXT_NO_FLAGS), xkb_context_unref};
        std::unique_ptr<xkb_state, decltype(&xkb_state_unref)> keyState{nullptr, xkb_state_unref};
        double mouseX = 0;
        double mouseY = 0;
        uint32_t seatName = 0;

        using Type = NativeWindowEvent::Type;

        void configureToplevel(
            const std::string &title,
            const std::string &appId,
            bool maximized,
            bool fullscreen,
            bool resizable) {
            shellSurface.reset(xdg_wm_base_get_xdg_surface(shell.get(), surface.get()));
            if (!shellSurface) {
                throw std::runtime_error("Cannot create xdg_surface");
            }
            toplevel.reset(xdg_surface_get_toplevel(shellSurface.get()));
            if (!toplevel) {
                throw std::runtime_error("Cannot create xdg_toplevel");
            }
            static constexpr xdg_surface_listener surfaceListener{onSurfaceConfigure};
            static constexpr xdg_toplevel_listener toplevelListener{.configure = onToplevelConfigure, .close = onClose};
            xdg_surface_add_listener(shellSurface.get(), &surfaceListener, this);
            xdg_toplevel_add_listener(toplevel.get(), &toplevelListener, this);
            setTitle(title);
            if (!appId.empty()) {
                xdg_toplevel_set_app_id(toplevel.get(), appId.c_str());
            }
            if (decorationManager) {
                decoration.reset(
                    zxdg_decoration_manager_v1_get_toplevel_decoration(decorationManager.get(), toplevel.get()));
                if (!decoration) {
                    throw std::runtime_error("Cannot create Wayland toplevel decoration");
                }
                static constexpr zxdg_toplevel_decoration_v1_listener listener{
                    .configure = [](void *, zxdg_toplevel_decoration_v1 *, std::uint32_t) {}};
                zxdg_toplevel_decoration_v1_add_listener(decoration.get(), &listener, this);
                zxdg_toplevel_decoration_v1_set_mode(decoration.get(), ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
            }
            if (!resizable) {
                xdg_toplevel_set_min_size(toplevel.get(), width, height);
                xdg_toplevel_set_max_size(toplevel.get(), width, height);
            }
            if (resizable && fullscreen) {
                xdg_toplevel_set_fullscreen(toplevel.get(), nullptr);
            } else if (resizable && maximized) {
                xdg_toplevel_set_maximized(toplevel.get());
            }
        }

        void configurePopup(
            WaylandWindow &parent,
            const Rect &anchor) {
            if (!parent.layerSurface || !parent.seat || !parent.clipboardSerial) {
                throw std::runtime_error("Wayland bar popup requires a current input serial");
            }

            shellSurface.reset(xdg_wm_base_get_xdg_surface(shell.get(), surface.get()));
            if (!shellSurface) {
                throw std::runtime_error("Cannot create Wayland popup surface");
            }
            static constexpr xdg_surface_listener surfaceListener{onSurfaceConfigure};
            static constexpr xdg_popup_listener popupListener{
                .configure =
                    [](void *context,
                       xdg_popup *,
                       std::int32_t,
                       std::int32_t,
                       std::int32_t width,
                       std::int32_t height) {
                        auto &self = *static_cast<WaylandWindow *>(context);
                        self.pendingWidth = width;
                        self.pendingHeight = height;
                    },
                .popup_done = [](void *context, xdg_popup *) { onClose(context, nullptr); },
                .repositioned = [](void *, xdg_popup *, std::uint32_t) {},
            };
            xdg_surface_add_listener(shellSurface.get(), &surfaceListener, this);
            popup = std::make_unique<WaylandPopup>(
                shell.get(),
                shellSurface.get(),
                parent.layerSurface.get(),
                parent.seat.get(),
                *parent.clipboardSerial,
                WindowSize{width, height},
                anchor,
                popupListener,
                this);
        }

        static std::uint32_t barAnchors(bool bottom) {
            return ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT |
                   (bottom ? ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM : ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP);
        }

        void configureLayer(NativeWindowRole role) {
            if (!layerShell) {
                throw std::runtime_error("Wayland compositor lacks wlr-layer-shell version 4");
            }

            const bool bar = role == NativeWindowRole::TOP_BAR;
            layerSurface.reset(zwlr_layer_shell_v1_get_layer_surface(
                layerShell.get(),
                surface.get(),
                nullptr,
                bar ? ZWLR_LAYER_SHELL_V1_LAYER_TOP : ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND,
                bar ? "etabli-bar" : "etabli-desktop"));
            if (!layerSurface) {
                throw std::runtime_error("Cannot create Wayland layer surface");
            }

            static constexpr zwlr_layer_surface_v1_listener listener{
                .configure = onLayerConfigure,
                .closed = [](void *context, zwlr_layer_surface_v1 *) { onClose(context, nullptr); }};
            zwlr_layer_surface_v1_add_listener(layerSurface.get(), &listener, this);

            zwlr_layer_surface_v1_set_anchor(
                layerSurface.get(),
                barAnchors(false) | (bar ? 0u : ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM));
            zwlr_layer_surface_v1_set_size(layerSurface.get(), 0, bar ? height : 0);
            zwlr_layer_surface_v1_set_exclusive_zone(layerSurface.get(), bar ? height : 0);
            zwlr_layer_surface_v1_set_keyboard_interactivity(
                layerSurface.get(),
                bar ? ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE
                    : ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND);
        }

        static void onLayerConfigure(
            void *context,
            zwlr_layer_surface_v1 *surface,
            std::uint32_t serial,
            std::uint32_t width,
            std::uint32_t height) {
            auto &self = *static_cast<WaylandWindow *>(context);
            zwlr_layer_surface_v1_ack_configure(surface, serial);
            self.pendingWidth = width ? static_cast<int>(width) : self.width;
            self.pendingHeight = height ? static_cast<int>(height) : self.height;
            self.applyConfiguredSize();
        }

        wl_buffer *createCursorBuffer(const CursorImage &image) {
            const auto length = static_cast<int32_t>(image.pixels.size() * sizeof(std::uint32_t));
            const int fd = memfd_create("etabli-cursor", MFD_CLOEXEC);
            if (fd < 0) {
                return nullptr;
            }
            if (ftruncate(fd, length) != 0) {
                close(fd);
                return nullptr;
            }
            auto *mapping = mmap(nullptr, length, PROT_WRITE, MAP_SHARED, fd, 0);
            if (mapping == MAP_FAILED) {
                close(fd);
                return nullptr;
            }
            std::ranges::copy(image.pixels, static_cast<std::uint32_t *>(mapping));
            munmap(mapping, length);
            auto *pool = wl_shm_create_pool(shm.get(), fd, length);
            close(fd);
            if (!pool) {
                return nullptr;
            }
            auto *buffer = wl_shm_pool_create_buffer(
                pool,
                0,
                image.size,
                image.size,
                image.size * sizeof(std::uint32_t),
                WL_SHM_FORMAT_ARGB8888);
            wl_shm_pool_destroy(pool);
            return buffer;
        }

        void applyCursor(
            wl_buffer *buffer,
            int size,
            int hotX,
            int hotY,
            int scale) {
            if (wl_surface_get_version(cursorSurface.get()) >= WL_SURFACE_SET_BUFFER_SCALE_SINCE_VERSION) {
                wl_surface_set_buffer_scale(cursorSurface.get(), scale);
            }
            wl_pointer_set_cursor(pointer.get(), *pointerSerial, cursorSurface.get(), hotX, hotY);
            wl_surface_attach(cursorSurface.get(), buffer, 0, 0);
            wl_surface_damage(cursorSurface.get(), 0, 0, size / scale, size / scale);
            wl_surface_commit(cursorSurface.get());
        }

        wl_surface *createCursorSurface() const {
            auto *result = wl_compositor_create_surface(compositor.get());
#ifdef WL_SURFACE_PREFERRED_BUFFER_SCALE_SINCE_VERSION
            if (result) {
                static constexpr wl_surface_listener listener{
                    .enter = [](void *, wl_surface *, wl_output *){},
                    .leave = [](void *, wl_surface *, wl_output *){},
                    .preferred_buffer_scale = [](void *, wl_surface *, int32_t){},
                    .preferred_buffer_transform = [](void *, wl_surface *, uint32_t) {}};
                wl_surface_add_listener(result, &listener, nullptr);
            }
#endif
            return result;
        }

        void endFileDrag() {
            if (fileDragOwner != this) {
                return;
            }
            fileDragOwner = nullptr;
            fileDragTarget = nullptr;
            dragSource.reset();
            dragIcon.reset();
            displayedDragCursor.reset();
            setMouseCursor(mouseCursor);
            queueInput({.type = Type::fileDragCancelled});
        }

        void drawFileDragIcon(MouseCursor cursor) {
            if (!dragIcon || displayedDragCursor == cursor) {
                return;
            }
            const auto logicalSize = getLinuxCursorSize();
            const auto scale = std::min(cursorScale, MAX_CURSOR_SIZE / logicalSize);
            const auto size = logicalSize * scale;
            const auto image = getCursorImage(cursorSet, cursor, size);
            auto [entry, inserted] = cursorBuffers.try_emplace({cursorSet, cursor, size}, nullptr, wl_buffer_destroy);
            if (inserted && image) {
                entry->second.reset(createCursorBuffer(*image));
            }
            if (!entry->second) {
                return;
            }
            if (wl_surface_get_version(dragIcon.get()) >= WL_SURFACE_SET_BUFFER_SCALE_SINCE_VERSION) {
                wl_surface_set_buffer_scale(dragIcon.get(), scale);
            }
            wl_surface_attach(dragIcon.get(), entry->second.get(), 0, 0);
            wl_surface_damage(dragIcon.get(), 0, 0, logicalSize, logicalSize);
            wl_surface_commit(dragIcon.get());
            displayedDragCursor = cursor;
            wl_display_flush(display.get());
        }

        void receiveOfferText(
            wl_data_offer *offer,
            const char *mime,
            std::function<void(std::string)> receive,
            std::size_t limit = std::string::npos) {
            auto &transfer = clipboardReads.emplace_back(std::move(receive));
            transfer.limit = limit;
            int pipeFds[2];
            if (pipe2(pipeFds, O_CLOEXEC) != 0) {
                clipboardReads.pop_back();
                return;
            }
            transfer.fd = pipeFds[0];
            if (fcntl(transfer.fd, F_SETFL, O_NONBLOCK) < 0) {
                close(pipeFds[1]);
                clipboardReads.pop_back();
                return;
            }
            wl_data_offer_receive(offer, mime, pipeFds[1]);
            close(pipeFds[1]);
        }

        void updateWebLinkOffer() {
            const auto accepted = webLinkDropHandler(nullptr, dragPosition.x, dragPosition.y);
            const auto version = wl_data_offer_get_version(dragOffer.offer.get());
            if (version >= WL_DATA_OFFER_SET_ACTIONS_SINCE_VERSION) {
                const auto action = accepted ? WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY
                                             : WL_DATA_DEVICE_MANAGER_DND_ACTION_NONE;
                if (dragOfferAction != action) {
                    wl_data_offer_set_actions(dragOffer.offer.get(), action, action);
                    dragOfferAction = action;
                }
            }
            if (dragOfferAccepted != accepted) {
                dragOfferAccepted = accepted;
                wl_data_offer_accept(dragOffer.offer.get(), dragEnterSerial, accepted ? dragOffer.linkMime : nullptr);
            }
        }

        void receiveWebLinkDrop() {
            const auto version = wl_data_offer_get_version(dragOffer.offer.get());
            auto offer = std::exchange(dragOffer, ClipboardOffer{});
            const bool canFinish = version >= WL_DATA_OFFER_FINISH_SINCE_VERSION;
            if (!dragOfferAccepted || (canFinish && offer.action != WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY)) {
                return;
            }
            const auto mime = offer.linkMime;
            const auto position = dragPosition;
            const std::shared_ptr<wl_data_offer> data{std::move(offer.offer)};
            receiveOfferText(
                data.get(),
                mime,
                [this, data, mime, position, canFinish](std::string text) {
                    const auto link = mime == MOZILLA_LINK_MIME ? parseMozillaWebLink(text) : parseWebLink(text);
                    if (link && webLinkDropHandler(&*link, position.x, position.y) && canFinish) {
                        wl_data_offer_finish(data.get());
                    }
                },
                1024 * 1024);
        }

        void queueFileDragMotion() {
            if (dragOffer.offer && !dragOfferDropped) {
                dragPosition.modifiers.shift = fileDragCopy;
                queueInput({.type = Type::fileDragMotion, .mouse = dragPosition});
            }
        }

        void moveFileDrag(
            wl_fixed_t x,
            wl_fixed_t y) {
            dragPosition.x = wl_fixed_to_double(x);
            dragPosition.y = wl_fixed_to_double(y);
            if (dragOffer.offer && !dragOffer.fileDrag) {
                updateWebLinkOffer();
            } else {
                queueFileDragMotion();
            }
        }

        void handleDragCallback(const auto &callback) noexcept {
            try {
                callback();
            } catch (...) {
                callbackError = std::current_exception();
            }
        }

        void bindDataDevice() {
            if (!seat || !dataDeviceManager || dataDevice) {
                return;
            }
            static constexpr wl_data_device_listener listener{
                .data_offer =
                    [](void *context, wl_data_device *, wl_data_offer *offer) {
                        auto &self = *static_cast<WaylandWindow *>(context);
                        static constexpr wl_data_offer_listener mimeListener{
                            .offer =
                                [](void *context, wl_data_offer *offer, const char *mime) {
                                    auto &pending = static_cast<WaylandWindow *>(context)->pendingOffer;
                                    if (pending.offer.get() != offer) {
                                        return;
                                    }
                                    const std::string_view type{mime};
                                    if (fileDragOwner && type == fileDragMime) {
                                        pending.fileDrag = true;
                                    } else if (type == MOZILLA_LINK_MIME) {
                                        pending.linkMime = MOZILLA_LINK_MIME;
                                    } else if (type == URI_LIST_MIME && !pending.linkMime) {
                                        pending.linkMime = URI_LIST_MIME;
                                    } else if (type == CLIPBOARD_MIME) {
                                        pending.mime = CLIPBOARD_MIME;
                                    } else if (type == "UTF8_STRING" && pending.mime != CLIPBOARD_MIME) {
                                        pending.mime = "UTF8_STRING";
                                    } else if (type == "text/plain" && !pending.mime) {
                                        pending.mime = "text/plain";
                                    }
                                },
                            .source_actions = [](void *, wl_data_offer *, uint32_t) {},
                            .action =
                                [](void *context, wl_data_offer *offer, uint32_t action) {
                                    auto &self = *static_cast<WaylandWindow *>(context);
                                    if (self.pendingOffer.offer.get() == offer) {
                                        self.pendingOffer.action = action;
                                    } else if (self.dragOffer.offer.get() == offer) {
                                        self.dragOffer.action = action;
                                    }
                                }};
                        self.pendingOffer = ClipboardOffer{};
                        self.pendingOffer.offer.reset(offer);
                        wl_data_offer_add_listener(offer, &mimeListener, context);
                    },
                .enter =
                    [](void *context,
                       wl_data_device *,
                       uint32_t serial,
                       wl_surface *surface,
                       wl_fixed_t x,
                       wl_fixed_t y,
                       wl_data_offer *offer) {
                        auto &self = *static_cast<WaylandWindow *>(context);
                        if (!offer || self.pendingOffer.offer.get() != offer) {
                            return;
                        }
                        auto pending = std::exchange(self.pendingOffer, ClipboardOffer{});
                        if (surface != self.surface.get() ||
                            (!pending.fileDrag && (!pending.linkMime || !self.webLinkDropHandler))) {
                            return;
                        }
                        self.dragOffer = std::move(pending);
                        self.dragEnterSerial = serial;
                        self.dragOfferAction = WL_DATA_DEVICE_MANAGER_DND_ACTION_NONE;
                        self.dragOfferAccepted = false;
                        self.dragOfferDropped = false;
                        if (self.dragOffer.fileDrag) {
                            fileDragTarget = &self;
                        }
                        self.handleDragCallback([&self, x, y] { self.moveFileDrag(x, y); });
                    },
                .leave =
                    [](void *context, wl_data_device *) {
                        auto &self = *static_cast<WaylandWindow *>(context);
                        if (fileDragTarget == &self) {
                            fileDragTarget = nullptr;
                            if (fileDragOwner) {
                                fileDragOwner->drawFileDragIcon(MouseCursor::dragForbidden);
                            }
                        }
                        if (!self.dragOfferDropped) {
                            self.dragOffer = {};
                        }
                    },
                .motion =
                    [](void *context, wl_data_device *, uint32_t, wl_fixed_t x, wl_fixed_t y) {
                        auto &self = *static_cast<WaylandWindow *>(context);
                        self.handleDragCallback([&self, x, y] { self.moveFileDrag(x, y); });
                    },
                .drop =
                    [](void *context, wl_data_device *) {
                        auto &self = *static_cast<WaylandWindow *>(context);
                        if (self.dragOffer.offer && !self.dragOffer.fileDrag) {
                            self.handleDragCallback([&self] { self.receiveWebLinkDrop(); });
                        } else if (self.dragOffer.offer) {
                            self.dragOfferDropped = true;
                            self.dragPosition.modifiers.shift = fileDragCopy;
                            self.queueInput({.type = Type::fileDragDrop, .mouse = self.dragPosition});
                        }
                    },
                .selection =
                    [](void *context, wl_data_device *, wl_data_offer *offer) {
                        auto &self = *static_cast<WaylandWindow *>(context);
                        if (offer && self.pendingOffer.offer.get() == offer) {
                            self.selection = std::exchange(self.pendingOffer, ClipboardOffer{});
                        } else {
                            self.selection = ClipboardOffer{};
                        }
                    }};
            dataDevice.reset(wl_data_device_manager_get_data_device(dataDeviceManager.get(), seat.get()));
            if (dataDevice) {
                wl_data_device_add_listener(dataDevice.get(), &listener, this);
            }
        }

        static void onClipboardSend(
            void *context,
            wl_data_source *,
            const char *,
            int fd) noexcept {
            auto &self = *static_cast<WaylandWindow *>(context);
            if (!self.clipboardText) {
                close(fd);
                return;
            }
            try {
                std::erase_if(self.clipboardTransfers, [](const auto &transfer) { return transfer.first->load(); });
                auto done = std::make_shared<std::atomic<bool>>(false);
                self.clipboardTransfers.emplace_back(done, std::jthread{});
                try {
                    self.clipboardTransfers.back().second = std::jthread{
                        [fd, text = self.clipboardText, done](std::stop_token stop) {
                            writeClipboard(fd, *text, stop);
                            close(fd);
                            done->store(true);
                        }};
                } catch (...) {
                    self.clipboardTransfers.pop_back();
                    throw;
                }
            } catch (...) {
                close(fd);
            }
        }

        static void writeClipboard(
            const int fd,
            const std::string &text,
            const std::stop_token stop) {
            sigset_t signals;
            sigemptyset(&signals);
            sigaddset(&signals, SIGPIPE);
            const auto flags = fcntl(fd, F_GETFL);
            if (flags == -1 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1 ||
                pthread_sigmask(SIG_BLOCK, &signals, nullptr) != 0) {
                return;
            }
            auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{10};
            std::size_t offset{};
            while (offset < text.size() && !stop.stop_requested() && std::chrono::steady_clock::now() < deadline) {
                pollfd pending{fd, POLLOUT, 0};
                const auto ready = poll(&pending, 1, 100);
                if (ready == 0 || (ready < 0 && errno == EINTR)) {
                    continue;
                }
                if (ready < 0 || !(pending.revents & POLLOUT)) {
                    break;
                }
                const auto sent = write(fd, text.data() + offset, std::min<std::size_t>(65536, text.size() - offset));
                if (sent > 0) {
                    offset += static_cast<std::size_t>(sent);
                    deadline = std::chrono::steady_clock::now() + std::chrono::seconds{10};
                } else if (sent == 0 || (errno != EAGAIN && errno != EINTR)) {
                    break;
                }
            }
        }

        void queueInput(NativeWindowEvent event) noexcept {
            try {
                events.push(event);
            } catch (...) {
                callbackError = std::current_exception();
            }
        }

        KeyModifiers modifiers() const {
            const auto active = [this](const char *name) {
                return keyState && xkb_state_mod_name_is_active(keyState.get(), name, XKB_STATE_MODS_EFFECTIVE) > 0;
            };
            return {
                active(XKB_MOD_NAME_CTRL),
                active(XKB_MOD_NAME_SHIFT),
                active(XKB_MOD_NAME_ALT),
                active(XKB_MOD_NAME_LOGO),
                active(XKB_MOD_NAME_CAPS),
                active(XKB_MOD_NAME_NUM)};
        }

        Mouse mouseEvent() const { return {mouseX, mouseY, modifiers()}; }

        void queueKeyInput(
            uint32_t key,
            Type type) {
            const auto symbol = keyState ? xkb_keysym_to_utf32(xkb_state_key_get_one_sym(keyState.get(), key + 8)) : 0;
            const auto modifiers = this->modifiers();
            queueInput({.type = type, .key = {static_cast<KeyCode>(key), modifiers, symbol}});
            if (type == Type::keyPressed && (!modifiers.ctrl || modifiers.alt) && !modifiers.super) {
                try {
                    queueTextInput(symbol);
                } catch (...) {
                    callbackError = std::current_exception();
                }
            }
        }

        void queueKeyboardRepeat() {
            if (!repeatingKey) {
                return;
            }
            const auto now = std::chrono::steady_clock::now();
            if (now >= repeatDeadline) {
                queueKeyInput(*repeatingKey, Type::keyPressed);
                repeatDeadline = now + std::chrono::nanoseconds{1'000'000'000 / repeatRate};
            }
        }

        static void onKeymap(
            void *context,
            wl_keyboard *,
            uint32_t format,
            int32_t fd,
            uint32_t size) {
            auto &self = *static_cast<WaylandWindow *>(context);
            self.repeatingKey.reset();
            self.keyState.reset();
            if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 || !self.keyContext || !size) {
                close(fd);
                return;
            }
            const auto *mapping = static_cast<const char *>(mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0));
            close(fd);
            if (mapping == MAP_FAILED) {
                return;
            }
            std::unique_ptr<xkb_keymap, decltype(&xkb_keymap_unref)> keymap{
                xkb_keymap_new_from_buffer(
                    self.keyContext.get(),
                    mapping,
                    size - (mapping[size - 1] == '\0'),
                    XKB_KEYMAP_FORMAT_TEXT_V1,
                    XKB_KEYMAP_COMPILE_NO_FLAGS),
                xkb_keymap_unref};
            munmap(const_cast<char *>(mapping), size);
            if (keymap) {
                self.keyState.reset(xkb_state_new(keymap.get()));
            }
        }

        static void onSeatCapabilities(
            void *context,
            wl_seat *seat,
            uint32_t caps) {
            auto &self = *static_cast<WaylandWindow *>(context);
            if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD)) {
                self.repeatingKey.reset();
                self.repeatRate = 0;
                self.keyboardFocused = false;
                self.keyboard.reset();
                self.keyState.reset();
            } else if (!self.keyboard) {
                static constexpr wl_keyboard_listener listener{
                    .keymap = onKeymap,
                    .enter =
                        [](void *context, wl_keyboard *, uint32_t, wl_surface *surface, wl_array *) {
                            auto &self = *static_cast<WaylandWindow *>(context);
                            self.repeatingKey.reset();
                            self.keyboardFocused = surface == self.surface.get();
                        },
                    .leave =
                        [](void *context, wl_keyboard *, uint32_t, wl_surface *) {
                            auto &self = *static_cast<WaylandWindow *>(context);
                            self.repeatingKey.reset();
                            self.keyboardFocused = false;
                            if (self.keyState) {
                                auto *state = self.keyState.get();
                                xkb_state_update_mask(
                                    state,
                                    0,
                                    0,
                                    xkb_state_serialize_mods(state, XKB_STATE_MODS_LOCKED),
                                    0,
                                    0,
                                    xkb_state_serialize_layout(state, XKB_STATE_LAYOUT_EFFECTIVE));
                            }
                        },
                    .key =
                        [](void *context, wl_keyboard *, uint32_t serial, uint32_t, uint32_t key, uint32_t state) {
                            auto &self = *static_cast<WaylandWindow *>(context);
                            if (!self.keyboardFocused) {
                                return;
                            }
                            const auto type = state == WL_KEYBOARD_KEY_STATE_PRESSED ? Type::keyPressed
                                                                                     : Type::keyReleased;
                            if (type == Type::keyPressed) {
                                self.clipboardSerial = serial;
                            }
                            if (type == Type::keyPressed && self.repeatRate > 0 && self.keyState &&
                                xkb_keymap_key_repeats(xkb_state_get_keymap(self.keyState.get()), key + 8)) {
                                self.repeatingKey = key;
                                self.repeatDeadline = std::chrono::steady_clock::now() +
                                                      std::chrono::milliseconds{self.repeatDelay};
                            } else if (type == Type::keyReleased && self.repeatingKey == key) {
                                self.repeatingKey.reset();
                            }
                            self.queueKeyInput(key, type);
                        },
                    .modifiers =
                        [](void *context,
                           wl_keyboard *,
                           uint32_t,
                           uint32_t depressed,
                           uint32_t latched,
                           uint32_t locked,
                           uint32_t group) {
                            auto &self = *static_cast<WaylandWindow *>(context);
                            if (self.keyState) {
                                xkb_state_update_mask(self.keyState.get(), depressed, latched, locked, 0, 0, group);
                                if (fileDragOwner && self.keyboardFocused) {
                                    const auto copy = self.modifiers().shift;
                                    if (copy != fileDragCopy) {
                                        fileDragCopy = copy;
                                        if (fileDragTarget) {
                                            fileDragTarget->queueFileDragMotion();
                                        }
                                    }
                                }
                            }
                        },
                    .repeat_info =
                        [](void *context, wl_keyboard *, int32_t rate, int32_t delay) {
                            auto &self = *static_cast<WaylandWindow *>(context);
                            self.repeatRate = std::max(0, rate);
                            self.repeatDelay = std::max(0, delay);
                            if (self.repeatRate == 0) {
                                self.repeatingKey.reset();
                            }
                        }};
                self.keyboard.reset(wl_seat_get_keyboard(seat));
                if (self.keyboard) {
                    wl_keyboard_add_listener(self.keyboard.get(), &listener, &self);
                }
            }

            if (!(caps & WL_SEAT_CAPABILITY_POINTER)) {
                self.leftPressSerial.reset();
                self.pointer.reset();
            } else if (!self.pointer) {
                static constexpr wl_pointer_listener listener{
                    .enter =
                        [](void *context,
                           wl_pointer *,
                           uint32_t serial,
                           wl_surface *surface,
                           wl_fixed_t x,
                           wl_fixed_t y) {
                            auto &self = *static_cast<WaylandWindow *>(context);
                            if (surface != self.surface.get()) {
                                self.leftPressSerial.reset();
                                self.pointerSerial.reset();
                                return;
                            }
                            self.pointerSerial = serial;
                            self.setMouseCursor(self.mouseCursor);
                            onPointerMotion(context, nullptr, 0, x, y);
                        },
                    .leave =
                        [](void *context, wl_pointer *, uint32_t, wl_surface *) {
                            auto &self = *static_cast<WaylandWindow *>(context);
                            self.leftPressSerial.reset();
                            self.pointerSerial.reset();
                        },
                    .motion = onPointerMotion,
                    .button = onPointerButton,
                    .axis =
                        [](void *context, wl_pointer *, uint32_t, uint32_t axis, wl_fixed_t value) {
                            auto &self = *static_cast<WaylandWindow *>(context);
                            if (!self.pointerSerial) {
                                return;
                            }
                            auto mouse = self.mouseEvent();
                            const auto delta = wl_fixed_to_double(value) / 10.0;
                            if (axis == WL_POINTER_AXIS_HORIZONTAL_SCROLL) {
                                mouse.scrollX = delta;
                            } else {
                                mouse.scrollY = delta;
                            }
                            self.queueInput({.type = Type::mouseScrolled, .mouse = mouse});
                        }};
                self.pointer.reset(wl_seat_get_pointer(seat));
                if (self.pointer) {
                    wl_pointer_add_listener(self.pointer.get(), &listener, &self);
                }
            }
        }

        static void onPointerMotion(
            void *context,
            wl_pointer *,
            uint32_t,
            wl_fixed_t x,
            wl_fixed_t y) {
            auto &self = *static_cast<WaylandWindow *>(context);
            if (!self.pointerSerial) {
                return;
            }
            self.mouseX = wl_fixed_to_double(x);
            self.mouseY = wl_fixed_to_double(y);
            self.queueInput({.type = Type::mouseMoved, .mouse = self.mouseEvent()});
        }

        static void onPointerButton(
            void *context,
            wl_pointer *,
            uint32_t serial,
            uint32_t,
            uint32_t button,
            uint32_t state) {
            auto &self = *static_cast<WaylandWindow *>(context);
            if (!self.pointerSerial) {
                return;
            }
            auto mouse = self.mouseEvent();
            switch (button) {
            case BTN_LEFT:
                mouse.button = MouseButton::left;
                break;
            case BTN_MIDDLE:
                mouse.button = MouseButton::middle;
                break;
            case BTN_RIGHT:
                mouse.button = MouseButton::right;
                break;
            case BTN_SIDE:
            case BTN_BACK:
                mouse.button = MouseButton::back;
                break;
            case BTN_EXTRA:
            case BTN_FORWARD:
                mouse.button = MouseButton::forward;
                break;
            }
            const auto type = state == WL_POINTER_BUTTON_STATE_PRESSED ? Type::mouseButtonPressed
                                                                       : Type::mouseButtonReleased;
            if (type == Type::mouseButtonPressed) {
                self.clipboardSerial = serial;
            }
            if (button == BTN_LEFT) {
                if (type == Type::mouseButtonPressed) {
                    self.leftPressSerial = serial;
                } else {
                    self.leftPressSerial.reset();
                }
            }
            self.queueInput({.type = type, .mouse = mouse});
        }

        static void onGlobalRemoved(
            void *context,
            wl_registry *,
            uint32_t name) {
            auto &self = *static_cast<WaylandWindow *>(context);
            if (self.seat && name == self.seatName) {
                self.pendingOffer = ClipboardOffer{};
                self.selection = ClipboardOffer{};
                self.clipboardReads.clear();
                self.endFileDrag();
                if (fileDragTarget == &self) {
                    fileDragTarget = nullptr;
                }
                self.dragOffer = {};
                self.dataDevice.reset();
                self.dataSource.reset();
                self.clipboardText.reset();
                self.clipboardSerial.reset();
                self.leftPressSerial.reset();
                self.repeatingKey.reset();
                self.repeatRate = 0;
                self.keyboardFocused = false;
                self.keyboard.reset();
                self.pointer.reset();
                self.keyState.reset();
                self.seat.reset();
            }
        }

        void readEvents(bool wait) {
            std::vector<pollfd> fds;
            fds.reserve(1 + clipboardReads.size());
            fds.push_back({wl_display_get_fd(display.get()), POLLIN, 0});
            for (const auto &transfer : clipboardReads) {
                fds.push_back({transfer.fd, POLLIN, 0});
            }
            if (wl_display_prepare_read(display.get()) != 0) {
                return;
            }
            auto &fd = fds.front();
            if (wl_display_flush(display.get()) < 0) {
                if (errno != EAGAIN) {
                    wl_display_cancel_read(display.get());
                    throw std::runtime_error("Cannot flush Wayland connection");
                }
                fd.events |= POLLOUT;
            }

            int timeout = wait ? -1 : 0;
            if (wait && repeatingKey) {
                const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(
                    repeatDeadline - std::chrono::steady_clock::now());
                timeout = static_cast<int>(std::max(remaining, std::chrono::milliseconds::zero()).count());
            }
            const int ready = poll(fds.data(), fds.size(), timeout);
            const int pollError = errno;
            if (ready > 0 && (fd.revents & POLLIN)) {
                checkDispatch(wl_display_read_events(display.get()));
            } else {
                wl_display_cancel_read(display.get());
            }
            if ((ready < 0 && pollError != EINTR) || (fd.revents & (POLLERR | POLLHUP | POLLNVAL))) {
                throw std::runtime_error("Wayland connection lost");
            }
            if ((fd.revents & POLLOUT) && wl_display_flush(display.get()) < 0 && errno != EAGAIN) {
                throw std::runtime_error("Cannot flush Wayland connection");
            }
            auto transfer = clipboardReads.begin();
            for (const auto &pipe : std::span{fds}.subspan(1)) {
                const auto current = transfer++;
                if (pipe.revents && readClipboard(*current)) {
                    clipboardReads.erase(current);
                }
            }
        }

        static bool readClipboard(ClipboardRead &transfer) {
            char buffer[65536];
            const auto size = read(transfer.fd, buffer, sizeof(buffer));
            if (size > 0) {
                const auto length = static_cast<std::size_t>(size);
                if (length > transfer.limit - transfer.text.size()) {
                    return true;
                }
                transfer.text.append(buffer, length);
                return false;
            }
            if (size == 0) {
                transfer.receive(std::move(transfer.text));
                return true;
            }
            return errno != EAGAIN && errno != EINTR;
        }

        void checkDispatch(int result) {
            if (result < 0) {
                throw std::runtime_error("Wayland connection lost");
            }
            if (callbackError) {
                std::rethrow_exception(callbackError);
            }
            if (toplevels) {
                toplevels->checkDispatch();
            }
        }

        static void onDecorationAction(
            void *context,
            etabli_window_actions_v1 *,
            uint32_t action,
            int32_t x) {
            auto &self = *static_cast<WaylandWindow *>(context);
            if (!self.decorationHandler || action > ETABLI_WINDOW_ACTIONS_V1_ACTION_TOGGLE_VIEW) {
                return;
            }
            try {
                const auto handler = self.decorationHandler;
                handler(static_cast<WindowDecorationAction>(action), x);
            } catch (...) {
                self.callbackError = std::current_exception();
            }
        }

        static void onGlobal(
            void *context,
            wl_registry *registry,
            uint32_t name,
            const char *type,
            uint32_t version) {
            auto &self = *static_cast<WaylandWindow *>(context);
            const std::string_view interfaceName(type);
            if (interfaceName == "wl_compositor" && !self.compositor) {
                uint32_t compositorVersion = 1;
#ifdef WL_SURFACE_PREFERRED_BUFFER_SCALE_SINCE_VERSION
                compositorVersion = std::min(version, uint32_t{WL_SURFACE_PREFERRED_BUFFER_SCALE_SINCE_VERSION});
#else
                static_cast<void>(version);
#endif
                self.compositor.reset(
                    static_cast<wl_compositor *>(
                        wl_registry_bind(registry, name, &wl_compositor_interface, compositorVersion)));
            } else if (interfaceName == "wl_shm" && !self.shm) {
                self.shm.reset(static_cast<wl_shm *>(wl_registry_bind(registry, name, &wl_shm_interface, 1)));
            } else if (interfaceName == "wl_seat" && !self.seat) {
                static constexpr wl_seat_listener listener{
                    .capabilities = onSeatCapabilities,
                    .name = [](void *, wl_seat *, const char *) {}};
                const auto seatVersion = std::min(version, uint32_t{WL_KEYBOARD_REPEAT_INFO_SINCE_VERSION});
                self.seat.reset(
                    static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, seatVersion)));
                if (self.seat) {
                    self.seatName = name;
                    wl_seat_add_listener(self.seat.get(), &listener, &self);
                    self.bindDataDevice();
                }
            } else if (interfaceName == "wl_data_device_manager" && !self.dataDeviceManager) {
                self.dataDeviceManager.reset(
                    static_cast<wl_data_device_manager *>(
                        wl_registry_bind(registry, name, &wl_data_device_manager_interface, std::min(version, 3u))));
                self.bindDataDevice();
            } else if (interfaceName == "zwlr_layer_shell_v1" && !self.layerShell && version >= 4) {
                self.layerShell.reset(
                    static_cast<zwlr_layer_shell_v1 *>(
                        wl_registry_bind(registry, name, &zwlr_layer_shell_v1_interface, 4)));
            } else if (interfaceName == "zwlr_foreign_toplevel_manager_v1" && self.trackToplevels && !self.toplevels) {
                try {
                    self.toplevels = std::make_unique<WaylandToplevels>(registry, name);
                } catch (...) {
                    self.callbackError = std::current_exception();
                }
            } else if (interfaceName == "xdg_activation_v1" && !self.activation) {
                self.activation.reset(
                    static_cast<xdg_activation_v1 *>(
                        wl_registry_bind(registry, name, &xdg_activation_v1_interface, 1)));
            } else if (interfaceName == "zxdg_decoration_manager_v1" && !self.decorationManager) {
                self.decorationManager.reset(
                    static_cast<zxdg_decoration_manager_v1 *>(
                        wl_registry_bind(registry, name, &zxdg_decoration_manager_v1_interface, 1)));
            } else if (
                interfaceName == etabli_screenshot_v1_interface.name && self.screenshotClient &&
                !self.screenshotProtocol) {
                self.screenshotProtocol.reset(
                    static_cast<etabli_screenshot_v1 *>(
                        wl_registry_bind(registry, name, &etabli_screenshot_v1_interface, 1)));
                static constexpr etabli_screenshot_v1_listener listener{
                    [](void *user, etabli_screenshot_v1 *) {
                        static_cast<WaylandWindow *>(user)->screenshotActivated = true;
                    },
                    [](void *user, etabli_screenshot_v1 *, int32_t x, int32_t y, int32_t width, int32_t height) {
                        auto &window = *static_cast<WaylandWindow *>(user);
                        try {
                            window.screenshotWindows += std::format("{},{} {}x{}\n", x, y, width, height);
                        } catch (...) {
                            window.callbackError = std::current_exception();
                        }
                    },
                    [](void *user, etabli_screenshot_v1 *) {
                        static_cast<WaylandWindow *>(user)->screenshotWindowsListed = true;
                    }};
                if (self.screenshotProtocol) {
                    etabli_screenshot_v1_add_listener(self.screenshotProtocol.get(), &listener, &self);
                }
            } else if (interfaceName == "etabli_window_actions_manager_v1" && !self.decorationActionsManager) {
                self.decorationActionsManager.reset(
                    static_cast<etabli_window_actions_manager_v1 *>(wl_registry_bind(
                        registry,
                        name,
                        &etabli_window_actions_manager_v1_interface,
                        std::min(version, 3u))));
            } else if (interfaceName == "xdg_wm_base" && !self.shell) {
                self.shell.reset(
                    static_cast<xdg_wm_base *>(wl_registry_bind(
                        registry,
                        name,
                        &xdg_wm_base_interface,
                        self.isPopup ? std::min(version, std::uint32_t{XDG_POPUP_REPOSITION_SINCE_VERSION}) : 1)));
            }
        }

        static void onToplevelConfigure(
            void *context,
            xdg_toplevel *,
            int32_t width,
            int32_t height,
            wl_array *states) {
            auto &self = *static_cast<WaylandWindow *>(context);
            const auto modes = std::span{
                static_cast<const std::uint32_t *>(states->data),
                states->size / sizeof(std::uint32_t)};
            self.maximized = std::ranges::find(modes, XDG_TOPLEVEL_STATE_MAXIMIZED) != modes.end();
            self.fullscreen = std::ranges::find(modes, XDG_TOPLEVEL_STATE_FULLSCREEN) != modes.end();
            self.pendingWidth = width > 0 ? width : self.width;
            self.pendingHeight = height > 0 ? height : self.height;
        }

        static void onSurfaceConfigure(
            void *context,
            xdg_surface *surface,
            uint32_t serial) {
            auto &self = *static_cast<WaylandWindow *>(context);
            xdg_surface_ack_configure(surface, serial);
            self.applyConfiguredSize();
        }

        void applyConfiguredSize() {
            auto &self = *this;
            try {
                const bool resized = self.width != self.pendingWidth || self.height != self.pendingHeight;
                if (!self.configured || resized) {
                    self.width = self.pendingWidth;
                    self.height = self.pendingHeight;
                    if (!self.useVulkan) {
                        self.attachBackground();
                    }
                }
                self.configured = true;
                if (resized) {
                    self.events.push({NativeWindowEvent::Type::resized, self.width, self.height});
                }
            } catch (...) {
                self.callbackError = std::current_exception();
            }
        }

        static void onClose(
            void *context,
            xdg_toplevel *) {
            auto &self = *static_cast<WaylandWindow *>(context);
            self.closeRequested = true;
            try {
                self.events.push({NativeWindowEvent::Type::closeRequested});
            } catch (...) {
                self.callbackError = std::current_exception();
            }
        }

        void attachBackground() {
            const auto size = 4LL * width * height;
            if (size > std::numeric_limits<int32_t>::max()) {
                throw std::runtime_error("Wayland window exceeds the shared memory buffer size limit");
            }
            const int fd = memfd_create("etabli-window", MFD_CLOEXEC);
            if (fd < 0) {
                throw std::runtime_error("Cannot allocate Wayland window buffer");
            }
            if (ftruncate(fd, size) != 0) {
                close(fd);
                throw std::runtime_error("Cannot size Wayland window buffer");
            }
            auto *pool = wl_shm_create_pool(shm.get(), fd, static_cast<int32_t>(size));
            close(fd);
            if (!pool) {
                throw std::runtime_error("Cannot create Wayland shared memory pool");
            }
            auto *buffer = wl_shm_pool_create_buffer(pool, 0, width, height, width * 4, WL_SHM_FORMAT_XRGB8888);
            wl_shm_pool_destroy(pool);
            if (!buffer) {
                throw std::runtime_error("Cannot create Wayland window buffer");
            }
            wl_surface_attach(surface.get(), buffer, 0, 0);
            wl_surface_damage(surface.get(), 0, 0, width, height);
            wl_surface_commit(surface.get());
            wl_buffer_destroy(buffer); // The backing store is never reused.
            if (wl_display_flush(display.get()) < 0 && errno != EAGAIN) {
                throw std::runtime_error("Cannot commit Wayland window buffer");
            }
        }
    };
}
