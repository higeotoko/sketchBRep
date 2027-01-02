// Lane plainset1 (docs/lanes/plainset1.md): the 地盤面算定図, a drawing of its own (施行規則 第1条の3 表一「地盤面算定表」: 建築物が周囲の地面と
// 接する各位置の高さ, 地盤面を算定するための算式): the building's outline, the points with their heights, the sides' lengths and the
// grid lines; nothing of the 配置図 (roads, fences, drains, the 延焼 lines, the roof).
#pragma once

#include "sbr/doc/GroundLevel.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc::detail {
draw::View groundLevelView(const Document& document, const GroundLevelStudy& study, double scale);
// The model's grid lines on a plan drawn in the model's X and Y.
std::vector<draw::GridMark> planGrids(const Document& document);
}  // namespace sbr::doc::detail
