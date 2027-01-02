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

module etabli.ui.icon_grid;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.ui.event;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.selection;
import etabli.ui.tooltip;
import etabli.ui.value_select;
import etabli.window_event;

namespace etabli::ui {
    IconGrid::IconGrid(
        IconGridStyle style,
        std::shared_ptr<VScrollBar> scrollBar)
        : style{std::move(style)},
          scrollBar{std::move(scrollBar)} {
        allowFocus = true;
        setDrawBackground(false);
    }

    void IconGrid::onAttach() {
        subscribe(UIEvent::OnValueChange, scrollBar->id, [this](const auto &) {
            if (!isVisible()) {
                return;
            }
            const auto offset = static_cast<int32>(std::round(scrollBar->getValue()));
            if (firstRow != offset) {
                firstRow = offset;
                clicked = NO_ITEM;
                renderItems();
            }
        });
    }

    void IconGrid::onResize() {
        if (isVisible()) {
            updateLayout();
        }
    }

    void IconGrid::setItems(
        std::vector<IconGridItem> updated,
        int32 selection) {
        items = std::move(updated);
        selected = selection >= 0 && static_cast<std::size_t>(selection) < items.size() ? selection : NO_ITEM;
        selectionState.select(selected, {});
        clicked = NO_ITEM;
        if (isVisible()) {
            updateLayout();
        }
    }

    void IconGrid::setZoom(float factor) {
        if (!std::isfinite(factor) || factor <= 0.0f || factor == zoom) {
            return;
        }
        zoom = factor;
        clicked = NO_ITEM;
        if (isVisible()) {
            updateLayout();
        }
    }

    void IconGrid::setReferencePixelWidth(float width) {
        referencePixelWidth = width;
        if (isAttached() && isVisible()) {
            updateLayout();
        }
    }

    void IconGrid::eventAspectRatioChanged() {
        Panel::eventAspectRatioChanged();
        if (referencePixelWidth > 0.0f && isVisible()) {
            updateLayout();
        }
    }

    void IconGrid::updateLayout() {
        const auto pixelWidth = referencePixelWidth > 0.0f && isAttached() ? getRenderer().getPixelSize().x : 0.0f;
        horizontalScale = referencePixelWidth > 0.0f && pixelWidth > 0.0f ? pixelWidth / referencePixelWidth : 1.0f;
        columns = std::max(
            1,
            static_cast<int32>(getWidth() / std::max(1.0f, style.itemWidth * zoom * horizontalScale)));
        visibleRows = std::max(1, static_cast<int32>(getHeight() / std::max(1.0f, style.itemHeight * zoom)));
        const auto count = static_cast<int32>(items.size());
        const auto rows = count == 0 ? 0 : (count - 1) / columns + 1;
        scrollBar->setMax(static_cast<float>(std::max(0, rows - visibleRows)));
        revealSelection();
        firstRow = static_cast<int32>(std::round(scrollBar->getValue()));
        renderItems();
    }

    void IconGrid::setTooltipManager(
        TooltipManager &manager,
        const bool anchorToPointer) {
        clearTooltips();
        tooltipManager = &manager;
        anchorTooltipToPointer = anchorToPointer;
        if (isAttached()) {
            renderItems();
        }
    }

    void IconGrid::onDetach() { clearTooltips(); }

    void IconGrid::clearTooltips() {
        for (const auto &tooltip : tooltips) {
            tooltipManager->unwatch(tooltip);
        }
        tooltips.clear();
    }

    void IconGrid::refreshVisibleImages() {
        const auto start = static_cast<std::size_t>(firstRow * columns);
        for (std::size_t offset = 0; offset < visibleIcons.size() && start + offset < items.size(); ++offset) {
            const auto &item = items[start + offset];
            if (pendingImages[offset]) {
                if (auto image = item.loadImage()) {
                    visibleIcons[offset]->setGlyphImage(std::move(image), glyphResource);
                    pendingImages[offset] = false;
                }
            }
        }
    }

