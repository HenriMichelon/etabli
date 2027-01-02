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

module etabli.ui.table;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.arrow;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.grid;
import etabli.ui.grid_cell;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.selection;
import etabli.ui.value_select;
import etabli.utils;
import etabli.window_event;

import etabli.ui.alignment;
import etabli.ui.event;
import etabli.ui.text;

namespace etabli::ui {

    Table::Table(
        std::optional<std::string> rowSelectionResource,
        std::shared_ptr<VScrollBar> rowScroll)
        : Widget{TABLE},
          rowSelectionResource{std::move(rowSelectionResource)},
          rowScroll{this->rowSelectionResource ? std::move(rowScroll) : nullptr} {
        allowFocus = true;
        redrawOnMouseMove = true;
    }

    void Table::setResources(
        const std::string &resHeader,
        const std::string &resGrid,
        const std::string &resArrow) {
        if (grid != nullptr) {
            return;
        }
        headerResource = resHeader;
        arrowResource = resArrow;
        header = create<Widget>(Alignment::TOP);
        header->setSize(0.0f, DEFAULT_HEADER_HEIGHT);
        if (!rowSelectionResource) {
            grid = create<Grid>(resGrid, Alignment::FILL);
            return;
        }

        if (rowScroll) {
            grid = create<Grid>(resGrid, Alignment::FILL);
        } else {
            const auto viewport = create<Panel>(Alignment::FILL);
            viewport->setDrawBackground(false);
            rowScroll = viewport->create<VScrollBar>(Alignment::RIGHT);
            rowScroll->setTabStop(false);
            rowScroll->setStep(1.0f);
            grid = viewport->create<Grid>(resGrid, Alignment::FILL);
        }
        grid->setGridVisible(false);
        subscribe(UIEvent::OnResize, grid->id, [this](const auto &) { updateRowViewport(); });
        subscribe(UIEvent::OnValueChange, rowScroll->id, [this](const auto &) {
            if (!isVisible()) {
                return;
            }
            const auto next = static_cast<int32>(std::round(rowScroll->getValue()));
            if (next != firstRow) {
                firstRow = next;
                clickedRow = NO_ROW;
                renderRows();
            }
        });
        updateRowViewport();
    }

    int32 Table::addColumn(
        const std::string &title,
        const float width,
        const bool sortable,
        const bool resizable) {
        return addColumn(std::make_shared<Text>(title), width, sortable, resizable);
    }

    int32 Table::addColumn(
        const std::shared_ptr<Widget> &title,
        const float width,
        const bool sortable,
        const bool resizable) {
        require(
            [&] { return (header != nullptr) && (grid != nullptr); },
            "Table must be added to a Window before adding columns");
        require([&] { return title != nullptr; }, "Table column title must not be null");
        auto column = Column{.sortable = sortable, .resizable = resizable};
        column.header = header->create<Button>(headerResource, Alignment::NONE);
        column.title = column.header->add(title, Alignment::LEFTCENTER);
        column.indicator = column.header->create<Arrow>(arrowResource, Alignment::RIGHTCENTER, Arrow::UP);
        column.indicator->setVisible(false);
        columns.push_back(column);
        grid->addColumn(width);
        if (!columnFitOrder.empty()) {
            columnFitOrder.push_back(getColumnCount() - 1);
            preferredColumnWidths.push_back(width);
            fitColumns();
        }
        updateHeader();
        return getColumnCount() - 1;
    }

