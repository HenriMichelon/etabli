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

export module etabli.ui.core:window;

import std;
import etabli.web_link;

import :fwd;
import :native_window;
import :style;
import :widget;

import etabli.context;
import etabli.event_manager;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
import etabli.resources.font;
import etabli.ui.alignment;

export namespace etabli::ui {

    /**
     * A virtual UI Window displayed inside a rendering Window.
     */
    class Window : public UniqueResource, public std::enable_shared_from_this<Window> {
    public:
        /**
         * Which Window borders can be used to resize the Window.
         */
        enum ResizeableBorder {
            RESIZEABLE_NONE = 0b0000,   //! No resizing
            RESIZEABLE_LEFT = 0b0001,   //! Left border resizable
            RESIZEABLE_RIGHT = 0b0010,  //! Right border resizable
            RESIZEABLE_TOP = 0b0100,    //! Top border resizable
            RESIZEABLE_BOTTOM = 0b1000, //! Bottom border resizable
        };

        /**
         * Creates a virtual UI window with a given position & size.
         * @param rect The initial rectangle (position and size).
         */
        Window(
            const Rect &rect,
            const std::string &name = {});

        ~Window() override = default;

        bool isAttached() const { return nativeWindow != nullptr; }

        /**
         * Sets the borders that can be used to resize the Window.
         * @param borders Bitmask of ResizeableBorder.
         */
        void setResizeableBorders(const uint32 borders) { resizeableBorders = borders; }

        /**
         * Returns the borders that can be used to resize the Window.
         * @return Bitmask of ResizeableBorder.
         */
        auto getResizeableBorders() const { return resizeableBorders; }

        /**
         * Drawing layer of the widgets of a modal Window.
         */
        static constexpr uint32 MODAL_LAYER{2};

        /**
         * Returns `true` if the Window blocks the input events of all the other Windows.
         */
        auto isModal() const { return modal; }

        /** Optional name for lookup within the native window. */
        const std::string &getName() const;

        void setName(const std::string &name);

        /**
         * Makes the Window block the input events of all the other Windows.
         */
        void setModal(bool modal);

        /**
         * Returns the current style.
         */
        Style &getStyle() const;

        /**
         * Sets the current style layout.
         */
        void setStyle(const std::shared_ptr<Style> &style);

        /**
         * Copies the style, the font & the font scale of another Window.
         */
        void inheritStyle(const Window &other);

        /**
         * Returns the root widget.
         *
         * This is the widget that covers the entire Window and is the parent
         * of all the widgets in the Window.
         */
        Widget &getWidget() const;

        /**
         * Sets the root widget with optional resource string.
         *
         * @param child Child widget to set as root.
         * @param resources Resource string for the root widget.
         * @param padding Padding for the root widget
         */
        void setWidget(
            std::shared_ptr<Widget> child = nullptr,
            const std::string &resources = "",
            float padding = 0);

        /**
         * Creates & adds a child widget using a resource string.
         * @tparam T The type of the widget to create.
         * @tparam Args The types of the arguments to pass to the widget constructor.
         * @param resource Resource string.
         * @param alignment Placement alignment.
         * @param args Arguments to pass to the widget constructor.
         * @return Shared pointer to the created widget.
         */
        template <
            typename T,
            typename... Args>
        std::shared_ptr<T> create(
            const std::string &resource,
            const Alignment alignment,
            Args &&...args) {
            return add(std::make_shared<T>(std::forward<Args>(args)...), alignment, resource);
        }

        /**
         * Creates & adds a child widget.
         * @tparam T The type of the widget to create.
         * @tparam Args The types of the arguments to pass to the widget constructor.
         * @param alignment Placement alignment.
         * @param args Arguments to pass to the widget constructor.
         * @return Shared pointer to the created widget.
         */
        template <
            typename T,
            typename... Args>
        std::shared_ptr<T> create(
            const Alignment alignment,
            Args &&...args) {
            return add(std::make_shared<T>(std::forward<Args>(args)...), alignment);
        }

        /**
         * Adds a child widget.
         *
         * Children widgets will be destroyed on parent destruction.
         * @tparam T The type of the widget to add.
         * @param child Child widget to add.
         * @param alignment Placement alignment.
         * @param resource Resource string.
         * @param overlap Overlap widget on top of other widgets.
         * @return Shared pointer to the added widget.
         */
        template <typename T>
        std::shared_ptr<T> add(
            const std::shared_ptr<T> &child,
            const Alignment alignment,
            const std::string &resource = "",
            const bool overlap = false) const {
            return getWidget().add(child, alignment, resource, overlap);
        }

        /**
         * Removes a child widget.
         */
        void remove(const std::shared_ptr<Widget> &child) const { getWidget().remove(child); }

        /**
         * Changes the focus to a specific widget.
         */
        void setFocusedWidget(const std::shared_ptr<Widget> &widget);

        /**
         * Removes the focus from the currently focused widget, if any.
         */
        void clearFocusedWidget();

