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

export module etabli.ui.event;

export import etabli.event_manager;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * Parameter for UIEvent::OnClick.
     */
    struct UIEventClick {};

    /**
     * Parameter for the UIEvent::OnClick emitted by a RichTextArea link.
     */
    struct UIEventLink {
        std::string target; //!< Target of the `[url]` tag or its text
    };

    /**
     * Parameter for the UIEvent::OnClick emitted by a SpinButtons widget.
     */
    struct UIEventStep {
        float steps; //!< Number of steps, positive for the up button, negative for the down button
    };

    /**
     * Parameters for UIEvent::OnKeyDown and UIEvent::OnKeyUp.
     */
    struct UIEventKeyb {
        KeyCode key; //!< KeyCode code
    };

    /**
     * Parameters for UIEvent::OnMouseDown and UIEvent::OnMouseUp.
     */
    struct UIEventMouseButton {
        MouseButton button; //!< Mouse button
        float x;            //!< X coordinate
        float y;            //!< Y coordinate
    };

    /**
     * Parameters for UIEvent::OnMouseMove.
     */
    struct UIEventMouseMove {
        uint32 buttonsState; //!< Mouse button states bitmask
        float x;             //!< X coordinate
        float y;             //!< Y coordinate
    };

    /**
     * Parameters for UIEvent::OnStateChange.
     */
    struct UIEventState {
        int32 state; //!< New CheckWidget::State
    };

    /** Owned double-precision payload for UIEvent::OnNumberChange from NumberEdit. */
    struct UIEventNumber {
        double value;    //!< New committed value
        double previous; //!< Previous committed value
    };

    /** Parameters for UIEvent::OnValueChange (float ValueSelect values). */
    struct UIEventValue {
        float value;    //!< New value
        float previous; //!< Previous value
    };

    /**
     * Parameters for UIEvent::OnRangeChange.
     */
    struct UIEventRange {
        float min;   //!< New minimum value
        float max;   //!< New maximum value
        float value; //!< Current value
    };

    /**
     * Parameters for UIEvent::OnColorChange.
     */
    struct UIEventColor {
        Color color;    //!< New color
        Color previous; //!< Previous color
    };

    /**
     * Parameters for UIEvent::OnTextChange & UIEvent::OnTextInput
     */
    struct UIEventText {
        const std::string text;
    };

    /**
     * Parameters for UIEvent::OnInsertItem, UIEvent::OnRemoveItem, UIEvent::OnSelectItem
     * & UIEvent::OnDoubleClickItem.
     */
    struct UIEventItem {
        int32 index;                  //!< Item index (0-based), or List::NO_SELECTION
        std::shared_ptr<Widget> item; //!< Item widget, or nullptr
    };

    struct UIEventClickItem {
        int32 index;
        std::shared_ptr<Widget> item;
        KeyModifiers modifiers;
        bool doubleClick{};
    };

    /**
     * Parameters for UIEvent::OnMoveItem.
     */
    struct UIEventMoveItem {
        int32 previousIndex;          //!< Index before the move
        int32 index;                  //!< Final index after the move
        std::shared_ptr<Widget> item; //!< Label of the moved tab
    };

    /** Parameters for UIEvent::OnSortColumn. */
    struct UIEventSort {
        int32 column; //!< Column index (0-based), or Table::NO_COLUMN
        int32 order;  //!< New Table::SortOrder
    };

    /**
     * Parameters for UIEvent::OnResizeColumn.
     */
    struct UIEventColumn {
        int32 column; //!< Column index (0-based)
        float width;  //!< New width of the column
    };

    /**
     * Parameters for UIEvent::OnExpandItem.
     */
    struct UIEventExpand {
        std::shared_ptr<Widget> item; //!< Widget displayed by the expanded or collapsed item
        bool expanded;                //!< True if the children of the item are now displayed
    };

    /**
     * List of widget event signals.
     */
    struct UIEvent {
        static const Event<UIEventKeyb>
            OnKeyDown; //!< Called when the user presses a key & the widget has the keyboard focus (all widgets)
        static const Event<UIEventKeyb>
            OnKeyUp; //!< Called when the user releases a key & the widget has the keyboard focus (all widgets)
        static const Event<UIEventMouseButton>
            OnMouseDown; //!< The mouse button has been pressed above the widget or a child (all widgets)
        static const Event<UIEventMouseButton>
            OnMouseUp; //!< The mouse button has been released above the widget or a child (all widgets)
        static const Event<UIEventMouseMove> OnMouseMove; //!< The mouse has been moved above the widget (all widgets),
                                                          //!< or anywhere for the rendering window of a NativeWindow
        static const Event<> OnMouseLeave;
        static const Event<> OnGotFocus;              //!< Widget acquires keyboard focus (all widgets)
        static const Event<> OnLostFocus;             //!< Widget lost keyboard focus (all widgets)
        static const Event<> OnShow;                  //!< Called after visibility change to visible (all widgets)
        static const Event<> OnHide;                  //!< Called after visibility change to hidden (all widgets)
        static const Event<> OnEnable;                //!< Called after state change to enabled (all widgets)
        static const Event<> OnDisable;               //!< Called after state change to disabled (all widgets)
        static const Event<UIEventText> OnTextChange; //!< Text content of the widget has changed
        static const Event<UIEventText> OnTextInput;  //!< Text content from the user
        static const Event<> OnClose;                 //!< Dialog title-bar close request
        static const Event<UIEventClick> OnClick;     //!< Called when the user clicks on the widget (buttons)
        static const Event<UIEventStep> OnStep;
        static const Event<UIEventLink> OnLink;
        static const Event<UIEventState> OnStateChange; //!< A CheckWidget state changed
        static const Event<UIEventNumber>
            OnNumberChange; //!< NumberEdit committed value changed; payload UIEventNumber (double)
        static const Event<UIEventValue> OnValueChange; //!< Value of a ValueSelect widget changed
        static const Event<std::any> OnUserDataChange;  //!< user value of a widget changed
        static const Event<UIEventRange> OnRangeChange; //!< Range of a ValueSelect widget changed
        static const Event<UIEventColor> OnColorChange; //!< Color of a ColorSelector widget changed
        static const Event<> OnResize;                  //!< A Window size changed
        static const Event<> OnMove;                    //!< A Window position changed
        static const Event<UIEventItem> OnInsertItem;   //!< An item was inserted into a List
        static const Event<UIEventItem> OnRemoveItem;   //!< An item was removed from a List
        static const Event<UIEventMoveItem> OnMoveItem; //!< A tab moved to another index
        static const Event<UIEventItem> OnSelectItem;   //!< The selected item of a List changed
        static const Event<UIEventExpand> OnExpandItem; //!< An item of a TreeView was expanded or collapsed
        static const Event<UIEventClickItem> OnClickItem;
        static const Event<UIEventItem> OnDoubleClickItem; //!< An item of a TreeView was double-clicked
        static const Event<UIEventSort> OnSortColumn; //!< The sorted column or the sort direction of a Table changed
        static const Event<UIEventColumn>
            OnResizeColumn; //!< The width of a column of a Table was changed with the mouse
    };
}