    void Table::removeColumn(const int32 index) {
        if ((index < 0) || (index >= getColumnCount())) {
            return;
        }
        header->remove(columns[index].header);
        columns.erase(columns.begin() + index);
        grid->removeColumn(static_cast<uint32>(index));
        if (!columnFitOrder.empty()) {
            preferredColumnWidths.erase(preferredColumnWidths.begin() + index);
            std::erase(columnFitOrder, index);
            for (auto &column : columnFitOrder) {
                if (column > index) {
                    --column;
                }
            }
        }
        if (sortedColumn == index) {
            sortedColumn = NO_COLUMN;
            sortOrder = SortOrder::NONE;
        } else if (sortedColumn > index) {
            sortedColumn -= 1;
        }
        if (resizedColumn != NO_COLUMN) {
            resizedColumn = NO_COLUMN;
            mouseMoveOnFocus = false;
            setPushed(false);
            resetCursor();
        }
        resizeStartColumnWidths.clear();
        fitColumns();
        updateIndicators();
        updateHeader();
    }

    void Table::removeAllColumns() {
        for (const auto &column : columns) {
            header->remove(column.header);
        }
        columns.clear();
        columnFitOrder.clear();
        preferredColumnWidths.clear();
        resizeStartColumnWidths.clear();
        while (grid->getColumnCount() > 0) {
            grid->removeColumn(grid->getColumnCount() - 1);
        }
        sortedColumn = NO_COLUMN;
        sortOrder = SortOrder::NONE;
        resizedColumn = NO_COLUMN;
        mouseMoveOnFocus = false;
        setPushed(false);
        resetCursor();
        updateHeader();
    }

    std::shared_ptr<Button> Table::getColumnHeader(const int32 index) const {
        if ((index < 0) || (index >= getColumnCount())) {
            return nullptr;
        }
        return columns[index].header;
    }

    int32 Table::getColumnAt(const float x) const {
        for (int32 index = 0; index < getColumnCount(); index++) {
            const auto left = grid->getColumnPosition(index);
            if ((x >= left) && (x < (left + grid->getColumnRealWidth(index)))) {
                return index;
            }
        }
        return NO_COLUMN;
    }

    void Table::setColumnWidth(
        const int32 index,
        const float width) {
        if ((index < 0) || (index >= getColumnCount())) {
            return;
        }
        if (!columnFitOrder.empty()) {
            preferredColumnWidths[index] = width;
            fitColumns();
        } else {
            grid->setColumnWidth(static_cast<uint32>(index), width);
            updateHeader();
        }
    }

    float Table::getColumnWidth(const int32 index) const {
        if ((index < 0) || (index >= getColumnCount())) {
            return 0.0f;
        }
        return grid->getColumnRealWidth(static_cast<uint32>(index));
    }

    void Table::setColumnFitOrder(std::vector<int32> order) {
        if (order.empty() || resizedColumn != NO_COLUMN || order.size() != columns.size()) {
            return;
        }
        auto indices = order;
        std::ranges::sort(indices);
        for (int32 index = 0; index < getColumnCount(); ++index) {
            if (indices[index] != index) {
                return;
            }
        }
        if (columnFitOrder.empty()) {
            preferredColumnWidths.reserve(columns.size());
            for (int32 index = 0; index < getColumnCount(); ++index) {
                preferredColumnWidths.push_back(grid->getColumnWidth(index));
            }
        }
        columnFitOrder = std::move(order);
        fitColumns();
    }

    float Table::getColumnAreaWidth() const {
        return std::max(0.0f, grid->getWidth() - 2 * (grid->getHBorder() + grid->getPadding()));
    }

    void Table::applyColumnWidths(const std::vector<float> &widths) {
        for (int32 index = 0; index < getColumnCount(); ++index) {
            grid->setColumnWidth(index, widths[index]);
        }
        updateHeader();
    }

    void Table::fitColumns() {
        if (columnFitOrder.empty() || resizedColumn != NO_COLUMN) {
            return;
        }
        const auto available = getColumnAreaWidth();
        if (available <= 0.0f) {
            return;
        }
        const auto minimum = std::min(MIN_COLUMN_WIDTH, available / getColumnCount());
        auto widths = preferredColumnWidths;
        auto remaining = available;
        for (auto &width : widths) {
            width = std::max(minimum, width);
            remaining -= width;
        }
        if (remaining >= 0.0f) {
            widths[columnFitOrder.front()] += remaining;
        } else {
            for (const auto index : columnFitOrder) {
                const auto reduction = std::min(-remaining, widths[index] - minimum);
                widths[index] -= reduction;
                remaining += reduction;
            }
        }
        applyColumnWidths(widths);
    }

