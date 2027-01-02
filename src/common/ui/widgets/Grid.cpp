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

module etabli.ui.grid;

import etabli.utils;
import std;

import etabli.ui.alignment;

namespace etabli::ui {

    Grid::Grid(
        const uint32 rows,
        const uint32 columns)
        : Panel{GRID},
          initialRows{rows},
          initialColumns{columns} {}

    void Grid::setResources(const std::string &resCell) {
        if (initialised) {
            return;
        }
        initialised = true;
        cellResource = resCell;
        columnWidths.assign(initialColumns, AUTO_SIZE);
        columns = initialColumns;
        for (uint32 row = 0; row < initialRows; row++) {
            addRow();
        }
        layout();
    }

    Rect Grid::getClientRect() const {
        auto client = getRect();
        const auto hborder = getHBorder() + getPadding();
        const auto vborder = getVBorder() + getPadding();
        client.x += hborder;
        client.width = std::max(0.0f, client.width - 2 * hborder);
        client.y += vborder;
        client.height = std::max(0.0f, client.height - 2 * vborder);
        return client;
    }

    void Grid::computeAxis(
        const std::vector<float> &requested,
        std::vector<float> &sizes,
        std::vector<float> &offsets,
        const float available) {
        const auto count = requested.size();
        sizes.assign(count, 0.0f);
        offsets.assign(count + 1, 0.0f);
        auto fixed = 0.0f;
        auto automatics = 0u;
        for (const auto size : requested) {
            if (size > 0.0f) {
                fixed += size;
            } else {
                automatics += 1;
            }
        }
        const auto automaticSize = automatics == 0 ? 0.0f
                                                   : std::max(0.0f, available - fixed) / static_cast<float>(automatics);
        for (std::size_t index = 0; index < count; index++) {
            sizes[index] = requested[index] > 0.0f ? requested[index] : automaticSize;
            offsets[index + 1] = std::min(available, offsets[index] + sizes[index]);
            sizes[index] = offsets[index + 1] - offsets[index];
        }
    }

    void Grid::computeSizes() {
        const auto client = getClientRect();
        computeAxis(columnWidths, columnSizes, columnOffsets, client.width);
        computeAxis(rowHeights, rowSizes, rowOffsets, client.height);
    }

    void Grid::layout() {
        if (!isAttached()) {
            return;
        }
        computeSizes();
        const auto client = getClientRect();
        const auto wasFreezed = isFreezed();
        setFreezed(true);
        for (const auto &cell : cells) {
            const auto left = columnOffsets[cell->getColumn()];
            const auto right = columnOffsets[cell->getColumn() + cell->getColumnSpan()];
            const auto top = rowOffsets[cell->getRow()];
            const auto bottom = rowOffsets[cell->getRow() + cell->getRowSpan()];
            cell->setRect(
                client.x + (getEffectiveLayoutDirection() == TextDirection::RTL ? client.width - right : left),
                client.y + client.height - bottom,
                right - left,
                bottom - top);
        }
        setFreezed(wasFreezed);
        refresh();
    }

    void Grid::onResize() { layout(); }

    std::shared_ptr<GridCell> Grid::createCell(
        const uint32 row,
        const uint32 column) {
        const auto &cell = create<GridCell>(cellResource, Alignment::NONE, row, column, 1u, 1u);
        cells.push_back(cell);
        cellMap[row * columns + column] = cell;
        return cell;
    }

    void Grid::destroyCell(const std::shared_ptr<GridCell> &cell) {
        if (cell == nullptr) {
            return;
        }
        std::erase(cells, cell);
        remove(cell);
    }

    void Grid::doSplit(const std::shared_ptr<GridCell> &cell) {
        if ((cell == nullptr) || !cell->isSpanning()) {
            return;
        }
        const auto row = cell->getRow();
        const auto column = cell->getColumn();
        const auto rowSpan = cell->getRowSpan();
        const auto columnSpan = cell->getColumnSpan();
        cell->_setSpan(1, 1);
        for (auto r = row; r < (row + rowSpan); r++) {
            for (auto c = column; c < (column + columnSpan); c++) {
                if ((r == row) && (c == column)) {
                    continue;
                }
                cellMap[r * columns + c] = nullptr;
                createCell(r, c);
            }
        }
    }

