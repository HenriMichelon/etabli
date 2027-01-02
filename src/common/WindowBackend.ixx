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

export module etabli.window_backend;

import std;
import etabli.web_link;
export import etabli.window_event;
import etabli.window_handles;

export namespace etabli {
    enum class NativeWindowRole {
        TOPLEVEL,
        DESKTOP,
        TOP_BAR,
        POPUP,
    };

    enum class SessionLockResult {
        LOCKED,
        REJECTED,
        COMPOSITOR_UNAVAILABLE,
        CONNECTION_FAILED,
        NO_RESPONSE,
        LOCKER_UNAVAILABLE,
        SURFACE_UNAVAILABLE,
        PRESENTATION_TIMEOUT,
        RENDER_FAILED,
        LOCKER_DISCONNECTED,
    };

    enum class WindowDecorationAction {
        preferences = 0,
        zoom = 1,
        toggleView = 2,
    };

    using WindowDecorationHandler = std::function<void(WindowDecorationAction, int)>;

    struct SessionToplevel {
        std::uint64_t id{};
        std::string title;
        std::string appId;
        bool active{};

        bool operator==(const SessionToplevel &) const = default;
    };

    struct WindowPosition {
        int x{};
        int y{};
    };

    struct NativeWindowEvent {
        enum class Type {
            closeRequested,
            resized,
            storageChanged,
            keyPressed,
            keyReleased,
            textInput,
            mouseMoved,
            mouseButtonPressed,
            mouseButtonReleased,
            mouseScrolled,
            fileDragMotion,
            fileDragDrop,
            fileDragCancelled
        };
        Type type;
        int width = 0;
        int height = 0;
        Key key{};
        Mouse mouse{};
        std::string text;
    };

    class WindowBackend {
    public:
        virtual ~WindowBackend() = default;
        virtual std::optional<NativeWindowEvent> nextEvent(bool wait) = 0;
        virtual WindowHandles handles() const = 0;
        virtual std::uint32_t getLastInputTimestamp() const { return 0; }
        virtual std::optional<std::uint64_t> getSessionToplevelRevision() const { return std::nullopt; }
        virtual std::vector<SessionToplevel> getSessionToplevels() const { return {}; }
        virtual void activateSessionToplevel(std::uint64_t) {}
        virtual void setBarAtBottom(bool) {}
        virtual void resizePopup(WindowSize) {}
        virtual bool isFrameReady() const { return true; }
        virtual void requestNextFrame() {}
        virtual void activateFrom(WindowBackend &) {}
        virtual void setTitle(const std::string &title) = 0;
        virtual bool setDecorationActions(
            bool,
            WindowDecorationHandler) {
            return false;
        }
        virtual void updateDecorationListView(bool) {}
        virtual void updateDecorationSummary(const std::string &) {}
        virtual bool canResizeFromBottomRight() const { return false; }
        virtual bool beginResizeFromBottomRight() { return false; }
        virtual std::optional<WindowPosition> getNormalPosition() const { return std::nullopt; }
        virtual bool isMaximized() const { return false; }
        virtual std::optional<WindowSize> getConfiguredSize() const { return std::nullopt; }
        virtual void requestClipboardText(std::function<void(std::string)> receive) = 0;
        virtual void setClipboardText(const std::string &text) = 0;
        virtual void setMouseCursor(MouseCursor cursor) = 0;
        virtual void setWebLinkDropHandler(WebLinkDropHandler) {}
        virtual bool startFileDrag(bool) { return false; }
        virtual void updateFileDrop(
            bool,
            bool,
            bool,
            std::optional<MouseCursor>) {}

        void setCursorSet(const std::string &name) {
            if (cursorSet != name) {
                cursorSet = name;
                setMouseCursor(mouseCursor);
            }
        }

    protected:
        std::queue<NativeWindowEvent> events;
        std::string cursorSet;
        MouseCursor mouseCursor = MouseCursor::arrow;

        void queueTextInput(char32_t symbol) {
            if (symbol < 0x20 || symbol == 0x7f || symbol > 0x10ffff || (symbol >= 0xd800 && symbol <= 0xdfff)) {
                return;
            }
            std::string text;
            if (symbol < 0x80) {
                text.push_back(static_cast<char>(symbol));
            } else {
                const auto bytes = symbol <= 0x7ff ? 2 : symbol <= 0xffff ? 3 : 4;
                constexpr char32_t prefix[]{0, 0, 0xc0, 0xe0, 0xf0};
                text.push_back(static_cast<char>(prefix[bytes] | (symbol >> (6 * (bytes - 1)))));
                for (auto index = bytes - 2; index >= 0; --index) {
                    text.push_back(static_cast<char>(0x80 | ((symbol >> (6 * index)) & 0x3f)));
                }
            }
            events.push({.type = NativeWindowEvent::Type::textInput, .text = std::move(text)});
        }

        std::optional<NativeWindowEvent> takeEvent() {
            if (events.empty()) {
                return std::nullopt;
            }
            const auto event = events.front();
            events.pop();
            return event;
        }
    };
}