    void Table::resizeFittedColumn(const float delta) {
        const auto available = getColumnAreaWidth();
        const auto minimum = std::min(MIN_COLUMN_WIDTH, available / getColumnCount());
        auto widths = resizeStartColumnWidths;
        const auto maxWidth = std::max(minimum, available - minimum * (getColumnCount() - 1));
        const auto width = std::clamp(resizeStartWidth + delta, minimum, maxWidth);
        auto remaining = width - resizeStartWidth;
        for (const bool following : {true, false}) {
            for (const auto index : columnFitOrder) {
                if (index == resizedColumn || (index > resizedColumn) != following) {
                    continue;
                }
                const auto adjustment = std::min(remaining, std::max(0.0f, widths[index] - minimum));
                widths[index] -= adjustment;
                widths[resizedColumn] += adjustment;
                remaining -= adjustment;
            }
        }
        applyColumnWidths(widths);
    }

    void Table::setColumnSortable(
        const int32 index,
        const bool sortable) {
        if ((index < 0) || (index >= getColumnCount())) {
            return;
        }
        columns[index].sortable = sortable;
        if (!sortable && (sortedColumn == index)) {
            sort(NO_COLUMN, SortOrder::NONE);
        }
    }

    bool Table::isColumnSortable(const int32 index) const {
        if ((index < 0) || (index >= getColumnCount())) {
            return false;
        }
        return columns[index].sortable;
    }

    void Table::setColumnResizable(
        const int32 index,
        const bool resizable) {
        if ((index < 0) || (index >= getColumnCount())) {
            return;
        }
        columns[index].resizable = resizable;
    }

    bool Table::isColumnResizable(const int32 index) const {
        if ((index < 0) || (index >= getColumnCount())) {
            return false;
        }
        return columns[index].resizable;
    }

    int32 Table::addRow(const float height) const {
        require([&] { return grid != nullptr; }, "Table must be added to a Window before adding rows");
        return static_cast<int32>(grid->addRow(height > 0.0f ? height : rowHeight));
    }

    void Table::insertRow(
        const int32 index,
        const float height) const {
        require([&] { return grid != nullptr; }, "Table must be added to a Window before adding rows");
        if (index < 0) {
            return;
        }
        grid->insertRow(static_cast<uint32>(index), height > 0.0f ? height : rowHeight);
    }

    void Table::removeRow(const int32 index) const {
        if ((grid == nullptr) || (index < 0)) {
            return;
        }
        grid->removeRow(static_cast<uint32>(index));
    }

    void Table::removeAllRows() const {
        if (grid == nullptr) {
            return;
        }
        grid->removeAllRows();
    }

    int32 Table::getRowCount() const { return grid == nullptr ? 0 : static_cast<int32>(grid->getRowCount()); }

    void Table::setRowHeight(
        const int32 index,
        const float height) const {
        if ((grid == nullptr) || (index < 0)) {
            return;
        }
        grid->setRowHeight(static_cast<uint32>(index), height);
    }

    float Table::getRowHeight(const int32 index) const {
        if ((grid == nullptr) || (index < 0)) {
            return 0.0f;
        }
        return grid->getRowHeight(static_cast<uint32>(index));
    }

    std::shared_ptr<GridCell> Table::getCell(
        const int32 row,
        const int32 column) const {
        if ((grid == nullptr) || (row < 0) || (column < 0)) {
            return nullptr;
        }
        return grid->getCell(static_cast<uint32>(row), static_cast<uint32>(column));
    }