    void Grid::splitRow(const uint32 row) {
        auto spanning = std::vector<std::shared_ptr<GridCell>>{};
        for (uint32 column = 0; column < columns; column++) {
            const auto &cell = cellMap[row * columns + column];
            if ((cell != nullptr) && (cell->getRowSpan() > 1) &&
                (std::ranges::find(spanning, cell) == spanning.end())) {
                spanning.push_back(cell);
            }
        }
        for (const auto &cell : spanning) {
            doSplit(cell);
        }
    }

    void Grid::splitColumn(const uint32 column) {
        auto spanning = std::vector<std::shared_ptr<GridCell>>{};
        for (uint32 row = 0; row < rows; row++) {
            const auto &cell = cellMap[row * columns + column];
            if ((cell != nullptr) && (cell->getColumnSpan() > 1) &&
                (std::ranges::find(spanning, cell) == spanning.end())) {
                spanning.push_back(cell);
            }
        }
        for (const auto &cell : spanning) {
            doSplit(cell);
        }
    }

    bool Grid::hasRowSpan() const {
        return std::ranges::any_of(cells, [](const auto &cell) { return cell->getRowSpan() > 1; });
    }

    void Grid::renumberRows() const {
        for (uint32 row = 0; row < rows; row++) {
            for (uint32 column = 0; column < columns; column++) {
                if (const auto &cell = cellMap[row * columns + column]) {
                    cell->_setPosition(row, cell->getColumn());
                }
            }
        }
    }

    uint32 Grid::addRow(const float height) {
        insertRow(rows, height);
        return rows - 1;
    }

    uint32 Grid::addColumn(const float width) {
        insertColumn(columns, width);
        return columns - 1;
    }

    void Grid::insertRow(
        uint32 index,
        const float height) {
        require([&] { return isAttached(); }, "Grid must be added to a Window before adding rows");
        index = std::min(index, rows);
        if (index < rows) {
            splitRow(index);
        }
        rowHeights.insert(rowHeights.begin() + index, height);
        cellMap.insert(cellMap.begin() + static_cast<std::size_t>(index) * columns, columns, nullptr);
        rows += 1;
        for (const auto &cell : cells) {
            if (cell->getRow() >= index) {
                cell->_setPosition(cell->getRow() + 1, cell->getColumn());
            }
        }
        for (uint32 column = 0; column < columns; column++) {
            createCell(index, column);
        }
        layout();
    }

    void Grid::insertColumn(
        uint32 index,
        const float width) {
        require([&] { return isAttached(); }, "Grid must be added to a Window before adding columns");
        index = std::min(index, columns);
        if (index < columns) {
            splitColumn(index);
        }
        columnWidths.insert(columnWidths.begin() + index, width);
        auto newMap = std::vector<std::shared_ptr<GridCell>>{};
        newMap.reserve(static_cast<std::size_t>(rows) * (columns + 1));
        for (uint32 row = 0; row < rows; row++) {
            for (uint32 column = 0; column < columns; column++) {
                if (column == index) {
                    newMap.push_back(nullptr);
                }
                newMap.push_back(cellMap[row * columns + column]);
            }
            if (index == columns) {
                newMap.push_back(nullptr);
            }
        }
        cellMap = std::move(newMap);
        columns += 1;
        for (const auto &cell : cells) {
            if (cell->getColumn() >= index) {
                cell->_setPosition(cell->getRow(), cell->getColumn() + 1);
            }
        }
        for (uint32 row = 0; row < rows; row++) {
            createCell(row, index);
        }
        layout();
    }

    void Grid::removeRow(const uint32 index) {
        if (index >= rows) {
            return;
        }
        splitRow(index);
        for (uint32 column = 0; column < columns; column++) {
            const auto cell = cellMap[index * columns + column];
            if (cell == nullptr) {
                continue;
            }
            for (auto c = cell->getColumn(); c < (cell->getColumn() + cell->getColumnSpan()); c++) {
                cellMap[index * columns + c] = nullptr;
            }
            destroyCell(cell);
        }
        cellMap.erase(
            cellMap.begin() + static_cast<std::size_t>(index) * columns,
            cellMap.begin() + static_cast<std::size_t>(index + 1) * columns);
        rowHeights.erase(rowHeights.begin() + index);
        rows -= 1;
        for (const auto &cell : cells) {
            if (cell->getRow() > index) {
                cell->_setPosition(cell->getRow() - 1, cell->getColumn());
            }
        }
        layout();
    }

