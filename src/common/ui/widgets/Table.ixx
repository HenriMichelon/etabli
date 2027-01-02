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

export module etabli.ui.table;

import std;
import etabli.ui.scroll_bar;
import etabli.context;
import etabli.window_event;
import etabli.native_window;
import etabli.types;
import etabli.ui.selection;
import etabli.ui.arrow;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.grid;
import etabli.ui.grid_cell;

export namespace etabli::ui {

    /**
     * %A Grid with a row of column headers.
     */
    class Table : public Widget {
    public:
        //! No column is sortedn
        static constexpr int32 NO_COLUMN{-1};
        static constexpr int32 NO_ROW{-1};

        using CellFactory = std::function<std::shared_ptr<Widget>(int32 row, int32 column)>;

        //! Default height of the row of headers
        static constexpr float DEFAULT_HEADER_HEIGHT{20.0f};

        //! Default height of a row of the grid
        static constexpr float DEFAULT_ROW_HEIGHT{20.0f};

        //! Default width of the area used to drag the border between two columns
        static constexpr float DEFAULT_GRIP_WIDTH{6.0f};

        //! Smallest width a column can be resized to
        static constexpr float MIN_COLUMN_WIDTH{8.0f};

        /**
         * Direction of the sort of a column.
         */
        enum class SortOrder {
            //! The column is not sorted
            NONE,
            //! The column is sorted from the smallest to the greatest value
            ASCENDING,
            //! The column is sorted from the greatest to the smallest value
            DESCENDING,
        };

        /**
         * %A column of the table.
         */
        struct Column {
            std::shared_ptr<Button> header;   //!< Clickable header of the column
            std::shared_ptr<Widget> title;    //!< Widget displayed by the header
            std::shared_ptr<Arrow> indicator; //!< Arrow displaying the sort direction
            bool sortable{true};              //!< True if clicking the header sorts the table
            bool resizable{true};             //!< True if the width can be changed with the mouse
        };

        /**
         * Creates an empty table.
         */
        Table(
            std::optional<std::string> rowSelectionResource = std::nullopt,
            std::shared_ptr<VScrollBar> rowScroll = {});

        /**
         * Sets the UI resources of the widgets created by the table.
         * @param resHeader Resource string of the header buttons.
         * @param resGrid Resource string of the Grid.
         * @param resArrow Resource string of the sort direction indicators.
         */
        void setResources(
            const std::string &resHeader,
            const std::string &resGrid,
            const std::string &resArrow);

        /**
         * Appends a column at the right of the last column.
         * @param title Text of the header.
         * @param width Width of the column, or Grid::AUTO_SIZE.
         * @param sortable True if clicking the header sorts the table.
         * @param resizable True if the width can be changed with the mouse.
         * @return The index (0-based) of the added column.
         */
        int32 addColumn(
            const std::string &title,
            float width = Grid::AUTO_SIZE,
            bool sortable = true,
            bool resizable = true);

        /**
         * Appends a column at the right of the last column.
         * @param title Widget displayed by the header.
         * @param width Width of the column, or Grid::AUTO_SIZE.
         * @param sortable True if clicking the header sorts the table.
         * @param resizable True if the width can be changed with the mouse.
         * @return The index (0-based) of the added column.
         */
        int32 addColumn(
            const std::shared_ptr<Widget> &title,
            float width = Grid::AUTO_SIZE,
            bool sortable = true,
            bool resizable = true);

        /**
         * Removes a column.
         */
        void removeColumn(int32 index);

        /**
         * Removes all the columns.
         */
        void removeAllColumns();

        /**
         * Returns the number of columns.
         */
        int32 getColumnCount() const { return static_cast<int32>(columns.size()); }

        /**
         * Returns the columns in display order.
         */
        const auto &getColumns() const { return columns; }

        /**
         * Returns the header of a column or nullptr for an invalid index.
         */
        std::shared_ptr<Button> getColumnHeader(int32 index) const;

        /**
         * Returns the widget displayed by the header of a column or nullptr for
         * an invalid index.
         */
        template <typename T = Widget> std::shared_ptr<T> getColumnTitle(int32 index) const;