    void Table::sort(
        int32 column,
        SortOrder order) {
        if ((column != NO_COLUMN) && ((column < 0) || (column >= getColumnCount()))) {
            return;
        }
        if (order == SortOrder::NONE) {
            column = NO_COLUMN;
        }
        if (column == NO_COLUMN) {
            order = SortOrder::NONE;
        }
        if ((sortedColumn == column) && (sortOrder == order)) {
            return;
        }
        sortedColumn = column;
        sortOrder = order;
        updateIndicators();
        ctx().events.push(UIEvent::OnSortColumn, {.column = sortedColumn, .order = static_cast<int32>(sortOrder)}, id);
    }

    void Table::sortRows(
        const int32 column,
        const std::function<bool(
            const GridCell &,
            const GridCell &)> &comparator) const {
        if ((grid == nullptr) || (column < 0) || (column >= getColumnCount()) || !comparator) {
            return;
        }
        const auto index = static_cast<uint32>(column);
        auto order = std::vector<uint32>(grid->getRowCount());
        std::iota(order.begin(), order.end(), 0u);
        std::ranges::stable_sort(order, [&](const uint32 first, const uint32 second) {
            const auto &a = grid->getCell(first, index);
            const auto &b = grid->getCell(second, index);
            if ((a == nullptr) || (b == nullptr)) {
                return false;
            }
            return comparator(*a, *b);
        });
        if (sortOrder == SortOrder::DESCENDING) {
            std::ranges::reverse(order);
        }
        grid->reorderRows(order);
    }

    void Table::toggleSort(const int32 index) {
        if ((index < 0) || (index >= getColumnCount()) || !columns[index].sortable) {
            return;
        }
        sort(
            index,
            ((index == sortedColumn) && (sortOrder == SortOrder::ASCENDING)) ? SortOrder::DESCENDING
                                                                             : SortOrder::ASCENDING);
    }

    void Table::setDefaultRowHeight(const float height) {
        if (rowHeight == height) {
            return;
        }
        rowHeight = height;
        if (rowScroll) {
            clickedRow = NO_ROW;
            for (int32 row = 0; row < getRowCount(); ++row) {
                setRowHeight(row, height);
            }
            updateRowViewport();
        }
    }

    void Table::setFontScale(const float scale) {
        Widget::setFontScale(scale);
        for (const auto &column : columns) {
            if (const auto title = std::dynamic_pointer_cast<Text>(column.title)) {
                float width, height;
                title->getSize(width, height);
                title->setSize(width, height);
            }
        }
        updateHeader();
    }

    void Table::setHeaderHeight(const float height) {
        if (headerHeight == height) {
            return;
        }
        headerHeight = height;
        updateHeader();
    }

    void Table::setGripWidth(const float width) { gripWidth = std::max(0.0f, width); }

    float Table::getAutoHeaderHeight() const {
        auto height = 0.0f;
        for (const auto &column : columns) {
            if ((column.header == nullptr) || (column.title == nullptr)) {
                continue;
            }
            const auto border = column.header->getVBorder() + column.header->getPadding();
            height = std::max(height, column.title->getRequestedHeight() + border * 2);
        }
        return height > 0.0f ? height : DEFAULT_HEADER_HEIGHT;
    }

    void Table::updateHeader() const {
        if ((header == nullptr) || (grid == nullptr)) {
            return;
        }
        const auto height = headerHeight > 0.0f ? headerHeight : getAutoHeaderHeight();
        if (header->getRequestedHeight() != height) {
            header->setSize(0.0f, height);
        }
        const auto &rect = header->getRect();
        const auto wasFreezed = header->isFreezed();
        header->setFreezed(true);
        for (int32 index = 0; index < getColumnCount(); index++) {
            const auto &column = columns[index];
            column.header
                ->setRect(grid->getColumnPosition(index), rect.y, grid->getColumnRealWidth(index), rect.height);
            if ((column.indicator != nullptr) && (column.title != nullptr)) {
                column.indicator->setSize(column.indicator->getRequestedWidth(), column.title->getRequestedHeight());
            }
        }
        header->setFreezed(wasFreezed);
        header->refresh();
    }

