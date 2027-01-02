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

module etabli.ui.list_box;

import std;

namespace etabli::ui {

    ListBox::ListBox() : List{LISTBOX} {
        drawBackground = false;
        allowFocus = true;
        skipInvisibleChildren(true);
    }

    int32 ListBox::maxDisplay(
        const int32 start,
        const float height) const {
        int32 md = getCount();
        float y = 0;
        for (int32 i = start; i < getCount(); i++) {
            y += getItem(i)->getHeight() + getPadding() * 2;
            if (y >= height) {
                md = i;
                break;
            }
        }
        return md;
    }

    void ListBox::computeSizes() {
        if (box == nullptr) {
            return;
        }
        innerHeight = box->getHeight() - box->getVBorder() * 2;
        totalHeight = 0;
        for (const auto &item : getItems()) {
            totalHeight += itemHeight(item);
        }
        constexpr auto OVERFLOW_EPSILON{0.5f};
        const auto overflow = totalHeight - innerHeight;
        const auto needScroll = overflow > OVERFLOW_EPSILON;
        vscroll->setMax(needScroll ? overflow + vscroll->getStep() : 0.0f);
        vscroll->setVisible(needScroll);
        updateHighlights();
    }

    Alignment ListBox::correctAlignment(const Alignment alignment) const {
        switch (alignment) {
        case Alignment::RIGHT:
            return Alignment::TOPRIGHT;
        case Alignment::CENTER:
            return Alignment::TOPCENTER;
        default:
            return Alignment::TOPLEFT;
        }
    }

    int32 ListBox::addItem(
        const std::shared_ptr<Widget> &item,
        const Alignment alignment,
        const std::string &resource) {
        box->add(item, correctAlignment(alignment), resource);
        return List::addItem(item, alignment, resource);
    }

    void ListBox::removeItem(const int32 index) {
        if ((index < 0) || (index >= getCount())) {
            return;
        }
        const auto active = getSelectedIndex();
        auto remaining = std::set<int32>{};
        for (const auto selected : selectedIndices) {
            if (selected != index) {
                remaining.insert(selected > index ? selected - 1 : selected);
            }
        }
        selectedIndices = std::move(remaining);
        if (anchor == index) {
            anchor = NO_SELECTION;
        } else if (anchor > index) {
            --anchor;
        }
        box->remove(getItem(index));
        List::removeItem(index);
        const auto next = active == index ? (selectedIndices.empty() ? NO_SELECTION : *selectedIndices.begin())
                                          : (active > index ? active - 1 : active);
        List::eventSelectItem(next);
        setRectSelected(next);
        updateHighlights();
    }

    void ListBox::setResources(
        const std::string &resBox,
        const std::string &resScroll,
        const std::string &resSel) {
        if (box != nullptr) {
            return;
        }
        selectionResource = resSel;
        vscroll = create<VScrollBar>(resScroll, Alignment::RIGHT);
        vscroll->setTabStop(false);
        box = create<Box>(resBox, Alignment::FILL);
        selection = box->create<Selection>(resSel, Alignment::NONE);

        box->setPadding(0);
        box->_setScrollChildren(true);
        vscroll->setStep(2);
        selection->setVisible(false);

        subscribe(UIEvent::OnMouseDown, box->id, [this](const EventMessage<UIEventMouseButton> &evt) {
            this->onBoxMouseDown(evt.payload);
        });
        subscribe(UIEvent::OnResize, box->id, [this](auto) { this->onBoxResize(); });
        subscribe(UIEvent::OnValueChange, vscroll->id, [this](const EventMessage<UIEventValue> &evt) {
            this->onVScrollChange(evt.payload);
        });
    }