        /**
         * Returns the index of the column displayed at a given position or #NO_COLUMN.
         */
        int32 getColumnAt(float x) const;

        void setHandCursorEnabled(bool enabled) { handCursorEnabled = enabled; }

        void setRowOpensOnClick(std::function<bool(int32)> predicate) { rowOpensOnClick = std::move(predicate); }

        /**
         * Sets the width of a column or Grid::AUTO_SIZE to share the remaining space.
         */
        void setColumnWidth(
            int32 index,
            float width);

        /**
         * Returns the width currently used by a column.
         */
        float getColumnWidth(int32 index) const;

        void setColumnFitOrder(std::vector<int32> order);

        /**
         * Sets whether clicking the header of a column sorts the table.
         */
        void setColumnSortable(
            int32 index,
            bool sortable = true);

        /**
         * Returns true if clicking the header of a column sorts the table.
         */
        bool isColumnSortable(int32 index) const;

        /**
         * Sets whether the width of a column can be changed with the mouse.
         */
        void setColumnResizable(
            int32 index,
            bool resizable = true);

        /**
         * Returns true if the width of a column can be changed with the mouse.
         */
        bool isColumnResizable(int32 index) const;

        /**
         * Appends a row at the bottom of the table.
         * @param height Height of the row, or 0 to use the default row height.
         * @return The index (0-based) of the added row.
         */
        int32 addRow(float height = 0.0f) const;

        /**
         * Inserts a row, the rows below being shifted down.
         * @param index Index of the inserted row, clamped to the number of rows.
         * @param height Height of the row, or 0 to use the default row height.
         */
        void insertRow(
            int32 index,
            float height = 0.0f) const;

        /**
         * Removes a row.
         */
        void removeRow(int32 index) const;

        /**
         * Removes all the rows.
         */
        void removeAllRows() const;

        /**
         * Returns the number of rows.
         */
        int32 getRowCount() const;

        /**
         * Sets the height of a row or Grid::AUTO_SIZE to share the remaining space.
         */
        void setRowHeight(
            int32 index,
            float height) const;

        /**
         * Returns the height requested for a row.
         */
        float getRowHeight(int32 index) const;

        /**
         * Sets the height given to the rows added without an explicit height.
         */
        void setDefaultRowHeight(float height);

        void setFontScale(float scale) override;

        /**
         * Returns the height given to the rows added without an explicit height.
         */
        auto getDefaultRowHeight() const { return rowHeight; }

        /**
         * Returns the cell at a given position of the table or nullptr.
         */
        std::shared_ptr<GridCell> getCell(
            int32 row,
            int32 column) const;

        /**
         * Changes the sorted column and the sort direction.
         *
         * The rows are **not** reordered, use sortRows() or one of the reordering
         * methods of the Grid for that.
         * @param column Column to sort, or #NO_COLUMN to remove the sort.
         * @param order Direction of the sort.
         */
        void sort(
            int32 column,
            SortOrder order);

        /**
         * Reorders the rows by comparing the cells of a column.
         *
         * The comparator is called with the two cells to compare  must return
         * true if the first one must be displayed above the second one when the
         * table is sorted in the SortOrder::ASCENDING direction.
         *
         * Does nothing if a cell of the grid spans several rows.
         */
        void sortRows(
            int32 column,
            const std::function<bool(
                const GridCell &,
                const GridCell &)> &comparator) const;

        /**
         * Returns the index of the sorted column or #NO_COLUMN.
         */
        auto getSortedColumn() const { return sortedColumn; }

        /**
         * Returns the direction of the sort of the sorted column.
         */
        auto getSortOrder() const { return sortOrder; }

        /**
         * Sets the height of the row of headers or 0 to compute it from the
         * height of the titles.
         */
        void setHeaderHeight(float height);

        /**
         * Returns the height of the row of headers.
         */
        auto getHeaderHeight() const { return headerHeight; }

        /**
         * Sets the width of the area used to drag the border between two columns.
         */
        void setGripWidth(float width);