    void Table::updateIndicators() {
        for (int32 index = 0; index < getColumnCount(); index++) {
            const auto &indicator = columns[index].indicator;
            if (indicator == nullptr) {
                continue;
            }
            const auto sorted = (index == sortedColumn) && (sortOrder != SortOrder::NONE);
            if (sorted) {
                indicator->setOrientation(sortOrder == SortOrder::ASCENDING ? Arrow::UP : Arrow::DOWN);
            }
            indicator->setVisible(sorted);
        }
        refresh();
    }

    MouseCursor Table::getHoverCursor(
        float x,
        float y) const {
        if (getGripAt(x, y) != NO_COLUMN) {
            return MouseCursor::resizeHorizontal;
        }
        if ((handCursorEnabled || rowOpensOnClick) && rowScroll && grid->getRect().contains(x, y)) {
            if (const auto cell = grid->getCellAt(x, y)) {
                const auto row = firstRow + static_cast<int32>(cell->getRow());
                if (row < modelRowCount && (handCursorEnabled || rowOpensOnClick(row))) {
                    return MouseCursor::hand;
                }
            }
        }
        return MouseCursor::arrow;
    }

    void Table::setCursor(const MouseCursor cursor) {
        if ((this->cursor == cursor) || !isAttached()) {
            return;
        }
        this->cursor = cursor;
        getNativeWindow().setMouseCursor(cursor);
    }

    void Table::resetCursor() { setCursor(MouseCursor::arrow); }

    int32 Table::getGripAt(
        const float x,
        const float y) const {
        if ((header == nullptr) || (grid == nullptr) || !header->getRect().contains(x, y)) {
            return NO_COLUMN;
        }
        for (int32 index = 0; index < getColumnCount(); index++) {
            if (!columns[index].resizable) {
                continue;
            }
            const auto border = grid->getColumnPosition(index) + (getEffectiveLayoutDirection() == TextDirection::RTL
                                                                      ? 0.0f
                                                                      : grid->getColumnRealWidth(index));
            if (std::abs(x - border) <= (gripWidth / 2)) {
                return index;
            }
        }
        return NO_COLUMN;
    }

    int32 Table::getPushedHeaderAt(
        const float x,
        const float y) const {
        for (int32 index = 0; index < getColumnCount(); index++) {
            const auto &button = columns[index].header;
            if ((button != nullptr) && button->isPushed() && button->getRect().contains(x, y)) {
                return index;
            }
        }
        return NO_COLUMN;
    }

    void Table::setRowModel(
        int32 count,
        CellFactory factory,
        int32 selection) {
        if (!rowScroll) {
            return;
        }
        modelRowCount = std::max(count, 0);
        cellFactory = std::move(factory);
        selectedRow = selection >= 0 && selection < modelRowCount ? selection : NO_ROW;
        selectionState.select(selectedRow, {});
        clickedRow = NO_ROW;
        updateRowViewport();
    }

    void Table::updateRowViewport() {
        if (!rowScroll || !isVisible()) {
            return;
        }
        fitColumns();
        const auto available = std::max(0.0f, grid->getHeight() - 2 * (grid->getVBorder() + grid->getPadding()));
        visibleRowCount = rowHeight > 0.0f ? static_cast<int32>(available / rowHeight) : 0;
        rowScroll->setMax(static_cast<float>(std::max(0, modelRowCount - std::max(1, visibleRowCount))));
        revealSelectedRow();
        firstRow = static_cast<int32>(std::round(rowScroll->getValue()));
        renderRows();
        updateHeader();
    }

