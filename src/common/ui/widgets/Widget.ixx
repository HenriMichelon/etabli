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

export module etabli.ui.core:widget;

import :fwd;
import :native_window;

import etabli.context;
import etabli.event_manager;
import std;
import etabli.geometry_2d;
import etabli.window_event;
import etabli.types;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
export import etabli.resources.font;
import etabli.ui.alignment;
import etabli.ui.uiresource;

export namespace etabli::ui {

    /**
     * Base class for all UI widgets.
     */
    class Widget : public UniqueResource, public std::enable_shared_from_this<Widget> {
    public:
        /**
         * Widget type enumeration.
         */
        enum Type {
            //! transparent widget
            WIDGET,
            //! rectangular widget with only a background
            PANEL,
            //! rectangular widget with a border and a background
            BOX,
            //! %A horizontal or vertical line
            LINE,
            //! %A box with a title
            FRAME,
            //! %A push button
            BUTTON,
            //! %A two states button
            TOGGLEBUTTON,
            //! %A two states button drawn with two circles
            RADIOBUTTON,
            //! %A two states box drawn with a check mark
            CHECKBOX,
            //! %A check mark
            CHECKMARK,
            //! %A cross mark
            CROSSMARK,
            //! %An arrow head
            ARROW,
            //! %A single line of text
            TEXT,
            //! An editable single line of text
            TEXTEDIT,
            //! %A word-wrapped read-only text with BBCode markup
            RICHTEXTAREA,
            //! %A scroll bar. with min, max & pos
            SCROLLBAR,
            //! %A value selected by dragging a grip along a track
            SLIDER,
            //! %A graduated numeric selector
            RULER,
            //! %A value selected along a gradient of colors
            COLORSLIDER,
            //! %A disc selecting the hue & the saturation of a color
            COLORWHEEL,
            //! %A value selected by rotating a disc
            KNOB,
            //! Tree of Widget
            TREEVIEW,
            //! 2D Image
            IMAGE,
            //! popup panel at fixed (x, y) coordinates, drawn on top of siblings
            POPUP,
            //! %A list of widgets (abstract container)
            LIST,
            //! %A scrollable list with a selection highlight
            LISTBOX,
            //! Selection highlight rectangle (internal to LISTBOX)
            SELECTION,
            //! %A progress bar with min, max & value
            PROGRESSBAR,
            //! %A scrollable container (horizontal & vertical)
            SCROLLCONTAINER,
            //! %A vertical list of text items separated in groups
            MENU,
            //! %A menu with a background panel
            MENUPANEL,
            //! %A menu with a background box
            MENUBOX,
            //! %A horizontal bar of tabs
            TABBAR,
            //! %A container displaying one widget at a time, selected with a bar of tabs
            TABCONTAINER,
            //! %A modal dialog box centered above its parent
            DIALOG,
            //! %A container folding & unfolding its content with a clickable title bar
            FOLDABLECONTAINER,
            //! %A color selector with one slider per component
            COLORPICKER,
            //! %A button displaying a color, opening a dialog to change it
            COLORPICKERBUTTON,
            //! %A numeric value with two buttons incrementing & decrementing it
            SPINBOX,
            //! %A column of two buttons incrementing & decrementing a value
            SPINBUTTONS,
            //! %A 2D image fitted into the widget rectangle
            ICONIMAGE,
            //! %An SVG shape fitted into the widget rectangle
            ICONSVG,
            //! %A button displaying the selected item of a list, opening a popup list
            DROPDOWNLIST,
            //! %A popup displaying a short help text near a position
            TOOLTIP,
            //! %A cell of a Grid
            GRIDCELL,
            //! %A grid of GridCell with resizable rows and columns and spanning cells
            GRID,
            //! %A Grid with sortable and resizable column headers
            TABLE,
            //! Modal radial selector containing 2 to 8 widgets
            RADIALPIEMENU,
            //! %A text editor for float and double numbers
            NUMBEREDIT,
        };

        /**
         * Creates a widget of a particular type.
         * @param type The type of the widget.
         */
        Widget(Type type = WIDGET);

        ~Widget() override;

        /**
         * Returns the type of the widget.
         */
        Type getType() const;

