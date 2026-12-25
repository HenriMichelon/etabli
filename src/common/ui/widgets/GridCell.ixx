export module etabli.ui.grid_cell;

import etabli.context;
import etabli.types;
import etabli.ui.core;
import etabli.ui.panel;

export namespace etabli::ui {

    /**
     * %A cell of a Grid.
     */
    class GridCell : public Widget {
    public:
        GridCell(
            const uint32 row = 0,
            const uint32 column = 0,
            const uint32 rowSpan = 1,
            const uint32 columnSpan = 1)
            : Widget{GRIDCELL},
              row{row},
              column{column},
              rowSpan{rowSpan == 0 ? 1 : rowSpan},
              columnSpan{columnSpan == 0 ? 1 : columnSpan} {
            setPadding(2.0f);
        }

        /**
         * Returns the row of the cell 0 being the top row.
         */
        auto getRow() const { return row; }

        /**
         * Returns the column of the cell 0 being the leftmost column.
         */
        auto getColumn() const { return column; }

        /**
         * Returns the number of rows covered by the cell.
         */
        auto getRowSpan() const { return rowSpan; }

        /**
         * Returns the number of columns covered by the cell.
         */
        auto getColumnSpan() const { return columnSpan; }

        /**
         * Returns true if the cell covers more than one position of the Grid.
         */
        bool isSpanning() const { return (rowSpan > 1) || (columnSpan > 1); }

        /**
         * Returns true if the cell covers a given position of the Grid.
         */
        bool covers(
            const uint32 row,
            const uint32 column) const {
            return (row >= this->row) && (row < (this->row + rowSpan)) && (column >= this->column) &&
                   (column < (this->column + columnSpan));
        }

        void _setPosition(
            const uint32 row,
            const uint32 column) {
            this->row = row;
            this->column = column;
        }

        void _setSpan(
            const uint32 rowSpan,
            const uint32 columnSpan) {
            this->rowSpan = rowSpan == 0 ? 1 : rowSpan;
            this->columnSpan = columnSpan == 0 ? 1 : columnSpan;
        }

    private:
        uint32 row;
        uint32 column;
        uint32 rowSpan;
        uint32 columnSpan;
    };

}