    void Table::renderRows() {
        endAreaSelection();
        const auto count = std::max(0, std::min(visibleRowCount, modelRowCount - firstRow));
        while (getRowCount() > count) {
            removeRow(getRowCount() - 1);
        }
        while (getRowCount() < count) {
            addRow();
        }
        for (int32 row = 0; row < count; ++row) {
            for (int32 column = 0; column < getColumnCount(); ++column) {
                const auto cell = getCell(row, column);
                cell->removeAll();
                cell->setDrawBackground(false);
                cell->add(std::make_shared<Selection>(), Alignment::FILL, *rowSelectionResource, true);
                if (cellFactory) {
                    if (const auto content = cellFactory(firstRow + row, column)) {
                        cell->add(content, Alignment::FILL);
                    }
                }
            }
        }
        updateRowSelection();
    }

    void Table::updateRowSelection() {
        for (const auto &cell : grid->getCells()) {
            const auto &children = cell->_getChildren();
            if (!children.empty()) {
                children.front()->setVisible(
                    selectionState.indices.contains(firstRow + static_cast<int32>(cell->getRow())));
            }
        }
    }

    void Table::revealSelectedRow() {
        if (selectedRow == NO_ROW || visibleRowCount == 0) {
            return;
        }
        const auto offset = static_cast<int32>(std::round(rowScroll->getValue()));
        rowScroll->setValue(
            static_cast<float>(std::clamp(offset, std::max(0, selectedRow - visibleRowCount + 1), selectedRow)));
    }

    void Table::setSelectedRow(int32 row) { selectRow(row, {}); }

    void Table::clearSelection() {
        clickedRow = NO_ROW;
        setSelectedRow(NO_ROW);
    }

    void Table::setSelectedIndices(std::set<int32> indices) {
        if (!rowScroll || !multiSelectionEnabled) {
            return;
        }
        selectionState.replace(std::move(indices), modelRowCount);
        selectedRow = selectionState.anchor;
        clickedRow = NO_ROW;
        updateSelectedRow();
    }

    void Table::selectRow(
        int32 row,
        KeyModifiers modifiers) {
        if (!rowScroll) {
            return;
        }
        selectedRow = row >= 0 && row < modelRowCount ? row : NO_ROW;
        selectionState.select(selectedRow, multiSelectionEnabled ? modifiers : KeyModifiers{});
        updateSelectedRow();
    }

    void Table::updateSelectedRow() {
        revealSelectedRow();
        const auto offset = static_cast<int32>(std::round(rowScroll->getValue()));
        if (offset != firstRow) {
            firstRow = offset;
            renderRows();
        } else {
            updateRowSelection();
        }
    }

    int32 Table::getRowAt(
        float x,
        float y) const {
        if (!rowScroll || !isEnabled() || !isVisible() || !grid->getRect().contains(x, y)) {
            return NO_ROW;
        }
        const auto cell = grid->getCellAt(x, y);
        const auto row = cell ? firstRow + static_cast<int32>(cell->getRow()) : NO_ROW;
        return row < modelRowCount ? row : NO_ROW;
    }