        /**
         * Returns true if the widget is visible.
         */
        bool isVisible() const;

        /**
         * Shows or hides the widget.
         */
        void setVisible(bool show = true);

        /**
         * Returns true if the widget is reactive to user action (mouse & keyboard).
         */
        bool isEnabled() const;

        /**
         * Enables or disables widget reactions to input events.
         */
        void setEnabled(bool isEnabled = true);

        /**
         * Moves the widget to a particular position.
         */
        virtual void setPos(
            float x,
            float y);

        /**
         * Returns the width of the widget, in pixels.
         */
        float getWidth() const { return rect.width; }

        /**
         * Returns the height of the widget, in pixels.
         */
        float getHeight() const { return rect.height; }

        /**
         * Returns the width requested with setSize(), in pixels, before any layout adjustment,
         * or the current width if no width was requested.
         */
        float getRequestedWidth() const { return requestedWidth > 0 ? requestedWidth : rect.width; }

        /**
         * Returns the height requested with setSize(), in pixels, before any layout adjustment,
         * or the current height if no height was requested.
         */
        float getRequestedHeight() const { return requestedHeight > 0 ? requestedHeight : rect.height; }

        /**
         * Resizes the widget, in pixels.
         */
        virtual void setSize(
            float width,
            float height);

        /**
         * Resizes the widget width, in pixels.
         */
        void setWidth(const float width) { setSize(width, getHeight()); }

        /**
         * Resizes the widget height, in pixels.
         */
        void setHeight(const float height) { setSize(getWidth(), height); }

        /**
         * Returns the size & the position of the widget.
         */
        const Rect &getRect() const;

        /**
         * Returns the size & the position of the widget in screen coordinates.
         */
        Rect getScreenRect() const;

        /**
         * Changes the size & position of the widget.
         */
        void setRect(
            float x,
            float y,
            float width,
            float height);

        /**
         * Changes the size & position of the widget.
         */
        void setRect(const Rect &rect);

        float getAspectRatio() const;

        /**
         * Returns the current widget placement.
         */
        Alignment getAlignment() const;

        /**
         * Sets the widget placement.
         *
         * Calling this method involves redrawing the parent widget &
         * resizing all the children widgets.
         */
        void setAlignment(Alignment alignment);

        /** Sets the inherited layout and paragraph direction. */
        void setLayoutDirection(TextDirection direction);

        /** Returns the direction override (AUTO means inherit). */
        TextDirection getLayoutDirection() const { return layoutDirection; }

        /** Returns the resolved LTR or RTL direction. */
        TextDirection getEffectiveLayoutDirection() const;

        /**
         * Returns the current font of the widget.
         */
        std::shared_ptr<Font> getFont() const;

        /**
         * Sets the current font of the widget.
         */
        void setFont(const std::shared_ptr<Font> &font);

        /**
         * Returns the font scale.
         */
        float getFontScale() const;

        /**
         * Sets the font scale.
         */
        virtual void setFontScale(float fontScale);

        /**
         * Returns true if the widget has keyboard focus.
         */
        bool isFocused() const;

        /**
         * Returns true if the widget accepts the keyboard focus.
         */
        bool isFocusable() const { return allowFocus; }
        bool isMouseMoveOnFocus() const { return mouseMoveOnFocus; }
        void setFocusChildrenOnBackgroundClick(bool enabled) { focusChildrenOnBackgroundClick = enabled; }

        /**
         * Returns true if the widget is part of the focus cycle.
         */
        bool isTabStop() const { return tabStop; }

        /**
         * Includes or excludes the widget from the focus cycle.
         */
        void setTabStop(const bool tabStop) { this->tabStop = tabStop; }

        /**
         * Returns the parent widget, or nullptr.
         */
        Widget *getParent() const { return parent; }

        void setOverlap(const bool overlap) { this->overlap = overlap; }

