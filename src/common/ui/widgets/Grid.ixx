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

export module etabli.ui.grid;

import std;
import etabli.context;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.core;
import etabli.ui.grid_cell;
import etabli.ui.panel;

export namespace etabli::ui {

    /**
     * %A grid of GridCell.
     */
    class Grid : public Panel {
    public:
        //! Height of a row or width of a column sharing the remaining space
        static constexpr float AUTO_SIZE{0.0f};

        /**
         * Creates a grid.
         *
         * The rows and the columns are created when the grid is added to a Window.
         * @param rows Initial number of rows, all sized with #AUTO_SIZE.
         * @param columns Initial number of columns, all sized with #AUTO_SIZE.
         */
        Grid(
            uint32 rows = 0,
            uint32 columns = 0);

        /**
         * Sets the UI resources of the widgets created by the grid.
         */
        void setResources(const std::string &resCell);

        /**
         * Returns the number of rows.
         */
        auto getRowCount() const { return rows; }

        /**
         * Returns the number of columns.
         */
        auto getColumnCount() const { return columns; }

        /**
         * Appends a row at the bottom of the grid.
         * @param height Height of the row or #AUTO_SIZE.
         * @return The index (0-based) of the added row.
         */
        uint32 addRow(float height = AUTO_SIZE);

        /**
         * Appends a column at the right of the grid.
         * @param width Width of the column or #AUTO_SIZE.
         * @return The index (0-based) of the added column.
         */
        uint32 addColumn(float width = AUTO_SIZE);

        /**
         * Inserts a row (the rows below being shifted down).
         *
         * The cells spanning across the insertion point are split.
         * @param index Index of the inserted row clamped to the number of rows.
         * @param height Height of the row, or #AUTO_SIZE.
         */
        void insertRow(
            uint32 index,
            float height = AUTO_SIZE);

        /**
         * Inserts a column (the columns at its right being shifted right).
         *
         * The cells spanning across the insertion point are split.
         * @param index Index of the inserted column clamped to the number of columns.
         * @param width Width of the column, or #AUTO_SIZE.
         */
        void insertColumn(
            uint32 index,
            float width = AUTO_SIZE);

        /**
         * Removes a row & the cells it displays (the rows below being shifted up).
         *
         * The cells spanning across the removed row are split.
         */
        void removeRow(uint32 index);

        /**
         * Removes a column & the cells it displays (the columns at its right being shifted left).
         *
         * The cells spanning across the removed column are split.
         */
        void removeColumn(uint32 index);

        /**
         * Removes all the rows & the cells they display.
         */
        void removeAllRows();

        /**
         * Removes all the rows, all the columns and all the cells.
         */
        void clear();

        /**
         * Sets the height of a ro, or #AUTO_SIZE to share the remaining space.
         */
        void setRowHeight(
            uint32 row,
            float height);

        /**
         * Returns the height requested for a row or #AUTO_SIZE.
         */
        float getRowHeight(uint32 row) const;

        /**
         * Sets the width of a column or #AUTO_SIZE to share the remaining space.
         */
        void setColumnWidth(
            uint32 column,
            float width);

        /**
         * Returns the width requested for a column or #AUTO_SIZE.
         */
        float getColumnWidth(uint32 column) const;

        /**
         * Returns the height currently used by a row #AUTO_SIZE rows included.
         */
        float getRowRealHeight(uint32 row) const;

        /**
         * Returns the width currently used by a column #AUTO_SIZE columns included.
         */
        float getColumnRealWidth(uint32 column) const;

        /**
         * Returns the Y coordinate of the bottom border of a row.
         */
        float getRowPosition(uint32 row) const;

        /**
         * Returns the X coordinate of the left border of a column.
         */
        float getColumnPosition(uint32 column) const;

        /**
         * Returns the cell displaying a given position spans included or nullptr
         * for an invalid position.
         */
        std::shared_ptr<GridCell> getCell(
            uint32 row,
            uint32 column) const;

        /**
         * Returns the cell displayed at a given position of the UI or nullptr.
         */
        std::shared_ptr<GridCell> getCellAt(
            float x,
            float y) const;

        /**
         * Returns all the cells of the grid in creation order.
         */
        const auto &getCells() const { return cells; }

        /**
         * Merges a rectangle of cells into the cell at its top-left position.
         *
         * @param row Row of the top-left position of the rectangle.
         * @param column Column of the top-left position of the rectangle.
         * @param rowSpan Number of rows of the rectangle.
         * @param columnSpan Number of columns of the rectangle.
         * @return False if the rectangle is not inside the grid.
         */
        bool merge(
            uint32 row,
            uint32 column,
            uint32 rowSpan,
            uint32 columnSpan);

        /**
         * Removes the span of the cell displaying a given position.
         *
         * The positions previously covered by the span get new empty cells.
         */
        void split(
            uint32 row,
            uint32 column);

        /**
         * Exchanges two rows with the widgets they display and their heights.
         *
         * Does nothing if a cell spans several rows.
         */
        void swapRows(
            uint32 first,
            uint32 second);

        /**
         * Moves a row to another index with the widgets it displays and its height.
         *
         * Does nothing if a cell spans several rows.
         */
        void moveRow(
            uint32 from,
            uint32 to);

        /**
         * Reorders all the rows with the widgets they display and their heights.
         *
         * Does nothing if a cell spans several rows.
         * @param order Indexes of the current rows in their new display order.
         */
        void reorderRows(const std::vector<uint32> &order);

        /**
         * Sets the color of the lines drawn between the cells.
         */
        void setGridColor(const Color &color);

        /**
         * Returns the color set with setGridColor().
         */
        auto getGridColor() const { return gridColor; }

        /**
         * Returns true if a color was set with setGridColor().
         */
        auto hasGridColor() const { return customGridColor; }

        /**
         * Draws the lines between the cells with the color of the Style.
         */
        void resetGridColor();

        /**
         * Shows or hides the lines drawn between the cells.
         */
        void setGridVisible(bool visible = true);

        /**
         * Returns true if the lines between the cells are drawn.
         */
        auto isGridVisible() const { return gridVisible; }

        /**
         * Returns the rectangle of the grid without its borders & padding.
         */
        Rect getClientRect() const;

        void onResize() override;

    private:
        uint32 rows{0};
        uint32 columns{0};
        uint32 initialRows;
        uint32 initialColumns;
        bool initialised{false};
        bool gridVisible{true};
        bool customGridColor{false};
        Color gridColor{0, 0, 0, 0};
        std::string cellResource;
        std::vector<float> rowHeights;
        std::vector<float> columnWidths;
        std::vector<float> rowSizes;
        std::vector<float> columnSizes;
        std::vector<float> rowOffsets;
        std::vector<float> columnOffsets;
        std::vector<std::shared_ptr<GridCell>> cellMap;
        std::vector<std::shared_ptr<GridCell>> cells;

        void layout();

        void computeSizes();

        static void computeAxis(
            const std::vector<float> &requested,
            std::vector<float> &sizes,
            std::vector<float> &offsets,
            float available);

        std::shared_ptr<GridCell> createCell(
            uint32 row,
            uint32 column);

        void destroyCell(const std::shared_ptr<GridCell> &cell);

        void doSplit(const std::shared_ptr<GridCell> &cell);

        void splitRow(uint32 row);

        void splitColumn(uint32 column);

        bool hasRowSpan() const;

        void renumberRows() const;
    };

}
