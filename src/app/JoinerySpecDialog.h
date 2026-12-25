// Lane refcompare5 (docs/lanes/refcompare5.md): 材質・仕上げ／色・金物・網戸・備考 of the 建具 with the marks chosen in the
// 建具表 window, for all their openings at once (Modeler::setJoinerySpec: one undo step).
#pragma once

#include <string>
#include <vector>

#include <QString>

class QWidget;
namespace sbr::doc {
class Modeler;
}

namespace sbr::app {
// What was done, for the status line; empty when nothing was changed.
QString askJoinerySpec(QWidget* parent, doc::Modeler& modeler, const std::vector<std::string>& marks);
}  // namespace sbr::app