        /**
         * Creates & adds a child widget using a resource string.
         * @tparam T The type of the widget to create.
         * @tparam Args The types of the arguments to pass to the widget constructor.
         * @param resource The resource string defining the widget style or properties.
         * @param alignment The alignment of the child widget.
         * @param args The arguments to pass to the widget constructor.
         * @return A shared pointer to the created widget.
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
         * @param alignment The alignment of the child widget.
         * @param args The arguments to pass to the widget constructor.
         * @return A shared pointer to the created widget.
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
         * @param overlap Overlap widget on top of or under other widgets.
         * @return A shared pointer to the added widget.
         */
        template <typename T>
        std::shared_ptr<T> add(
            std::shared_ptr<T> child,
            const Alignment alignment = Alignment::NONE,
            const std::string &resource = "",
            const bool overlap = false) {
            insertChild(children.end(), child, alignment, resource, overlap);
            return child;
        }

        /**
         * Adds a child popup widget.
         *
         * Children widgets will be destroyed on parent destruction.
         * @tparam T The type of the widget to add.
         * @param child Child widget to add.
         * @param resource Resource string.
         * @return A shared pointer to the added widget.
         */
        template <typename T>
        std::shared_ptr<T> addPopup(
            std::shared_ptr<T> child,
            const std::string &resource = "") {
            return add(std::move(child), Alignment::NONE, resource, true);
        }
        /**
         * Adds a child widget just after another child, instead of at the end.
         *
         * @tparam T The type of the widget to add.
         * @param child Child widget to add.
         * @param after Child widget to add it after, nullptr to add it first.
         * @param alignment Placement alignment.
         * @param resource Resource string.
         * @param overlap Overlap widget on top of other widgets.
         * @return A shared pointer to the added widget.
         */
        template <typename T>
        std::shared_ptr<T> addAfter(
            std::shared_ptr<T> child,
            const std::shared_ptr<Widget> &after,
            const Alignment alignment,
            const std::string &resource = "",
            const bool overlap = false) {
            auto position = children.begin();
            if (after) {
                position = std::ranges::find(children, after);
                if (position != children.end()) {
                    ++position;
                }
            }
            insertChild(position, child, alignment, resource, overlap);
            return child;
        }

        /**
         * Removes a child widget.
         */
        virtual void remove(const std::shared_ptr<Widget> &child);

        /**
         * Removes all children widgets recursively.
         */
        virtual void removeAll();

        /**
         * Changes children padding (space between children).
         */
        void setPadding(float padding);

        /**
         * Returns current children padding.
         */
        float getPadding() const;

        /**
         * Returns vertical border size.
         */
        float getVBorder() const;

        /**
         * Returns horizontal border size.
         */
        float getHBorder() const;

        /**
         * Sets vertical border size.
         */
        void setVBorder(float size);

        /**
         * Sets horizontal border size.
         */
        void setHBorder(float size);

        /**
         * Returns false if the background is transparent.
         */
        bool isDrawBackground() const;

        /**
         * Sets whether to draw the widget background.
         */
        void setDrawBackground(bool drawBackground);

        /**
         * Returns true if the widget is currently pushed (e.g. mouse button down).
         */
        bool isPushed() const;

        /**
         * Returns true if the widget is currently pointed by the mouse.
         */
        bool isPointed() const;

        /**
         * Returns true if the widget is freezed (not responding to events).
         */
        bool isFreezed() const;

        /**
         * Returns true if the widget should redraw on mouse events.
         */
        bool isRedrawOnMouseEvent() const;

        /**
         * Returns true if the widget is overlapping other widgets.
         */
        bool isOverlapping() const { return overlap; }

        /**
         * Returns the rectangle enclosing all children.
         */
        Rect getChildrenRect() const;

        /**
         * Sets whether the widget is freezed.
         */
        void setFreezed(const bool f) { freezed = f; }

        /**
         * Sets whether the widget is pushed.
         */
        void setPushed(const bool p) { pushed = p; }

        /**
         * Force a refresh of the entire widget.
         */
        void refresh();

        /**
         * Changes widget resources.
         */
        void setResource(std::shared_ptr<UIResource> res);

        /**
         * Returns the user defined group index.
         */
        uint32 getGroupIndex() const;

        /**
         * Sets the user defined group index.
         */
        void setGroupIndex(int32 index);

        /**
         * Returns the user data.
         */
        template <typename T> T getUserData() const { return std::any_cast<T>(userData); }

        /**
         * Returns the user data.
         */
        template <typename T> std::shared_ptr<T> getPointerUserData() const {
            return std::any_cast<std::shared_ptr<T>>(userData);
        }