    void Grid::removeColumn(const uint32 index) {
        if (index >= columns) {
            return;
        }
        splitColumn(index);
        for (uint32 row = 0; row < rows; row++) {
            const auto cell = cellMap[row * columns + index];
            if (cell == nullptr) {
                continue;
            }
            for (auto r = cell->getRow(); r < (cell->getRow() + cell->getRowSpan()); r++) {
                cellMap[r * columns + index] = nullptr;
            }
            destroyCell(cell);
        }
        auto newMap = std::vector<std::shared_ptr<GridCell>>{};
        newMap.reserve(static_cast<std::size_t>(rows) * (columns - 1));
        for (uint32 row = 0; row < rows; row++) {
            for (uint32 column = 0; column < columns; column++) {
                if (column != index) {
                    newMap.push_back(cellMap[row * columns + column]);
                }
            }
        }
        cellMap = std::move(newMap);
        columnWidths.erase(columnWidths.begin() + index);
        columns -= 1;
        for (const auto &cell : cells) {
            if (cell->getColumn() > index) {
                cell->_setPosition(cell->getRow(), cell->getColumn() - 1);
            }
        }
        layout();
    }

    void Grid::removeAllRows() {
        const auto removed = cells;
        cells.clear();
        cellMap.clear();
        rowHeights.clear();
        rows = 0;
        for (const auto &cell : removed) {
            remove(cell);
        }
        layout();
    }

    void Grid::clear() {
        removeAllRows();
        columnWidths.clear();
        columns = 0;
        layout();
    }

    void Grid::setRowHeight(
        const uint32 row,
        const float height) {
        if ((row >= rows) || (rowHeights[row] == height)) {
            return;
        }
        rowHeights[row] = height;
        layout();
    }

    float Grid::getRowHeight(const uint32 row) const { return row < rows ? rowHeights[row] : AUTO_SIZE; }

    void Grid::setColumnWidth(
        const uint32 column,
        const float width) {
        if ((column >= columns) || (columnWidths[column] == width)) {
            return;
        }
        columnWidths[column] = width;
        layout();
    }

    float Grid::getColumnWidth(const uint32 column) const {
        return column < columns ? columnWidths[column] : AUTO_SIZE;
    }

    float Grid::getRowRealHeight(const uint32 row) const { return row < rowSizes.size() ? rowSizes[row] : 0.0f; }

    float Grid::getColumnRealWidth(const uint32 column) const {
        return column < columnSizes.size() ? columnSizes[column] : 0.0f;
    }

    float Grid::getRowPosition(const uint32 row) const {
        const auto client = getClientRect();
        if ((row + 1) >= rowOffsets.size()) {
            return client.y;
        }
        return client.y + client.height - rowOffsets[row + 1];
    }

    float Grid::getColumnPosition(const uint32 column) const {
        const auto client = getClientRect();
        if (column >= columnOffsets.size()) {
            return client.x + client.width;
        }
        return client.x + (getEffectiveLayoutDirection() == TextDirection::RTL
                               ? client.width - columnOffsets[column + 1]
                               : columnOffsets[column]);
    }

    std::shared_ptr<GridCell> Grid::getCell(
        const uint32 row,
        const uint32 column) const {
        if ((row >= rows) || (column >= columns)) {
            return nullptr;
        }
        return cellMap[row * columns + column];
    }

    std::shared_ptr<GridCell> Grid::getCellAt(
        const float x,
        const float y) const {
        for (const auto &cell : cells) {
            if (cell->getRect().contains(x, y)) {
                return cell;
            }
        }
        return nullptr;
    }

