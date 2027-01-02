// Lane beam2 (docs/lanes/structurecalc.md): the pages 「梁：欠き取り・耐力壁・仕口・たわみ」 and its inputs in 柱と梁の検定's window.
#pragma once

#include <functional>

class QLabel;
class QTabWidget;

namespace sbr::doc {
class Modeler;
}

namespace sbr::app {
// Adds the two pages; what comes back works the table out again (after the window's other inputs changed).
// `changed`: called after these inputs were put in (what leans on them).
std::function<void()> addBeamDetailTabs(QTabWidget* tabs, doc::Modeler& modeler, QLabel* message, std::function<void()> changed = {});
}  // namespace sbr::app