        /**
         * Returns the user data, without casting.
         */
        const std::any &getUserData() const { return userData; }

        /**
         * Sets user data.
         */
        void setUserData(const std::any &data);

        /**
         * Returns the transparency alpha value.
         */
        float getTransparency() const { return transparency; }

        /**
         * Changes the transparency alpha value.
         */
        void setTransparency(float alpha);

        /**
         * Resizes children widgets.
         */
        void resizeChildren();

        /**
         * Returns the horizontal children scroll offset (subtracted from child positions).
         */
        float getChildrenOffsetX() const { return childrenOffsetX; }

        /**
         * Returns the vertical children scroll offset (subtracted from child positions).
         */
        float getChildrenOffsetY() const { return childrenOffsetY; }

        /**
         * Sets the children scroll offset. Children are laid out by resizeChildren()
         * starting from the client rect minus this offset, enabling scrollable content.
         * Default is (0, 0): no effect.
         */
        void setChildrenOffset(
            float x,
            float y);

        /**
         * Requests keyboard focus for this widget.
         * @param focus True to request focus, false to release it.
         * @return Shared pointer to this widget.
         */
        std::shared_ptr<Widget> setFocus(bool focus = true);

        /**
         * Event called when this widget in attached to a Window.
         */
        virtual void onAttach() {}

        /**
         * Event called before Widget is detached from its parent.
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
        virtual bool onShortcutKey(
            const Key &key,
            const Widget &focusedWidget) {
            return false;
        }

        /**
         * Event called on user input
         */
        virtual bool onTextInput(const std::string &text) { return false; }

        /**
         * Event called when a key was released.
         * @param key The key released.
         * @return True if event was handled.
         */
        virtual bool onKeyUp(KeyCode key) { return false; }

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

        virtual void onMouseLeave() {}

        virtual void onDisable() {}

        virtual void onEnable() {}

        /**
         * Event called when the Window got the keyboard focus.
         */
        virtual void onGotFocus() {}

        /**
         * Event called when the Window lost the keyboard focus.
         */
        virtual void onLostFocus() {}

        /**
         * Returns true if the widget consumes mouse events (prevents propagation to parent).
         */
        bool getConsumeMouseEvent() const { return consumeMouseEvent; }

        /**
         * Sets whether mouse events are consumed by this widget (preventing propagation to parent).
         */
        void setConsumeMouseEvent(const bool consumeMouseEvent) { this->consumeMouseEvent = consumeMouseEvent; }

        /**
         * Returns the list of direct children
         */
        const std::list<std::shared_ptr<Widget>> &getChildren() const { return children; }

        const std::string &getName() const;

        void setName(const std::string &name);

        template <typename T = Widget> std::shared_ptr<T> getChild(const std::string &name) const {
            if (name.empty()) return nullptr;
            for (const auto &child : getChildren()) {
                if (child->getName() == name) return std::dynamic_pointer_cast<T>(child);
            }
            return nullptr;
        }

        template <typename T = Widget> std::shared_ptr<T> getChildByPath(const std::string &path) const {
            const auto separator = path.find('/');
            if (separator == std::string::npos) return getChild<T>(path);
            const auto child = getChild(path.substr(0, separator));
            if (!child) return nullptr;
            return child->getChildByPath<T>(path.substr(separator + 1));
        }

        bool hasChildren() const { return !children.empty(); }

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

        /** Raw attach event, see onAttach */
        virtual void eventAttach();

        /** Raw detach event, see onDetach */
        virtual void eventDetach();

        /** Raw show event, see onShow */
        virtual void eventShow();

        /** Raw aspect ratio event, see onAspectRatiorChanged */
        virtual void eventAspectRatioChanged();

        /** Raw hide event, see onHide */
        virtual void eventHide();

        /** Raw enable event, see onEnable */
        virtual void eventEnable();

        /** Raw disable event, see onDisable */
        virtual void eventDisable();

        /** Raw move event, see onMove */
        virtual void eventMove(
            float x,
            float y);

        /** Raw resize event, see onResize */
        virtual void eventResize();

        /** Raw text input event, see onTextInput */
        virtual bool eventTextInput(const std::string &text);

