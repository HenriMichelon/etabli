module etabli.ui.table;

import etabli.utils;
import std;

import etabli.ui.alignment;
import etabli.ui.event;
import etabli.ui.text;

namespace etabli::ui {

    Table::Table() : Widget{TABLE} {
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
        grid = create<Grid>(resGrid, Alignment::FILL);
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
        updateIndicators();
        updateHeader();
    }

    void Table::removeAllColumns() {
        for (const auto &column : columns) {
            header->remove(column.header);
        }
        columns.clear();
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
        grid->setColumnWidth(static_cast<uint32>(index), width);
        updateHeader();
    }

    float Table::getColumnWidth(const int32 index) const {
        if ((index < 0) || (index >= getColumnCount())) {
            return 0.0f;
        }
        return grid->getColumnRealWidth(static_cast<uint32>(index));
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

    void Table::onResize() { updateHeader(); }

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
        if ((button == MouseButton::left) && isEnabled() && isVisible()) {
            if (const auto index = getGripAt(x, y); index != NO_COLUMN) {
                resizedColumn = index;
                resizeStartX = x;
                resizeStartWidth = grid->getColumnRealWidth(index);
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
        if (resizedColumn != NO_COLUMN) {
            setColumnWidth(
                resizedColumn,
                std::max(
                    MIN_COLUMN_WIDTH,
                    resizeStartWidth +
                        (getEffectiveLayoutDirection() == TextDirection::RTL ? resizeStartX - x : x - resizeStartX)));
            return true;
        }
        if (isEnabled() && isVisible()) {
            setCursor(getGripAt(x, y) == NO_COLUMN ? MouseCursor::arrow : MouseCursor::resizeHorizontal);
        }
        return Widget::eventMouseMove(buttonsState, x, y);
    }

    bool Table::eventMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (resizedColumn != NO_COLUMN) {
            const auto index = resizedColumn;
            resizedColumn = NO_COLUMN;
            mouseMoveOnFocus = false;
            setPushed(false);
            setCursor(getGripAt(x, y) == NO_COLUMN ? MouseCursor::arrow : MouseCursor::resizeHorizontal);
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