        /**
         * Returns the currently focused widget, nullptr if none.
         */
        const auto &getFocusedWidget() const { return focusedWidget; }

        virtual bool shouldFocusFirstWidgetOnRestore() const { return true; }

        /**
         * Moves the keyboard focus to the next focusable widget.
         * @return True if a focusable widget was found.
         */
        bool focusNextWidget() const;

        /**
         * Moves the keyboard focus to the previous focusable widge.
         * @return True if a focusable widget was found.
         */
        bool focusPreviousWidget() const;

        /**
         * Returns the width of the client area.
         */
        auto getWidth() const { return rect.width; }

        /**
         * Returns the height of the client area.
         */
        auto getHeight() const { return rect.height; }

        /**
         * Sets the client area position & size.
         */
        void setRect(const Rect &newRect);

        /**
         * Sets the width of the client area.
         */
        void setWidth(float width);

        /**
         * Sets the height of the client area.
         */
        void setHeight(float height);

        /**
         * Sets the position of the Window, bottom-left.
         */
        void setPos(
            float x,
            float y);

        /**
         * Sets the position of the Window, bottom-left.
         */
        void setPos(const Point2D &pos);

        /**
         * Returns the X position of the Window, bottom-left.
         */
        float getX() const { return rect.x; }

        /**
         * Returns the Y position of the Window, bottom-left.
         */
        float getY() const { return rect.y; }

        /**
         * Sets the X position of the Window, bottom-left.
         */
        void setX(float x);

        /**
         * Sets the Y position of the Window, bottom-left.
         */
        void setY(float y);

        /**
         * Returns the size & position of the widget.
         */
        const auto &getRect() const { return rect; }

        /**
         * Returns the aspect ratio (width / height) of the Window client area.
         */
        float getAspectRatio() const;

        /**
         * Returns true if Window is currently visible.
         */
        auto isVisible() const { return visible; }

        /**
         * Sets the Window visibility.
         *
         * The change will be effective at the start of the next frame.
         */
        void setVisible(bool isVisible);

        /**
         * Hides the Window.
         *
         * The change will be effective at the start of the next frame.
         * It needs to be called before adding the Window to the manager if you want the Window to be hidden at
         * startup.
         */
        void hide();

        /**
         * Shows the Window.
         *
         * The change will be effective at the start of the next frame.
         */
        void show();

        /**
         * Sets the alpha value for transparency.
         */
        void setTransparency(float alpha);

        /**
         * Event called after the Window have been attached to a NativeWindow
         */
        virtual void onAttach() {}

        /**
         * Event called before the Window will be detached to the NativeWindow
         */
        virtual void onDetach() {}

        /**
         * Event called when (before) the native window need to show the Window.
         */
        virtual void onShow() {}

        /**
         * Event called when (after) the native window need to hide the Window.
         */
        virtual void onHide() {}

        /**
         * Event called after a size change.
         */
        virtual void onResize() {}

        /**
         * Event called after a position change.
         */
        virtual void onMove() {}

        /**
         * Event called when a key was pressed.
         * @param key The key pressed.
         * @return True if event was handled.
         */
        virtual bool onKeyDown(KeyCode key) { return false; }
        virtual bool onShortcutKey(const Key &key) { return false; }

        /**
         * Event called on user input
         */
        virtual bool onTextInput(const std::string &text) { return false; }
        virtual void onUnhandledTextInput(const std::string &) {}

        /**
         * Event called when a key was released.
         * @param key The key released.
         * @return True if event was handled.
         */
        virtual bool onKeyUp(KeyCode key) { return false; }

        virtual bool onMouseWheel(
            float x,
            float y,
            bool upward) {
            return false;
        }

        virtual void onPointerClick(
            float x,
            float y) {}

        /**
         * Event called when a mouse button was pressed inside the Window.
         * @param button The mouse button.
         * @param x Mouse X coordinate.
         * @param y Mouse Y coordinate.
         * @return True if event was handled.
         */
        virtual bool onMouseDown(
            MouseButton button,
            float x,
            float y) {
            return false;
        }

        /**
         * Event called when a mouse button was released inside the Window.
         * @param button The mouse button.
         * @param x Mouse X coordinate.
         * @param y Mouse Y coordinate.
         * @return True if event was handled.
         */
        virtual bool onMouseUp(
            MouseButton button,
            float x,
            float y) {
            return false;
        }

        /**
         * Event called when the mouse is moved above the Window client area.
         * @param buttonsState State of mouse buttons.
         * @param x Mouse X coordinate.
         * @param y Mouse Y coordinate.
         * @return True if event was handled.
         */
        virtual bool onMouseMove(
            uint32 buttonsState,
            float x,
            float y) {
            return false;
        }

        virtual void onPointerMove(
            float x,
            float y) {}
        virtual void onPointerLeave() {}

        /**
         * Event called when the Window got the keyboard focus.
         */
        virtual void onGotFocus() {}

        /**
         * Event called when the Window lost the keyboard focus.
         */
        virtual void onLostFocus() {}

