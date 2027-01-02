#pragma once
// docs/lanes/drawsmall.md: laying out the 空気の流れ arrows (not public).

#include <map>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::draw::detail {

// A2-2: the view's airflows as arrows on the sheet (scale: sheet units per paper mm), each clear of the symbols at its
// ends, movable by hand by its line (labelKey kind "airflow"; `placed` as SheetSpec::labelPlacements).
void placeAirflows(std::vector<Item>& items, const View& view, const std::map<std::string, gp_Vec2d>& placed, double scale);

}  // namespace sbr::draw::detail