    void IconGrid::renderItems() {
        endAreaSelection();
        clearTooltips();
        removeAll();
        visibleIcons.clear();
        pendingImages.clear();
        const auto count = static_cast<int32>(items.size());
        const auto end = std::min(count, (firstRow + visibleRows) * columns);
        glyphResource = std::format(
            "width={};height={}",
            style.glyphWidth * zoom * horizontalScale,
            style.glyphHeight * zoom);
        std::shared_ptr<Panel> row;
        for (auto index = firstRow * columns; index < end; ++index) {
            if (index % columns == 0) {
                row = create<Panel>(Alignment::TOP);
                row->setDrawBackground(false);
                row->setHeight(style.itemHeight * zoom);
            }
            const auto &item = items[index];
            const auto icon = row->create<DesktopIcon>(style.itemResource, Alignment::LEFTTOP);
            icon->setSize(style.itemWidth * zoom * horizontalScale, style.itemHeight * zoom);
            icon->setPadding(style.itemPadding * zoom);
            icon->setTabStop(false);
            icon->setHandCursorEnabled(handCursorEnabled || item.opensOnClick);
            icon->setFontScale(getFontScale() * zoom);
            auto image = item.loadImage ? item.loadImage() : item.iconImage;
            icon->setContent(item.label, item.iconPath, glyphResource, {}, 0.0f, image);
            pendingImages.push_back(item.loadImage && !image);
            icon->setUserData(item.userData);
            visibleIcons.push_back(icon);
            if (tooltipManager && !item.tooltipText.empty()) {
                tooltips.push_back(tooltipManager->watch(icon, item.tooltipText, true, anchorTooltipToPointer));
            }
        }
        updateSelection();
    }

    void IconGrid::setHandCursorEnabled(bool enabled) {
        handCursorEnabled = enabled;
        auto index = firstRow * columns;
        for (const auto &icon : visibleIcons) {
            icon->setHandCursorEnabled(enabled || items[index].opensOnClick);
            ++index;
        }
    }

    void IconGrid::updateSelection() {
        auto index = firstRow * columns;
        for (const auto &icon : visibleIcons) {
            icon->setDrawBackground(selectionState.indices.contains(index));
            ++index;
        }
    }

    void IconGrid::revealSelection() {
        if (selected == NO_ITEM) {
            return;
        }
        const auto row = selected / columns;
        const auto offset = static_cast<int32>(std::round(scrollBar->getValue()));
        scrollBar->setValue(static_cast<float>(std::clamp(offset, std::max(0, row - visibleRows + 1), row)));
    }

    void IconGrid::setSelectedIndices(std::set<int32> indices) {
        if (!multiSelectionEnabled) {
            return;
        }
        selectionState.replace(std::move(indices), static_cast<int32>(items.size()));
        selected = selectionState.anchor;
        clicked = NO_ITEM;
        updateSelectedItem();
    }

    void IconGrid::setSelectedIndex(int32 index) {
        clicked = NO_ITEM;
        select(index >= 0 && index < getItemCount() ? index : NO_ITEM);
    }

    void IconGrid::select(
        int32 index,
        KeyModifiers modifiers) {
        selected = index;
        selectionState.select(index, multiSelectionEnabled ? modifiers : KeyModifiers{});
        updateSelectedItem();
    }

    void IconGrid::updateSelectedItem() {
        revealSelection();
        const auto offset = static_cast<int32>(std::round(scrollBar->getValue()));
        if (firstRow != offset) {
            firstRow = offset;
            renderItems();
        } else {
            updateSelection();
        }
    }

    bool IconGrid::onKeyDown(KeyCode key) {
        if (items.empty()) {
            return false;
        }
        const auto last = static_cast<int32>(items.size()) - 1;
        const auto modifiers = getNativeWindow().getInputModifiers();
        if (multiSelectionEnabled && modifiers.ctrl && key == KeyCode::a && !modifiers.alt && !modifiers.super) {
            selectionState.selectAll(static_cast<int32>(items.size()));
            clicked = NO_ITEM;
            updateSelection();
            return true;
        }
        auto next = selected;
        switch (key) {
        case KeyCode::left:
            --next;
            break;
        case KeyCode::right:
            ++next;
            break;
        case KeyCode::up:
            next -= columns;
            break;
        case KeyCode::down:
            next += columns;
            break;
        case KeyCode::pageUp:
            next -= columns * visibleRows;
            break;
        case KeyCode::pageDown:
            next += columns * visibleRows;
            break;
        case KeyCode::home:
            next = 0;
            break;
        case KeyCode::end:
            next = last;
            break;
        default:
            return false;
        }
        clicked = NO_ITEM;
        select(selected == NO_ITEM && key != KeyCode::end ? 0 : std::clamp(next, 0, last), {.shift = modifiers.shift});
        return true;
    }

    int32 IconGrid::getItemAt(
        float x,
        float y) const {
        if (!isEnabled() || !isVisible() || !getRect().contains(x, y)) {
            return NO_ITEM;
        }
        const auto hit = std::ranges::find_if(visibleIcons, [this, x, y](const auto &icon) {
            if (contentHitTesting) {
                return icon->matchesContent([x, y](const Rect &bounds) { return bounds.contains(x, y); });
            }
            return icon->getRect().contains(x, y);
        });
        return hit == visibleIcons.end() ? NO_ITEM
                                         : firstRow * columns + static_cast<int32>(hit - visibleIcons.begin());
    }

