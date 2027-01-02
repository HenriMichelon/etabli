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

module etabli.ui.menu;

import etabli.utils;
import std;
import etabli.geometry_2d;
import etabli.event_manager;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.popup;
import etabli.ui.event;
import etabli.window_event;

namespace etabli::ui {

    Menu::Menu(const Type type) : Widget{type} { consumeMouseEvent = true; }

    void Menu::setResources(
        const std::string &resSeparator,
        const std::string &resHighlight) {
        if (highlightWidget != nullptr) {
            return;
        }
        separatorResource = resSeparator;
        highlightWidget = create<Selection>(resHighlight, Alignment::NONE);
        highlightWidget->setOverlap(true);
        highlightWidget->setVisible(false);
    }

    int32 Menu::addItem(
        const std::string &label,
        const std::string &shortcut,
        const std::string &resource,
        const std::string &shorcutResource,
        const std::shared_ptr<Widget> &leading) {
        float width, height;
        getFont()->getSize(label, getFontScale(), width, height);
        const auto aspectRatio = getAspectRatio();
        width /= aspectRatio;
        float shortcutWidth{0.0f}, shortcutHeight{0.0f};
        if (!shortcut.empty()) {
            getFont()->getSize(shortcut, getFontScale(), shortcutWidth, shortcutHeight);
            width += shortcutWidth / aspectRatio + itemPadding * 2;
        }
        const auto &row = create<Widget>(Alignment::TOP);
        row->setPadding(itemPadding);
        row->setSize(0, std::max(height, shortcutHeight) + itemPadding * 2);
        if (leading != nullptr) {
            row->add(leading, Alignment::LEFTCENTER);
            width += leading->getRequestedWidth() + itemPadding;
            row->setSize(0, std::max(row->getRequestedHeight(), leading->getRequestedHeight() + itemPadding * 2));
        }
        const auto &shortcutText = shortcut.empty()
                                       ? nullptr
                                       : row->create<Text>(shorcutResource, Alignment::RIGHTCENTER, shortcut);
        const auto &text = row->create<Text>(resource, Alignment::LEFTCENTER, label);
        items.push_back({row, text, shortcutText});
        stacked.push_back(row);
        itemsWidth = std::max(itemsWidth, width);
        refresh();
        return static_cast<int32>(items.size()) - 1;
    }

    int32 Menu::addSubmenu(
        const std::string &label,
        const std::shared_ptr<Menu> &submenu) {
        require(
            [&] {
                return submenu && submenu.get() != this && getParent() && submenu->getParent() == getParent() &&
                       submenu->parentMenu.expired();
            },
            "Submenu must be unowned and attached to the same parent");
        for (auto ancestor = parentMenu.lock(); ancestor; ancestor = ancestor->parentMenu.lock()) {
            require([&] { return ancestor != submenu; }, "Submenus cannot form a cycle");
        }
        const auto index = addItem(label, ">");
        items[index].submenu = submenu;
        submenu->parentMenu = std::static_pointer_cast<Menu>(shared_from_this());
        submenu->setOverlap(true);
        submenu->setAlignment(Alignment::NONE);
        submenu->setVisible(false);
        return index;
    }

    void Menu::closeSubmenus() {
        openedSubmenu = NO_ITEM;
        for (const auto &item : items) {
            if (item.submenu) {
                item.submenu->setVisible(false);
            }
        }
    }

    void Menu::layoutSubmenus() {
        if (const auto owner = parentMenu.lock()) {
            owner->layoutSubmenus();
            return;
        }
        auto *host = getParent();
        if (!host || !host->getParent()) {
            return;
        }
        const auto area = host->getParent()->getRect();
        std::vector<std::pair<Menu *, Rect>> placements;
        auto bounds = getRect();
        const auto place = [&](const auto &self, Menu &current, const Rect &position) -> void {
            placements.emplace_back(&current, position);
            if (current.openedSubmenu == NO_ITEM) {
                return;
            }
            const auto &item = current.items[current.openedSubmenu];
            auto &child = *item.submenu;
            const auto width = std::min(child.getContentWidth(), area.width);
            const auto height = std::min(child.getContentHeight(), area.height);
            const auto row = item.row->getRect();
            const auto offset = current.getRect().y + current.getHeight() - row.y - row.height;
            auto x = position.x + position.width + 1.0f;
            if (x + width > area.x + area.width) {
                x = position.x - width - 1.0f;
            }
            x = std::clamp(x, area.x, area.x + area.width - width);
            const auto y = std::clamp(
                position.y + position.height - offset - height,
                area.y,
                area.y + area.height - height);
            const Rect childRect{x, y, width, height};
            const auto right = std::max(bounds.x + bounds.width, x + width);
            const auto top = std::max(bounds.y + bounds.height, y + height);
            bounds.x = std::min(bounds.x, x);
            bounds.y = std::min(bounds.y, y);
            bounds.width = right - bounds.x;
            bounds.height = top - bounds.y;
            self(self, child, childRect);
        };
        place(place, *this, getRect());
        setOverlap(true);
        setAlignment(Alignment::NONE);
        host->setRect(bounds);
        for (const auto &[menu, position] : placements) {
            menu->setRect(position);
        }
        host->refresh();
    }