    void ListBox::setSelectionMode(const SelectionMode mode) {
        if (mode == selectionMode) {
            return;
        }
        selectionMode = mode;
        const auto active = getSelectedIndex();
        selectedIndices.clear();
        if (mode != SelectionMode::NONE && active >= 0) {
            selectedIndices.insert(active);
        }
        anchor = mode == SelectionMode::NONE ? NO_SELECTION : active;
        if (mode == SelectionMode::NONE) {
            List::eventSelectItem(NO_SELECTION);
        }
        setRectSelected(getSelectedIndex());
        updateHighlights();
    }

    void ListBox::eventSelectItem(const int32 index) {
        if (index < NO_SELECTION || index >= getCount()) {
            return;
        }
        if (selectionMode == SelectionMode::NONE && index >= 0) {
            return;
        }
        const auto previous = selectedIndices;
        auto active = index;
        if (selectionMode == SelectionMode::SINGLE) {
            if (active == getSelectedIndex()) {
                active = NO_SELECTION;
            }
            selectedIndices.clear();
            if (active >= 0) {
                selectedIndices.insert(active);
            }
            anchor = active;
        } else {
            const auto ctrl = getNativeWindow().getInputModifiers().ctrl;
            const auto shift = getNativeWindow().getInputModifiers().shift;
            if (index < 0) {
                selectedIndices.clear();
                anchor = NO_SELECTION;
            } else if (shift && anchor >= 0) {
                if (!ctrl) {
                    selectedIndices.clear();
                }
                for (auto i = std::min(anchor, index); i <= std::max(anchor, index); ++i) {
                    selectedIndices.insert(i);
                }
            } else {
                if (!ctrl) {
                    selectedIndices.clear();
                }
                if (ctrl && selectedIndices.contains(index)) {
                    selectedIndices.erase(index);
                } else {
                    selectedIndices.insert(index);
                }
                anchor = index;
            }
        }
        setFreezed(true);
        setRectSelected(active);
        updateHighlights();
        if (box != nullptr) {
            box->refresh();
        }
        setFreezed(false);
        const auto unchangedActive = active == getSelectedIndex();
        List::eventSelectItem(active);
        if (unchangedActive && previous != selectedIndices) {
            ctx().events.push(UIEvent::OnSelectItem, {.index = active, .item = getItem(active)}, id);
        }
    }

    void ListBox::updateHighlights() {
        if (box == nullptr) {
            return;
        }
        const auto count = selectionMode == SelectionMode::MULTI ? selectedIndices.size() : 0;
        while (highlights.size() > count) {
            box->remove(highlights.back());
            highlights.pop_back();
        }
        while (highlights.size() < count) {
            highlights.push_back(
                box->addAfter(std::make_shared<Selection>(), selection, Alignment::NONE, selectionResource, true));
        }
        if (count == 0) {
            return;
        }
        auto top = contentTop();
        auto index = int32{0};
        auto highlight = std::size_t{0};
        for (const auto &item : getItems()) {
            top -= itemHeight(item);
            if (selectedIndices.contains(index++)) {
                highlights[highlight++]->setRect(
                    box->getRect().x + box->getHBorder(),
                    top,
                    box->getWidth() - box->getHBorder() * 2,
                    item->getHeight() + box->getPadding() * 2);
            }
        }
    }

    float ListBox::contentTop() const {
        return box->getRect().y + box->getRect().height - box->getVBorder() - box->getPadding() +
               box->getChildrenOffsetY();
    }

    float ListBox::itemHeight(const std::shared_ptr<Widget> &item) const {
        return item->getHeight() + box->getPadding() * 2 + 1;
    }