        /**
         * Returns the width of the area used to drag the border between two columns.
         */
        auto getGripWidth() const { return gripWidth; }

        /**
         * Returns the grid displaying the content of the table.
         */
        const auto &getGrid() const { return grid; }

        /**
         * Returns the widget holding the headers of the columns.
         */
        const auto &getHeader() const { return header; }

        void setRowModel(
            int32 count,
            CellFactory factory,
            int32 selection = NO_ROW);
        void setAreaSelectionResource(std::string resource) { areaSelectionResource = std::move(resource); }
        void setMultiSelectionEnabled(bool enabled) { multiSelectionEnabled = enabled; }
        void setClearSelectionOnClick(bool enabled) {
            clearSelectionOnClick = enabled;
            clickedRow = NO_ROW;
        }
        const std::set<int32> &getSelectedIndices() const { return selectionState.indices; }
        void setSelectedIndices(std::set<int32> indices);
        int32 getSelectedRow() const { return selectedRow; }
        void setSelectedRow(int32 row);
        void clearSelection();
        int32 getRowAt(
            float x,
            float y) const;
        int32 getModelRowCount() const { return modelRowCount; }

        void onResize() override;
        bool onKeyDown(KeyCode key) override;

        void onHide() override;

        void onDetach() override;
        void onLostFocus() override;

    protected:
        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

        bool eventMouseMove(
            uint32 buttonsState,
            float x,
            float y) override;

        void eventMouseLeave() override;

    private:
        float headerHeight{0.0f};
        float rowHeight{DEFAULT_ROW_HEIGHT};
        float gripWidth{DEFAULT_GRIP_WIDTH};
        int32 sortedColumn{NO_COLUMN};
        SortOrder sortOrder{SortOrder::NONE};
        int32 resizedColumn{NO_COLUMN};
        float resizeStartX{0.0f};
        float resizeStartWidth{0.0f};
        std::vector<int32> columnFitOrder;
        std::vector<float> preferredColumnWidths;
        std::vector<float> resizeStartColumnWidths;
        MouseCursor cursor{MouseCursor::arrow};
        bool handCursorEnabled{};
        std::function<bool(int32)> rowOpensOnClick;
        std::string headerResource;
        std::string arrowResource;
        std::shared_ptr<Widget> header;
        std::shared_ptr<Grid> grid;
        std::vector<Column> columns;
        std::optional<std::string> rowSelectionResource;
        std::shared_ptr<VScrollBar> rowScroll;
        CellFactory cellFactory;
        int32 modelRowCount{};
        int32 visibleRowCount{};
        int32 firstRow{};
        ItemSelection selectionState;
        AreaSelection areaSelection;
        std::string areaSelectionResource;
        bool multiSelectionEnabled{};
        bool clearSelectionOnClick{};
        int32 selectedRow{NO_ROW};
        int32 clickedRow{NO_ROW};
        std::chrono::steady_clock::time_point lastClick{};

        void updateAreaSelection(
            float x,
            float y);
        void endAreaSelection();

        float getColumnAreaWidth() const;
        void applyColumnWidths(const std::vector<float> &widths);
        void fitColumns();
        void resizeFittedColumn(float delta);
        void updateRowViewport();
        void renderRows();
        void updateRowSelection();
        void revealSelectedRow();
        void selectRow(
            int32 row,
            KeyModifiers modifiers);
        void updateSelectedRow();
        bool handleRowMouseDown(
            MouseButton button,
            float x,
            float y);

        void updateHeader() const;

        void updateIndicators();

        void toggleSort(int32 index);

        float getAutoHeaderHeight() const;

        int32 getGripAt(
            float x,
            float y) const;

        MouseCursor getHoverCursor(
            float x,
            float y) const;

        void setCursor(MouseCursor cursor);

        void resetCursor();

        int32 getPushedHeaderAt(
            float x,
            float y) const;
    };

    template <typename T> std::shared_ptr<T> Table::getColumnTitle(const int32 index) const {
        if ((index < 0) || (index >= getColumnCount())) {
            return nullptr;
        }
        return std::dynamic_pointer_cast<T>(columns[index].title);
    }

}
