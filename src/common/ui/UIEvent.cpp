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

module etabli.ui.event;

namespace etabli::ui {
    constinit const Event<UIEventKeyb> UIEvent::OnKeyDown{};
    constinit const Event<UIEventKeyb> UIEvent::OnKeyUp{};
    constinit const Event<UIEventMouseButton> UIEvent::OnMouseDown{};
    constinit const Event<UIEventMouseButton> UIEvent::OnMouseUp{};
    constinit const Event<UIEventMouseMove> UIEvent::OnMouseMove{};
    constinit const Event<> UIEvent::OnMouseLeave{};
    constinit const Event<> UIEvent::OnGotFocus{};
    constinit const Event<> UIEvent::OnLostFocus{};
    constinit const Event<> UIEvent::OnShow{};
    constinit const Event<> UIEvent::OnHide{};
    constinit const Event<> UIEvent::OnEnable{};
    constinit const Event<> UIEvent::OnDisable{};
    constinit const Event<UIEventText> UIEvent::OnTextChange{};
    constinit const Event<UIEventText> UIEvent::OnTextInput{};
    constinit const Event<> UIEvent::OnClose{};
    constinit const Event<UIEventClick> UIEvent::OnClick{};
    constinit const Event<UIEventStep> UIEvent::OnStep{};
    constinit const Event<UIEventLink> UIEvent::OnLink{};
    constinit const Event<UIEventState> UIEvent::OnStateChange{};
    constinit const Event<UIEventNumber> UIEvent::OnNumberChange{};
    constinit const Event<UIEventValue> UIEvent::OnValueChange{};
    constinit const Event<std::any> UIEvent::OnUserDataChange{};
    constinit const Event<UIEventRange> UIEvent::OnRangeChange{};
    constinit const Event<UIEventColor> UIEvent::OnColorChange{};
    constinit const Event<> UIEvent::OnResize{};
    constinit const Event<> UIEvent::OnMove{};
    constinit const Event<UIEventItem> UIEvent::OnInsertItem{};
    constinit const Event<UIEventItem> UIEvent::OnRemoveItem{};
    constinit const Event<UIEventMoveItem> UIEvent::OnMoveItem{};
    constinit const Event<UIEventItem> UIEvent::OnSelectItem{};
    constinit const Event<UIEventExpand> UIEvent::OnExpandItem{};
    constinit const Event<UIEventClickItem> UIEvent::OnClickItem{};
    constinit const Event<UIEventItem> UIEvent::OnDoubleClickItem{};
    constinit const Event<UIEventSort> UIEvent::OnSortColumn{};
    constinit const Event<UIEventColumn> UIEvent::OnResizeColumn{};
}
