// Lane uifix (docs/lanes/uifix.md): the column widths of a table whose columns were never given a width.
// Qt's default gives every column the same 100 px or so whatever it holds, so at 175 % display a combo box's
// words (「（ほかの部材すべて）」) or a header (「等級・規格」) were cut while the right of the table stayed empty.
#pragma once

class QTableView;

namespace sbr::app {

// Each column as wide as its header and its widest cell (a cell's widget included; a combo box counts the choice it
// shows, its list opening as wide as its longest choice: docs/lanes/uifix2.md), so no
// word is cut; what is left of the table's width goes to the last column (it is sized here, as the header's own
// stretch was not redone for a table on a tab opened later and the right stayed empty). Done now, again
// when the table is first shown (the style and fonts are final then), and a column grows when a row is added or
// a cell changes so that it no longer fits. A width the person drags is kept: the columns only grow after that.
void fitColumnsToContents(QTableView* table);

// The width the whole table needs to show every column without a horizontal scroll bar (row numbers, columns,
// frame and the vertical scroll bar). A dialog can grow to it.
int tableWidthNeeded(const QTableView* table);

}  // namespace sbr::app