        /**
         * Sets the minimum size of the Window (default to {2.0f, 2.0f}).
         */
        void setMinimumSize(
            float width,
            float height);

        /**
         * Sets the maximum size of the Window (default to VECTOR_SCALE).
         */
        void setMaximumSize(
            float width,
            float height);

        /**
         * Returns the minimum width of the Window.
         */
        auto getMinimumWidth() const { return minWidth; }

        /**
         * Returns the minimum height of the Window.
         */
        auto getMinimumHeight() const { return minHeight; }

        /**
         * Returns the maximum width of the Window.
         */
        auto getMaximumWidth() const { return maxWidth; }

        /**
         * Returns the maximum height of the Window.
         */
        auto getMaximumHeight() const { return maxHeight; }

        /**
         * Returns the default font loaded at startup.
         */
        std::shared_ptr<Font> getFont() const;

        /**
         * Sets the default font.
         */
        void setFont(const std::shared_ptr<Font> &font);

        /**
         * Returns the default font scale.
         */
        float getFontScale() const;

        /**
         * Sets the default font scale.
         */
        void setFontScale(float fontScale);

        /**
         * Forces a full redraw of the Window on the next frame.
         */
        void refresh() const;

        /**
         * Attach the window to a native window
         */
        void attach(NativeWindow *nativeWindow);

        /**
         * Remove the window from the currently attached native window and destroy it.
         */
        void close();
        bool isClosing() const { return closing; }

        /**
         * Returns the 2D renderer associated with this Window.
         */
        Vector2DRenderer &getRenderer() const;

        NativeWindow &getNativeWindow() const;

        /** Subscribe to an untargeted queued event, until unsubscribed or destroyed. */
        template <
            typename Payload,
            typename Function>
        unique_id subscribe(
            const Event<Payload> &type,
            unique_id target,
            Function function) {
            return eventHandlers.subscribe(type, target, function);
        }

        /** Subscribe to an untargeted queued event, until unsubscribed or destroyed. */
        template <
            typename Payload,
            typename Function>
        unique_id subscribe(
            const Event<Payload> &type,
            Function function) {
            return eventHandlers.subscribe(type, function);
        }

        /** Subscribe to a synchronous signal, until unsubscribed or destroyed. */
        template <
            typename Payload,
            typename Function>
        unique_id subscribe(
            const Signal<Payload> &type,
            Function function) {
            return eventHandlers.subscribe(type, function);
        }

        /**
         * Unsubscribe a registered event subscriber
         */
        void unsubscribe(unique_id id);

        virtual void _eventAttach();
        virtual std::vector<std::filesystem::path> getFileDragPaths(
            float,
            float) const {
            return {};
        }
        virtual bool dropWebLink(
            const WebLink *,
            float,
            float) {
            return false;
        }
        virtual std::any getDragPayload(
            float,
            float) const {
            return {};
        }
        virtual bool dropPayload(
            const std::any &,
            float,
            float,
            bool) {
            return false;
        }
        virtual std::optional<MouseCursor> getAcceptedDropCursor() const { return std::nullopt; }
        virtual float getFileDragThreshold() const { return 0.0f; }
        virtual bool dropFiles(
            const std::vector<std::filesystem::path> &,
            float,
            float,
            bool,
            bool) {
            return false;
        }

    private:
        std::string name;
        Rect rect;
        float minWidth{2.0f};
        float minHeight{2.0f};
        float maxWidth{VECTOR_2D_SCREEN_SIZE};
        float maxHeight{VECTOR_2D_SCREEN_SIZE};
        std::shared_ptr<Style> style;
        std::shared_ptr<Widget> rootWidget;
        std::shared_ptr<Widget> focusedWidget;
        float transparency{1.0};
        uint32 resizeableBorders{RESIZEABLE_NONE};
        NativeWindow *nativeWindow{nullptr};
        bool visibilityChanged{false};
        bool visible{true};
        bool visibilityChangedTo{false};
        bool closing{false};
        bool modal{false};
        std::shared_ptr<Font> font;
        std::shared_ptr<Font> defaultFont;
        float fontScale{0.0f};
        EventSubscriptions eventHandlers;

        friend class etabli::NativeWindow;

        uint32 draw(uint32 layer);

        void clearMouseHover();

        bool cycleFocus(bool forward) const;

        bool isVisibilityChanged() const { return visibilityChanged; }

        void commitVisibility() {
            visible = visibilityChangedTo;
            visibilityChanged = false;
        }

        void _eventDetach();

        void _eventShow();

        void _eventAspectRatioChanged() const;

        void _eventFontChanged() const;

        void _eventResize();

        void _eventMove();

        void _eventHide();

        bool _eventKeyDown(const Key &key);

        bool _eventKeyUp(KeyCode);

        bool _eventTextInput(const std::string &text);

        bool _eventMouseDown(
            MouseButton,
            float,
            float);

        bool _eventMouseUp(
            MouseButton,
            float,
            float);

        bool _eventMouseMove(
            uint32,
            float,
            float);

        void _eventGotFocus();

        void _eventLostFocus();
    };
}
