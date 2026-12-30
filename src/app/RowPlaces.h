#pragma once
// Lane uiwin5 (docs/lanes/uiwin5.md): from a row of a window's list to the thing it is about. The lists selected it behind the
// window, where nobody saw it; 「この場所を見る」 closes the window, brings it into view and lights it, and the window opens again
// on the same row.
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <QString>

#include "sbr/doc/Document.h"

class QAbstractButton;
class QDialog;
class QDialogButtonBox;
class QPushButton;
class QTableWidget;
class QTabWidget;

namespace sbr::app {

struct RowPlace {
  std::vector<doc::ObjectId> things;                       // members, rooms, walls ...
  std::vector<std::pair<doc::ObjectId, std::string>> openings;  // (wall, opening id): the opening itself, not its wall
  bool empty() const { return things.empty() && openings.empty(); }
};

// What a row of a table of the 「表」 window (by the table's objectName) is about. canPlace: whether its rows are about things at
// all (a storey's total is not). Empty: this row is about none (a total, a note).
bool canPlace(const QString& table);
RowPlace placeOfRow(const doc::Document& document, const QString& table, int row);

// The states' words of a table in their colours with their marks, long cells cut with the whole in the tooltip.
void markStates(QTableWidget* table);

// The 「表」 window: its tables by name at the left (the tabs were behind the arrows), the notes under a table no taller than they
// may be, the states marked.
void arrangeSchedules(QDialog* dialog, QTabWidget* tabs);

}  // namespace sbr::app