        /** Raw key down event, see onKeyDown */
        virtual bool eventKeyDown(KeyCode key);

        /** Raw key up event, see onKeyUp */
        virtual bool eventKeyUp(KeyCode key);

        /** Raw mouse down event, see onMouseDown */
        virtual bool eventMouseDown(
            MouseButton button,
            float x,
            float y);

        /** Raw mouse up event, see onMouseUp */
        virtual bool eventMouseUp(
            MouseButton button,
            float x,
            float y);

        /** Raw mouse move event, see onMouseMove */
        virtual bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y);

        /** Raw mouse leave event, see onMouseLeave */
        virtual void eventMouseLeave();

        /** Raw focus event, see onGotFocus */
        virtual void eventGotFocus();

        /** Raw focus event, see onLostFocus */
        virtual void eventLostFocus();

        bool isAttached() const { return window != nullptr; }

        Window &getWindow() const;

        Style &getStyle() const;

        Vector2DRenderer &getRenderer() const;

        NativeWindow &getNativeWindow() const;

        bool isCustomDraw() const { return customDraw; }

        virtual void draw(
            UIResource &resources,
            Vector2DRenderer &renderer,
            bool stage) const {}

        virtual std::list<std::shared_ptr<Widget>> &_getChildren() { return children; }

        void _setRedrawOnMouseEvent(const bool r) { redrawOnMouseEvent = r; }

        void _setMoveChildrenOnPush(const bool r) { moveChildrenOnPush = r; }

        void _setScrollChildren(const bool s) { scrollChildren = s; }

        void skipInvisibleChildren(const bool s) { skipInvisibleChildrenEnabled = s; }

        bool includesChildInLayout(const Widget &child) const;

    protected:
        const Type type;
        Rect rect;
        float requestedWidth{0};
        float requestedHeight{0};
        float hborder{0};
        float vborder{0};
        float padding{0};
        bool consumeMouseEvent{false};
        bool overlap{false};
        bool focused{false};
        bool allowFocus{false};
        bool focusChildrenOnBackgroundClick{true};
        bool tabStop{true};
        bool allowChildren{true};
        bool drawBackground{true};
        bool moveChildrenOnPush{false};
        bool scrollChildren{false};
        bool skipInvisibleChildrenEnabled{false};
        bool redrawOnMouseEvent{false};
        bool redrawOnMouseMove{false};
        bool customDraw{false};
        float transparency{1.0f};
        Widget *parent{nullptr};
        Alignment alignment{Alignment::NONE};
        TextDirection layoutDirection{TextDirection::AUTO};
        std::shared_ptr<UIResource> resource;
        std::string name;
        std::list<std::shared_ptr<Widget>> children;
        bool mouseMoveOnFocus{false};
        float childrenOffsetX{0};
        float childrenOffsetY{0};

        friend class Window;

        virtual void _init(
            Widget &child,
            Alignment alignment,
            const std::string &res,
            bool overlap);

    private:
        bool pushed{false};
        void clearMouseHover();
        bool pointed{false};
        bool freezed{true};
        bool enabled{true};
        bool visible{true};
        bool dirty{true};
        uint32 drawingLayer{0};
        std::any userData;
        int32 groupIndex{0};
        Rect childrenRect;
        std::shared_ptr<Font> font{nullptr};
        unique_id drawingSession{INVALID_ID};
        unique_id overlayDrawingSession{INVALID_ID};
        EventSubscriptions eventHandlers;
        float fontScale{0.0f};
        Window *window{nullptr};
        Style *style{nullptr};
        std::string pendingResource;

        using ChildIterator = std::list<std::shared_ptr<Widget>>::iterator;

        void insertChild(
            ChildIterator position,
            const std::shared_ptr<Widget> &child,
            Alignment alignment,
            const std::string &resource,
            bool overlap);

        void attachToWindow(Window &targetWindow);

        void setLayoutRect(const Rect &rect);

        void releaseDrawingSession();

        void releaseDrawingSessions();

        void _allowFocus(bool allow = true);

        void _collectTabStops(std::vector<std::shared_ptr<Widget>> &tabStops);

        uint32 redraw(uint32 layer);

        void setStyle(Style *style) { this->style = style; }
    };
}