    bool IconGrid::eventMouseDown(
        MouseButton button,
        float x,
        float y) {
        if (!isEnabled() || !isVisible() || !getRect().contains(x, y)) {
            return false;
        }
        if (button == MouseButton::wheel) {
            scrollBar->scrollByWheel(1);
            return true;
        }
        if (button != MouseButton::left && button != MouseButton::right) {
            return false;
        }
        const auto index = getItemAt(x, y);
        const auto icon = index == NO_ITEM ? nullptr : visibleIcons[index - firstRow * columns];
        setFocus();
        const auto modifiers = getNativeWindow().getInputModifiers();
        if (button == MouseButton::left) {
            endAreaSelection();
        }
        if (button == MouseButton::left && index == NO_ITEM && multiSelectionEnabled &&
            !areaSelectionResource.empty()) {
            areaSelection.begin(*this, areaSelectionResource, {x, y}, selectionState.indices, modifiers.ctrl);
            mouseMoveOnFocus = true;
            clicked = NO_ITEM;
            updateAreaSelection(x, y);
            return true;
        }
        const auto modifiesSelection = multiSelectionEnabled && (modifiers.ctrl || modifiers.shift);
        if (button == MouseButton::left) {
            select(clearSelectionOnClick && !modifiesSelection ? NO_ITEM : index, modifiers);
        } else if (!multiSelectionEnabled || !selectionState.indices.contains(index)) {
            select(index);
        }
        if (button == MouseButton::right) {
            clicked = NO_ITEM;
            ctx().events.push(UIEvent::OnMouseDown, {.button = button, .x = x, .y = y}, id);
            return true;
        }
        if (modifiesSelection) {
            clicked = NO_ITEM;
            return true;
        }

        constexpr auto doubleClickInterval = std::chrono::milliseconds{400};
        const auto now = std::chrono::steady_clock::now();
        const auto doubleClick = index != NO_ITEM && index == clicked && now - lastClick <= doubleClickInterval;
        if (icon) {
            ctx().events.push(
                UIEvent::OnClickItem,
                {.index = index, .item = icon, .modifiers = modifiers, .doubleClick = doubleClick},
                id);
        }
        if (doubleClick) {
            ctx().events.push(UIEvent::OnDoubleClickItem, {.index = index, .item = icon}, id);
            clicked = NO_ITEM;
        } else {
            clicked = index;
            lastClick = now;
        }
        return true;
    }

    void IconGrid::updateAreaSelection(
        float x,
        float y) {
        const auto area = areaSelection.update({x, y}, getRect());
        auto indices = areaSelection.initial;
        if (area.width > 0.0f && area.height > 0.0f) {
            auto index = firstRow * columns;
            for (const auto &icon : visibleIcons) {
                const auto intersects = [&area](const Rect &bounds) { return area.intersects(bounds); };
                if (contentHitTesting ? icon->matchesContent(intersects) : intersects(icon->getRect())) {
                    indices.insert(index);
                }
                ++index;
            }
        }
        if (indices != selectionState.indices) {
            selectionState.replace(std::move(indices), getItemCount());
            selected = selectionState.anchor;
            updateSelection();
        }
    }

    void IconGrid::endAreaSelection() {
        if (areaSelection.overlay) {
            mouseMoveOnFocus = false;
            areaSelection.end(*this);
        }
    }

    void IconGrid::onLostFocus() { endAreaSelection(); }

    bool IconGrid::eventMouseMove(
        uint32 buttonsState,
        float x,
        float y) {
        if (areaSelection.overlay) {
            if (buttonsState & static_cast<uint32>(MouseButton::left)) {
                updateAreaSelection(x, y);
                return true;
            }
            endAreaSelection();
        }
        return Panel::eventMouseMove(buttonsState, x, y);
    }

    bool IconGrid::eventMouseUp(
        MouseButton button,
        float x,
        float y) {
        if (button == MouseButton::left && areaSelection.overlay) {
            updateAreaSelection(x, y);
            endAreaSelection();
            return true;
        }
        if (!isEnabled() || !isVisible() || !getRect().contains(x, y)) {
            return false;
        }
        if (button == MouseButton::wheel) {
            scrollBar->scrollByWheel(-1);
            return true;
        }
        return button == MouseButton::left || button == MouseButton::right;
    }
}
