// Lane workdraw1 (docs/lanes/workdraw1.md): the construction set's 建具キープラン: each storey's plan drawn light with the
// 建具表's own marks (OpeningRow::mark, never made again here) at the openings, each opening on one storey's plan.
#pragma once
#include <string>
#include <vector>

#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
struct JoineryKeyPlan {
  std::string name;  // 「1FL 建具キープラン」
  draw::View view;   // made for `scale`
  double scale = 50.0;
};
std::string joineryKeyPlanTitle(const std::string& storey);
// `floorPlans`: the storeys' 平面図 as the set plans them (draw::planView, 1100 over the floor), lowest first; `paper` "A3",
// "auto". All at one scale, the largest every storey fits at. A storey with no opening has none.
std::vector<JoineryKeyPlan> joineryKeyPlans(const Document& document, const std::vector<draw::ViewSpec>& floorPlans, const std::string& paper);
// The 建具表's openings of each of the floor plans, in the schedule's order: every opening once.
std::vector<std::vector<OpeningRow>> openingsByStorey(const Document& document, const std::vector<draw::ViewSpec>& floorPlans);
}  // namespace sbr::doc
