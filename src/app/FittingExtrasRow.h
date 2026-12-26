// Lane fittings1 (docs/lanes/fittings1.md): the properties panel's row of an opening for what goes with its fitting: 雨戸・窓シャッター
// with the sizes of its 戸袋 or case, a シャッター's case, 上吊り of a sliding door, and what is in the way.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

class QWidget;

namespace sbr::app {
// Null: nothing of these goes with this fitting. `edited` is given the whole fitting as it is to be.
QWidget* fittingExtrasRow(const nlohmann::json& current, int index, bool enabled, const std::vector<std::string>& problems,
                          const std::function<void(const nlohmann::json&)>& edited);
}  // namespace sbr::app
