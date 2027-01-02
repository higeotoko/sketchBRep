#pragma once
// Lane gui3: an undo step's name (the core's English, also read by the AI) in the screen's Japanese.
#include <string>

#include <QString>

namespace sbr::app {
QString stepName(const std::string& name);
}  // namespace sbr::app
