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

module etabli.ui.drop_down_list;

import etabli.geometry_2d;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.list_box;
import etabli.ui.panel;
import etabli.ui.popup;

namespace etabli::ui {

    namespace {

        constexpr float LIST_BORDERS{8.0f};

        class DropDownListPopup : public Popup {
        public:
            DropDownListPopup(
                const Rect &anchor,
                const std::vector<std::string> &items,
                const int32 selected,
                const int32 maxDisplayed,
                const std::string &resource,
                const DropDownList::RowAction &rowAction)
                : Popup{
                      anchor.x,
                      anchor.y},
                  anchorWidth{anchor.width},
                  items{items},
                  selected{selected},
                  maxDisplayed{maxDisplayed},
                  resource{resource},
                  rowAction{rowAction} {}

            auto getListId() const { return list->id; }

            void onAttach() override {
                setConsumeMouseEvent(true);
                background = create<Panel>(resource, Alignment::FILL);
                background->setDrawBackground(false);
                list = background->create<ListBox>(resource, Alignment::FILL);
                auto itemsWidth = 0.0f;
                auto itemsHeight = 0.0f;
                for (const auto &item : items) {
                    const auto text = std::make_shared<Text>(item);
                    if (rowAction) {
                        const auto row = std::make_shared<Widget>();
                        row->setDrawBackground(false);
                        const auto index = list->addItem(row);
                        row->setAlignment(Alignment::TOP);
                        const auto action = rowAction(*row, index);
                        row->add(text, Alignment::LEFTCENTER);
                        float textWidth{};
                        float textHeight{};
                        text->getSize(textWidth, textHeight);
                        const auto actionWidth = action
                                                     ? action->getRequestedWidth() + DropDownList::DEFAULT_ITEM_PADDING
                                                     : 0.0f;
                        const auto height = action ? std::max(textHeight, action->getRequestedHeight()) : textHeight;
                        row->setHeight(height);
                        itemsWidth = std::max(itemsWidth, textWidth + actionWidth);
                        itemsHeight = std::max(itemsHeight, height);
                    } else {
                        list->addItem(text, Alignment::LEFT);
                        itemsWidth = std::max(itemsWidth, text->getWidth());
                        itemsHeight = std::max(itemsHeight, text->getHeight());
                    }
                }
                const auto count = static_cast<int32>(items.size());
                const auto displayed = std::min(count, maxDisplayed);
                const auto scrollWidth = displayed < count ? list->getVScrollBar()->getWidth() : 0.0f;
                hangFromAnchor(
                    std::max(
                        anchorWidth,
                        itemsWidth + scrollWidth + DropDownList::DEFAULT_ITEM_PADDING * 2.0f + LIST_BORDERS),
                    static_cast<float>(displayed) * (itemsHeight + 1.0f) + LIST_BORDERS);
                if (selected != DropDownList::NO_ITEM) {
                    list->select(selected);
                }
            }

        private:
            const float anchorWidth;
            const std::vector<std::string> items;
            const int32 selected;
            const int32 maxDisplayed;
            const std::string resource;
            const DropDownList::RowAction rowAction;
            std::shared_ptr<Panel> background;
            std::shared_ptr<ListBox> list;
        };

        class DropDownListWindow : public Window {
        public:
            using CloseCallback = std::function<void()>;

            DropDownListWindow(
                const Rect &anchor,
                const std::vector<std::string> &items,
                const int32 selected,
                const int32 maxDisplayed,
                const std::string &resource,
                const DropDownList::RowAction &rowAction,
                const CloseCallback &onClose)
                : Window{RECT_FULLSCREEN},
                  anchor{anchor},
                  items{items},
                  selected{selected},
                  maxDisplayed{maxDisplayed},
                  resource{resource},
                  rowAction{rowAction},
                  onClose{onClose} {
                setModal(true);
            }

            auto getListId() const { return list->getListId(); }

            void onAttach() override {
                getWidget().setDrawBackground(false);
                list = getWidget().addPopup(
                    std::make_shared<DropDownListPopup>(anchor, items, selected, maxDisplayed, resource, rowAction));
            }

            bool onMouseDown(
                const MouseButton button,
                float,
                float) override {
                if (button == MouseButton::wheel) {
                    return true;
                }
                closeList();
                return true;
            }

            bool onKeyDown(const KeyCode key) override {
                if (key != KeyCode::escape) {
                    return false;
                }
                closeList();
                return true;
            }

