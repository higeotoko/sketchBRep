#pragma once
// C9-1 (docs/406 §7, docs/lanes/ux4.md): the plan's drawing grid (WorkGrid.h) on the screen.
//   - the status bar's view bar: a "グリッド" button (pitch shown; its menu: snap on / off, 910 / 455 / 303 / 1000,
//     a pitch typed in);
//   - the 表示 menu: the same items under グリッドと作業軸;
//   - 段4: the work axis (two clicks, a typed angle, back to the model's axes).
// Every change goes through doc::setWorkGrid (one undo step, saved with the project), as the AI's set_work_grid.
#include <functional>

#include <QString>

class QMenu;
class QToolButton;
class QWidget;

namespace sbr::doc {
class Modeler;
}

namespace sbr::app {

struct WorkGridUiHost {
  std::function<void(const QString&)> status;  // what happened, in the status bar
  std::function<void(const QString&)> error;   // a value not taken
  std::function<void()> pickAxis;              // 段4: start the two-click work axis tool
};

// Fills `menu` with the grid's items as they are now (call on aboutToShow).
void fillWorkGridMenu(QMenu* menu, doc::Modeler& modeler, const WorkGridUiHost& host);
// The view bar's button ("workGridButton"): its text follows the project's grid.
QToolButton* makeWorkGridButton(QWidget* parent, doc::Modeler& modeler, const WorkGridUiHost& host);
// What the button reads: "グリッド 455 ▾" (snap on) or "グリッド 切 ▾", with "・軸 30°" while the work axis is turned.
QString workGridButtonText(const doc::Modeler& modeler);

}  // namespace sbr::app