    void Menu::eventHide() {
        closeSubmenus();
        Widget::eventHide();
    }

    void Menu::eventDetach() {
        closeSubmenus();
        for (const auto &item : items) {
            if (item.submenu) {
                item.submenu->parentMenu.reset();
            }
        }
        parentMenu.reset();
        Widget::eventDetach();
    }

    void Menu::addSeparator(const std::string &resource) {
        const auto &line = create<HLine>(resource.empty() ? separatorResource : resource, Alignment::TOP);
        stacked.push_back(line);
        refresh();
    }

    void Menu::removeAllItems() {
        closeSubmenus();
        for (const auto &item : items) {
            if (!item.submenu) {
                continue;
            }
            item.submenu->removeAllItems();
            item.submenu->parentMenu.reset();
            if (auto *host = item.submenu->getParent()) {
                host->remove(item.submenu);
            }
        }
        highlight(NO_ITEM);
        for (const auto &widget : stacked) {
            remove(widget);
        }
        stacked.clear();
        items.clear();
        itemsWidth = 0.0f;
        refresh();
    }

    std::shared_ptr<Text> Menu::getItem(const int32 index) const {
        if ((index < 0) || (index >= getCount())) {
            return nullptr;
        }
        return items[index].text;
    }

    std::shared_ptr<Text> Menu::getItemShortcut(const int32 index) const {
        if ((index < 0) || (index >= getCount())) {
            return nullptr;
        }
        return items[index].shortcut;
    }

    int32 Menu::getItemAt(
        const float x,
        const float y) const {
        for (int32 index = 0; index < getCount(); index++) {
            if (items[index].text->isEnabled() && items[index].row->getRect().contains(x, y)) {
                return index;
            }
        }
        return NO_ITEM;
    }

    void Menu::highlight(const int32 index) {
        highlighted = ((index < 0) || (index >= getCount()) || !items[index].text->isEnabled()) ? NO_ITEM : index;
        if (highlightWidget == nullptr) {
            return;
        }
        if (highlighted == NO_ITEM) {
            highlightWidget->setVisible(false);
        } else {
            auto row = items[highlighted].row->getRect();
            row.x += HIGHLIGHT_PADDING;
            row.width -= HIGHLIGHT_PADDING * 2;
            highlightWidget->setRect(row);
            highlightWidget->setVisible(true);
        }
        refresh();
    }

    float Menu::getContentHeight() const {
        auto height = (getVBorder() + getPadding()) * 2;
        for (const auto &widget : stacked) {
            height += widget->getRequestedHeight() + getPadding() * 2 + 1;
        }
        return height;
    }

    float Menu::getContentWidth() const { return itemsWidth + (getHBorder() + getPadding() + itemPadding) * 2; }