    bool Grid::merge(
        const uint32 row,
        const uint32 column,
        const uint32 rowSpan,
        const uint32 columnSpan) {
        if ((rowSpan == 0) || (columnSpan == 0)) {
            return false;
        }
        if (((row + rowSpan) > rows) || ((column + columnSpan) > columns)) {
            return false;
        }
        for (auto splitting = true; splitting;) {
            splitting = false;
            for (auto r = row; (r < (row + rowSpan)) && !splitting; r++) {
                for (auto c = column; c < (column + columnSpan); c++) {
                    const auto &cell = cellMap[r * columns + c];
                    if ((cell == nullptr) || !cell->isSpanning()) {
                        continue;
                    }
                    if ((cell->getRow() < row) || ((cell->getRow() + cell->getRowSpan()) > (row + rowSpan)) ||
                        (cell->getColumn() < column) ||
                        ((cell->getColumn() + cell->getColumnSpan()) > (column + columnSpan))) {
                        doSplit(cell);
                        splitting = true;
                        break;
                    }
                }
            }
        }
        const auto master = cellMap[row * columns + column];
        if (master == nullptr) {
            return false;
        }
        for (auto r = row; r < (row + rowSpan); r++) {
            for (auto c = column; c < (column + columnSpan); c++) {
                const auto cell = cellMap[r * columns + c];
                if ((cell == nullptr) || (cell == master)) {
                    continue;
                }
                for (auto rr = cell->getRow(); rr < (cell->getRow() + cell->getRowSpan()); rr++) {
                    for (auto cc = cell->getColumn(); cc < (cell->getColumn() + cell->getColumnSpan()); cc++) {
                        cellMap[rr * columns + cc] = nullptr;
                    }
                }
                destroyCell(cell);
            }
        }
        for (auto r = row; r < (row + rowSpan); r++) {
            for (auto c = column; c < (column + columnSpan); c++) {
                cellMap[r * columns + c] = master;
            }
        }
        master->_setSpan(rowSpan, columnSpan);
        layout();
        return true;
    }

    void Grid::split(
        const uint32 row,
        const uint32 column) {
        const auto cell = getCell(row, column);
        if ((cell == nullptr) || !cell->isSpanning()) {
            return;
        }
        doSplit(cell);
        layout();
    }

    void Grid::reorderRows(const std::vector<uint32> &order) {
        if ((order.size() != rows) || hasRowSpan()) {
            return;
        }
        auto used = std::vector(rows, false);
        for (const auto index : order) {
            if ((index >= rows) || used[index]) {
                return;
            }
            used[index] = true;
        }
        auto newMap = std::vector<std::shared_ptr<GridCell>>(cellMap.size());
        auto newHeights = std::vector<float>(rows);
        for (uint32 row = 0; row < rows; row++) {
            newHeights[row] = rowHeights[order[row]];
            for (uint32 column = 0; column < columns; column++) {
                newMap[row * columns + column] = cellMap[order[row] * columns + column];
            }
        }
        cellMap = std::move(newMap);
        rowHeights = std::move(newHeights);
        renumberRows();
        layout();
    }

    void Grid::swapRows(
        const uint32 first,
        const uint32 second) {
        if ((first == second) || (first >= rows) || (second >= rows)) {
            return;
        }
        auto order = std::vector<uint32>(rows);
        std::iota(order.begin(), order.end(), 0u);
        std::swap(order[first], order[second]);
        reorderRows(order);
    }

    void Grid::moveRow(
        const uint32 from,
        const uint32 to) {
        if ((from == to) || (from >= rows) || (to >= rows)) {
            return;
        }
        auto order = std::vector<uint32>(rows);
        std::iota(order.begin(), order.end(), 0u);
        order.erase(order.begin() + from);
        order.insert(order.begin() + to, from);
        reorderRows(order);
    }

    void Grid::setGridColor(const Color &color) {
        gridColor = color;
        customGridColor = true;
        refresh();
    }

    void Grid::resetGridColor() {
        if (!customGridColor) {
            return;
        }
        customGridColor = false;
        refresh();
    }

    void Grid::setGridVisible(const bool visible) {
        if (gridVisible == visible) {
            return;
        }
        gridVisible = visible;
        refresh();
    }

}