    void ListBox::setRectSelected(const int32 index) {
        if (selection == nullptr) {
            return;
        }
        if (index < 0 || selectionMode != SelectionMode::SINGLE) {
            selection->setVisible(false);
            return;
        }
        auto top = contentTop();
        for (int32 i = 0; i < index; i++) {
            top -= itemHeight(getItem(i));
        }
        const auto item = getItem(index);
        topSelected = top - itemHeight(item) - box->getChildrenOffsetY();
        const auto x = box->getRect().x + box->getHBorder();
        const auto y = topSelected + box->getChildrenOffsetY();
        const auto width = box->getWidth() - box->getHBorder() * 2;
        const auto height = item->getHeight() + box->getPadding() * 2;
        const auto &current = selection->getRect();
        if ((current.x != x) || (current.y != y) || (current.width != width) || (current.height != height)) {
            selection->setRect(x, y, width, height);
        }
        selection->setVisible(true);
        item->refresh();
    }

    void ListBox::onBoxResize() {
        computeSizes();
        setRectSelected(getSelectedIndex());
        updateHighlights();
    }

    void ListBox::onBoxMouseDown(const UIEventMouseButton &event) {
        if ((event.button == MouseButton::wheel) || (getCount() == 0)) {
            return;
        }
        float y = contentTop() - event.y;
        int32 hit = NO_SELECTION;
        int32 i = 0;
        for (const auto &w : getItems()) {
            if (y < w->getHeight()) {
                hit = i;
                break;
            }
            y -= itemHeight(w);
            i++;
        }
        box->setPushed(false);
        if (hit >= 0) {
            select(hit);
        }
    }

    bool ListBox::scrollWithWheel(
        const float x,
        const float y,
        const float notches) const {
        if ((box == nullptr) || !isEnabled() || !isVisible() || !getRect().contains(x, y)) {
            return false;
        }
        if ((getCount() == 0) || (vscroll->getMax() <= vscroll->getMin())) {
            return false;
        }
        const auto itemHeight = totalHeight / static_cast<float>(getCount());
        const auto amount = std::max(WHEEL_ITEMS * itemHeight, vscroll->getWheelStep());
        vscroll->setValue(vscroll->getValue() + notches * amount);
        return true;
    }

    bool ListBox::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if ((button == MouseButton::wheel) && scrollWithWheel(x, y, 1.0f)) {
            return true;
        }
        return List::eventMouseDown(button, x, y);
    }

    bool ListBox::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if ((button == MouseButton::wheel) && scrollWithWheel(x, y, -1.0f)) {
            return true;
        }
        return List::eventMouseUp(button, x, y);
    }

    bool ListBox::eventKeyDown(const KeyCode key) {
        if (getCount() == 0 || selectionMode == SelectionMode::NONE) {
            return Widget::eventKeyDown(key);
        }
        const auto idx = getSelectedIndex();
        const auto max = maxDisplay(idx < 0 ? 0 : idx, box->getHeight());
        const auto value = static_cast<int32>(vscroll->getValue());
        if ((key == KeyCode::up) && (idx > 0)) {
            select(idx - 1);
        } else if ((key == KeyCode::down) && (idx < getCount() - 1)) {
            select(idx + 1);
        } else if ((key == KeyCode::pageUp) && (idx > 0)) {
            if ((idx - value) > 0) {
                select(value);
            } else if (value < max) {
                select(0);
            } else {
                select(value - max);
            }
        } else if ((key == KeyCode::pageDown) && (idx < getCount() - 1)) {
            if ((idx - value) < max) {
                select(value + max - 1);
            } else if (idx > (getCount() - max)) {
                select(getCount() - 1);
            } else {
                select(idx + max);
            }
        } else {
            return Widget::eventKeyDown(key);
        }
        return true;
    }

    void ListBox::onVScrollChange(const UIEventValue &event) {
        float y = 0;
        int32 i = 0;
        for (const auto &w : getItems()) {
            y += itemHeight(w);
            if (y > event.value) {
                firstDisplayed = i;
                break;
            }
            i++;
        }
        box->setChildrenOffset(0, event.value);
        if (getSelectedIndex() >= 0) {
            selection->setPos(selection->getRect().x, topSelected + event.value);
            if (const auto sel = getSelectedItem()) {
                sel->refresh();
            }
        }
        updateHighlights();
        refresh();
    }

}