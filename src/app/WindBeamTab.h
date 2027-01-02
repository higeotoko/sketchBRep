// Lane windbeam1 (docs/lanes/structurecalc.md): the pages 「耐風梁・外周の柱・梁の軸力」 and its inputs in 柱と梁の検定's window.
#pragma once

#include <functional>

class QLabel;
class QTabWidget;

namespace sbr::doc {
class Modeler;
}

namespace sbr::app {
// Adds the two pages; what comes back works the table out again (after the window's other inputs changed).
std::function<void()> addWindBeamTabs(QTabWidget* tabs, doc::Modeler& modeler, QLabel* message);
}  // namespace sbr::app