        private:
            const Rect anchor;
            const std::vector<std::string> items;
            const int32 selected;
            const int32 maxDisplayed;
            const std::string resource;
            const DropDownList::RowAction rowAction;
            const CloseCallback onClose;
            std::shared_ptr<DropDownListPopup> list;

            void closeList() {
                if (onClose) {
                    onClose();
                }
                close();
            }
        };

    }

    DropDownList::DropDownList(
        const std::vector<std::string> &items,
        const int32 selected)
        : Widget{DROPDOWNLIST},
          items{items},
          selected{(selected >= 0) && (selected < static_cast<int32>(items.size())) ? selected : NO_ITEM} {
        drawBackground = false;
    }

    void DropDownList::setResources(
        const std::string &resButton,
        const std::string &resArrow,
        const std::string &resList) {
        if (button != nullptr) {
            return;
        }
        listResource = resList;
        button = create<Button>(resButton, Alignment::FILL);
        arrow = button->create<Arrow>(arrowResource() + resArrow, Alignment::RIGHTCENTER, Arrow::DOWN);
        text = button->create<Text>(Alignment::LEFTCENTER, "");
        updateLabel();
        subscribe(UIEvent::OnClick, button->id, [this](auto) { open(); });
    }

    std::string DropDownList::arrowResource() const {
        return "width=" + std::to_string(arrowWidth / getAspectRatio()) + ";";
    }

    void DropDownList::setArrowWidth(const float width) {
        if (arrowWidth == width) {
            return;
        }
        arrowWidth = width;
        if (arrow == nullptr) {
            return;
        }
        getStyle().addResource(*arrow, arrowResource());
        refresh();
    }

    std::string DropDownList::getItem(const int32 index) const {
        if ((index < 0) || (index >= getCount())) {
            return {};
        }
        return items[index];
    }

    int32 DropDownList::indexOf(const std::string &label) const {
        const auto it = std::ranges::find(items, label);
        return it == items.end() ? NO_ITEM : static_cast<int32>(std::distance(items.begin(), it));
    }

    int32 DropDownList::addItem(const std::string &label) {
        items.push_back(label);
        const auto index = getCount() - 1;
        ctx().events.push(UIEvent::OnInsertItem, {.index = index, .item = nullptr}, id);
        return index;
    }

    void DropDownList::setItems(
        const std::vector<std::string> &items,
        const std::string &selected) {
        close();
        this->items = items;
        this->selected = indexOf(selected);
        updateLabel();
    }

    void DropDownList::removeAllItems() { setItems({}); }

    void DropDownList::select(const int32 index) {
        const auto selection = (index < 0) || (index >= getCount()) ? NO_ITEM : index;
        if (selection == selected) {
            return;
        }
        selected = selection;
        updateLabel();
        ctx().events.push(UIEvent::OnSelectItem, {.index = selected, .item = nullptr}, id);
    }

    void DropDownList::setPlaceHolder(const std::string &label) {
        placeHolder = label;
        updateLabel();
    }

    void DropDownList::updateLabel() const {
        if (text == nullptr) {
            return;
        }
        text->setText(selected == NO_ITEM ? placeHolder : items[selected]);
        button->resizeChildren();
    }

    void DropDownList::open() {
        if ((popup != nullptr) || items.empty() || !isEnabled() || !isVisible()) {
            return;
        }
        const auto &window = getWindow();
        if (!window.isAttached()) {
            return;
        }
        const auto weakSelf = weak_from_this();
        const auto &list = std::make_shared<DropDownListWindow>(
            Rect{window.getRect().x + getRect().x, window.getRect().y + getRect().y, getWidth(), getHeight()},
            items,
            selected,
            maxDisplayedItems,
            listResource,
            rowAction,
            [weakSelf] {
                if (const auto &self = weakSelf.lock()) {
                    std::static_pointer_cast<DropDownList>(self)->close();
                }
            });
        list->inheritStyle(window);
        popup = window.getNativeWindow().addUiWindow(list);
        skipNextSelection = selected != NO_ITEM;
        popupEvents.subscribe(UIEvent::OnSelectItem, list->getListId(), [this](const EventMessage<UIEventItem> &event) {
            onListSelect(event.payload.index);
        });
    }

    void DropDownList::close() {
        if (popup == nullptr) {
            return;
        }
        const auto list = popup;
        popup = nullptr;
        popupEvents.clear();
        list->close();
    }

    void DropDownList::onListSelect(const int32 index) {
        if (skipNextSelection) {
            skipNextSelection = false;
            return;
        }
        if (index != NO_ITEM) {
            select(index);
        }
        close();
    }

    void DropDownList::onDetach() { close(); }

    void DropDownList::onHide() { close(); }

}