    bool Table::handleRowMouseDown(
        MouseButton button,
        float x,
        float y) {
        if (!rowScroll || !isEnabled() || !isVisible() || !grid->getRect().contains(x, y)) {
            return false;
        }
        if (button == MouseButton::wheel) {
            rowScroll->scrollByWheel(1);
            return true;
        }
        if (button != MouseButton::left && button != MouseButton::right) {
            return false;
        }

        const auto row = getRowAt(x, y);
        setFocus();
        const auto modifiers = getNativeWindow().getInputModifiers();
        if (button == MouseButton::left) {
            endAreaSelection();
        }
        if (button == MouseButton::left && row == NO_ROW && multiSelectionEnabled && !areaSelectionResource.empty()) {
            areaSelection.begin(*this, areaSelectionResource, {x, y}, selectionState.indices, modifiers.ctrl);
            mouseMoveOnFocus = true;
            clickedRow = NO_ROW;
            updateAreaSelection(x, y);
            return true;
        }
        const auto modifiesSelection = multiSelectionEnabled && (modifiers.ctrl || modifiers.shift);
        if (button == MouseButton::left) {
            selectRow(clearSelectionOnClick && !modifiesSelection ? NO_ROW : row, modifiers);
        } else if (!multiSelectionEnabled || !selectionState.indices.contains(row)) {
            setSelectedRow(row);
        }
        if (button == MouseButton::right) {
            clickedRow = NO_ROW;
            ctx().events.push(UIEvent::OnMouseDown, {.button = button, .x = x, .y = y}, id);
            return true;
        }
        if (modifiesSelection) {
            clickedRow = NO_ROW;
            return true;
        }

        if (row == NO_ROW) {
            clickedRow = NO_ROW;
            return true;
        }

        std::shared_ptr<Widget> item;
        if (const auto firstCell = getCell(row - firstRow, 0)) {
            const auto &children = firstCell->_getChildren();
            if (children.size() >= 2) {
                item = children.back();
            }
        }
        constexpr auto doubleClickInterval = std::chrono::milliseconds{400};
        const auto now = std::chrono::steady_clock::now();
        const auto doubleClick = row == clickedRow && now - lastClick <= doubleClickInterval;
        ctx().events.push(
            UIEvent::OnClickItem,
            {.index = row, .item = item, .modifiers = modifiers, .doubleClick = doubleClick},
            id);
        if (doubleClick) {
            ctx().events.push(UIEvent::OnDoubleClickItem, {.index = row, .item = item}, id);
            clickedRow = NO_ROW;
        } else {
            clickedRow = row;
            lastClick = now;
        }
        return true;
    }

    bool Table::onKeyDown(KeyCode key) {
        if (!rowScroll || modelRowCount == 0) {
            return false;
        }
        const auto modifiers = getNativeWindow().getInputModifiers();
        if (multiSelectionEnabled && modifiers.ctrl && key == KeyCode::a && !modifiers.alt && !modifiers.super) {
            selectionState.selectAll(modelRowCount);
            clickedRow = NO_ROW;
            updateRowSelection();
            return true;
        }
        auto next = selectedRow;
        switch (key) {
        case KeyCode::up:
            --next;
            break;
        case KeyCode::down:
            ++next;
            break;
        case KeyCode::pageUp:
            next -= std::max(1, visibleRowCount);
            break;
        case KeyCode::pageDown:
            next += std::max(1, visibleRowCount);
            break;
        case KeyCode::home:
            next = 0;
            break;
        case KeyCode::end:
            next = modelRowCount - 1;
            break;
        default:
            return false;
        }
        clickedRow = NO_ROW;
        selectRow(std::clamp(next, 0, modelRowCount - 1), {.shift = modifiers.shift});
        return true;
    }

    void Table::onResize() {
        if (rowScroll) {
            updateRowViewport();
        } else {
            fitColumns();
            updateHeader();
        }
    }

    void Table::onHide() { resetCursor(); }

    void Table::onDetach() { resetCursor(); }

    void Table::eventMouseLeave() {
        if (resizedColumn == NO_COLUMN) {
            resetCursor();
        }
    }

