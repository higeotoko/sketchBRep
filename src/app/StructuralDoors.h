// Lane structgui3 (docs/lanes/structurecalc.md): from a thing the 許容応力度計算 waits for (StructuralSteps.h) to the field it is typed in, in one press: the window
// of its chapter, its tab, its field, with a line at the top of the window that says what is being given. What is chosen in the model (the
// 金物's marks, a shape to put right) goes to the members instead.
#pragma once
#include <QString>
#include <string>
#include <vector>

#include "sbr/doc/Object.h"

namespace sbr::app {
class MainWindow;
struct StructuralDoor {
  QString action;  // a menu's action (its object name), or
  QString place;   // a place of MainWindow::openInputPlace, or
  bool members = false, attributes = false;  // the members that wait, shown in 3D (attributes: and their attributes in the panel)
  QString field;   // the field in the window
  bool opens() const { return !action.isEmpty() || !place.isEmpty() || members; }
};
StructuralDoor structuralDoorOf(const std::string& text, const std::string& chapter);
// The chapter's own window: the menu's action; empty: none.
QString structuralChapterAction(const std::string& chapter);
// `text`: shown at the top of the window, without the AI's words. Comes back when the window is closed: with why it did
// not come up (the site's values need the 敷地境界 first), else empty.
// Lane structwalk1 (docs/lanes/structurecalc.md): `also`: what else the same window is asked for: listed under it, each with a way to its field (the window was
// opened again, and everything worked out again, for each of them). Where another window holds the same answer already (多雪区域), a press writes it here.
struct StructuralAsk {
  QString text, field;
};
QString openStructuralDoor(MainWindow* window, const StructuralDoor& door, const QString& text, const std::vector<doc::ObjectId>& members, const std::vector<StructuralAsk>& also = {});
// Whether two doors open one window (the 構造・材料 window is one, whatever its tab).
bool sameStructuralWindow(const StructuralDoor& a, const StructuralDoor& b);
}  // namespace sbr::app