    bool Menu::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        const auto consumed = Widget::eventMouseDown(button, x, y);
        if (!isEnabled() || !isVisible()) {
            return consumed;
        }
        const auto index = getItemAt(x, y);
        if (index != NO_ITEM) {
            if (items[index].submenu) {
                const auto wasOpen = openedSubmenu == index;
                closeSubmenus();
                if (!wasOpen) {
                    openedSubmenu = index;
                    items[index].submenu->setVisible(true);
                    layoutSubmenus();
                }
                return true;
            }
            closeSubmenus();
            ctx().events.push(UIEvent::OnSelectItem, {.index = index, .item = items[index].text}, id);
        }
        return consumed;
    }

    bool Menu::eventMouseMove(
        const uint32 buttonsState,
        const float x,
        const float y) {
        const auto consumed = Widget::eventMouseMove(buttonsState, x, y);
        if (isEnabled() && isVisible()) {
            highlight(getItemAt(x, y));
        }
        return consumed;
    }

    void Menu::eventResize() {
        Widget::eventResize();
        const auto index = highlighted;
        highlight(NO_ITEM);
        highlight(index);
    }

    void MenuPanel::setResources(
        const std::string &resPanel,
        const std::string &resSeparator,
        const std::string &resHighlight) {
        panel = add(std::make_shared<Panel>(), Alignment::FILL, resPanel, true);
        Menu::setResources(resSeparator, resHighlight);
    }

    void MenuBox::setResources(
        const std::string &resBox,
        const std::string &resSeparator,
        const std::string &resHighlight) {
        box = add(std::make_shared<Box>(), Alignment::FILL, resBox, true);
        Menu::setResources(resSeparator, resHighlight);
    }

    PopupMenu::PopupMenu(
        const Rect &anchor,
        const BuildCallback &buildMenu,
        const SelectCallback &onSelect,
        const std::string &resource)
        : Window{RECT_FULLSCREEN},
          anchor{anchor},
          buildMenu{buildMenu},
          onSelect{onSelect},
          resource{resource} {
        setModal(true);
    }

    void PopupMenu::showIn(Window &parent) {
        inheritStyle(parent);
        auto &native = parent.getNativeWindow();
        if (!native.supportsLayerPopup()) {
            native.addUiWindow(shared_from_this());
            return;
        }

        auto &host = parent.getWidget();
        const auto measurementMenu = createMenu(host, Alignment::NONE);
        const auto size = getNativeSize(*measurementMenu);
        host.remove(measurementMenu);

        popupParent = &native;
        native.showLayerPopup(shared_from_this(), anchor, size, parent.getRenderer().getPixelSize());
    }

    std::shared_ptr<MenuBox> PopupMenu::createMenu(
        Widget &host,
        const Alignment alignment) {
        auto result = host.create<MenuBox>(resource, alignment);
        if (buildMenu) {
            buildMenu(*result);
        }
        return result;
    }

    WindowSize PopupMenu::getNativeSize(const MenuBox &menu) {
        const auto pixelSize = menu.getRenderer().getPixelSize();
        return {
            static_cast<int>(std::clamp(std::ceil(menu.getContentWidth() / pixelSize.x), 1.0f, 65535.0f)),
            static_cast<int>(std::clamp(std::ceil(menu.getContentHeight() / pixelSize.y), 1.0f, 65535.0f)),
        };
    }

    void PopupMenu::resizeToContent() {
        if (popupParent) {
            popupParent->resizeLayerPopup(getNativeSize(*menu));
        } else {
            const auto inset = popup->getPadding() * 2;
            popup->hangFromAnchor(menu->getContentWidth() + inset, menu->getContentHeight() + inset);
        }
    }

    void PopupMenu::onAttach() {
        getWidget().setDrawBackground(false);
        if (popupParent) {
            menu = createMenu(getWidget(), Alignment::FILL);
        } else {
            popup = getWidget().addPopup(std::make_shared<Popup>(anchor.x, anchor.y));
            popup->setConsumeMouseEvent(true);
            menu = createMenu(*popup, Alignment::FILL);
            resizeToContent();
        }
        subscribe(UIEvent::OnSelectItem, menu->id, [this](const EventMessage<UIEventItem> &event) {
            if (!popupParent || menu->getItem(event.payload.index) == event.payload.item) {
                select(event.payload.index);
            }
        });
    }

    void PopupMenu::select(int32 index) {
        close();
        if (onSelect) {
            onSelect(index);
        }
    }

    bool PopupMenu::onMouseDown(
        const MouseButton button,
        float,
        float) {
        if (button != MouseButton::wheel) {
            close();
        }
        return true;
    }

    bool PopupMenu::onKeyDown(const KeyCode key) {
        if (key == KeyCode::escape) {
            close();
            return true;
        }
        if (!popupParent || menu->getCount() == 0) {
            return false;
        }
        const auto selected = menu->getHighlighted();
        switch (key) {
        case KeyCode::tab:
        case KeyCode::down:
            menu->highlight((selected + 1) % menu->getCount());
            return true;
        case KeyCode::up:
            menu->highlight(selected > 0 ? selected - 1 : menu->getCount() - 1);
            return true;
        case KeyCode::enter:
        case KeyCode::keypadEnter:
            if (selected != Menu::NO_ITEM) {
                select(selected);
            }
            return true;
        default:
            return false;
        }
    }

}
