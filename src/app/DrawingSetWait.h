#pragma once
// Lane uifuzz1 (docs/lanes/uifuzz1.md): 図面一式 made for a window that needs it whole (省エネ適判の図書の照合, the 提出前
// check). On the screen's thread a whole house's set stopped everything for 29 s with no way out; here it is made from a copy
// of the model on the side, with how far it is and 中止.
#include <optional>

#include "sbr/doc/Schedules.h"

class QWidget;

namespace sbr::app {

// Nothing: the person pressed 中止. One made in a moment shows no window.
std::optional<Result<doc::DrawingSet>> drawingSetWithWait(QWidget* parent, const doc::Document& document, const doc::DrawingSetSpec& spec);

}  // namespace sbr::app