    bool Table::eventMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (handleRowMouseDown(button, x, y)) {
            return true;
        }
        if ((button == MouseButton::left) && isEnabled() && isVisible()) {
            if (const auto index = getGripAt(x, y); index != NO_COLUMN) {
                resizedColumn = index;
                resizeStartX = x;
                resizeStartWidth = grid->getColumnRealWidth(index);
                if (!columnFitOrder.empty()) {
                    resizeStartColumnWidths.clear();
                    for (int32 column = 0; column < getColumnCount(); ++column) {
                        resizeStartColumnWidths.push_back(getColumnWidth(column));
                    }
                }
                setCursor(MouseCursor::resizeHorizontal);
                mouseMoveOnFocus = true;
                setPushed(true);
                setFocus();
                return true;
            }
        }
        return Widget::eventMouseDown(button, x, y);
    }

    bool Table::eventMouseMove(
        const uint32 buttonsState,
        const float x,
        const float y) {
        if (areaSelection.overlay) {
            if (buttonsState & static_cast<uint32>(MouseButton::left)) {
                updateAreaSelection(x, y);
                return true;
            }
            endAreaSelection();
        }
        if (resizedColumn != NO_COLUMN) {
            const auto delta = getEffectiveLayoutDirection() == TextDirection::RTL ? resizeStartX - x
                                                                                   : x - resizeStartX;
            if (!resizeStartColumnWidths.empty()) {
                resizeFittedColumn(delta);
                return true;
            }
            auto width = std::max(MIN_COLUMN_WIDTH, resizeStartWidth + delta);
            if (rowScroll) {
                auto reserved = 0.0f;
                for (int32 column = 0; column < getColumnCount(); ++column) {
                    if (column != resizedColumn) {
                        reserved += std::max(MIN_COLUMN_WIDTH, grid->getColumnWidth(column));
                    }
                }
                width = std::min(width, std::max(MIN_COLUMN_WIDTH, grid->getWidth() - reserved));
            }
            setColumnWidth(resizedColumn, width);
            return true;
        }
        if (isEnabled() && isVisible()) {
            setCursor(getHoverCursor(x, y));
        }
        return Widget::eventMouseMove(buttonsState, x, y);
    }

    void Table::updateAreaSelection(
        float x,
        float y) {
        const auto area = areaSelection.update({x, y}, grid->getRect());
        auto indices = areaSelection.initial;
        if (area.width > 0.0f && area.height > 0.0f) {
            for (const auto &cell : grid->getCells()) {
                if (area.intersects(cell->getRect())) {
                    indices.insert(firstRow + static_cast<int32>(cell->getRow()));
                }
            }
        }
        if (indices != selectionState.indices) {
            selectionState.replace(std::move(indices), modelRowCount);
            selectedRow = selectionState.anchor;
            updateRowSelection();
        }
    }

    void Table::endAreaSelection() {
        if (areaSelection.overlay) {
            mouseMoveOnFocus = false;
            areaSelection.end(*this);
        }
    }

    void Table::onLostFocus() { endAreaSelection(); }

    bool Table::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::left && areaSelection.overlay) {
            updateAreaSelection(x, y);
            endAreaSelection();
            return true;
        }
        if (button == MouseButton::wheel && rowScroll && isEnabled() && isVisible() && grid->getRect().contains(x, y)) {
            rowScroll->scrollByWheel(-1);
            return true;
        }
        if (resizedColumn != NO_COLUMN) {
            const auto index = resizedColumn;
            resizedColumn = NO_COLUMN;
            mouseMoveOnFocus = false;
            setPushed(false);
            setCursor(getHoverCursor(x, y));
            if (!resizeStartColumnWidths.empty()) {
                const auto changed = std::abs(getColumnWidth(index) - resizeStartWidth) > 0.001f;
                resizeStartColumnWidths.clear();
                if (!changed) {
                    fitColumns();
                    return true;
                }
                for (int32 column = 0; column < getColumnCount(); ++column) {
                    preferredColumnWidths[column] = getColumnWidth(column);
                }
            }
            ctx().events.push(UIEvent::OnResizeColumn, {.column = index, .width = grid->getColumnRealWidth(index)}, id);
            return true;
        }
        const auto clicked = (button == MouseButton::left) && isEnabled() && isVisible() ? getPushedHeaderAt(x, y)
                                                                                         : NO_COLUMN;
        const auto consumed = Widget::eventMouseUp(button, x, y);
        if (clicked != NO_COLUMN) {
            toggleSort(clicked);
        }
        return consumed;
    }

}
