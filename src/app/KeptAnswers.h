#pragma once

// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): a window that writes a whole input again from its fields took away the values
// it has no field for (given through MCP). These put them back.
#include <nlohmann/json.hpp>

namespace sbr::app::kept {

// The keys of `before` that `written` has not and that are not in `shown` (the fields of the window: empty there is empty).
nlohmann::json others(nlohmann::json written, const nlohmann::json& before, std::initializer_list<const char*> shown);
// 地区計画・建築協定 as the window writes them ({district, agreement}), with what `before` had and the window does not show.
// `northRows`: how many rows of the 北側 limits the window shows.
nlohmann::json districtPlan(nlohmann::json written, const nlohmann::json& before, std::size_t northRows);

}  // namespace sbr::app::kept
