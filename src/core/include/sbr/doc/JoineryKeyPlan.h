// Lane workdraw1 (docs/lanes/workdraw1.md): the construction set's 建具キープラン: each storey's plan drawn light with the
// 建具表's own marks (OpeningRow::mark, never made again here) at the openings, each opening on one storey's plan.
#pragma once
#include <optional>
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
// Lane refcompare5: the storey's plan drawn light, its rooms' names and nothing else on it, for a sheet that puts its own things
// over it (this one, the 換気・空調図); none when the plan cannot be made. And the storey of a 平面図's title: 「1FL」, may be empty.
std::optional<draw::View> lightStoreyPlan(const Document& document, draw::ViewSpec floorPlan, const std::string& title, double scale);
std::string storeyOfPlanTitle(const std::string& title);
// `floorPlans`: the storeys' 平面図 as the set plans them (draw::planView, 1100 over the floor), lowest first; `paper` "A3",
// "auto". All at one scale, the largest every storey fits at. A storey with no opening has none.
std::vector<JoineryKeyPlan> joineryKeyPlans(const Document& document, const std::vector<draw::ViewSpec>& floorPlans, const std::string& paper);
// The 建具表's openings of each of the floor plans, in the schedule's order: every opening once.
std::vector<std::vector<OpeningRow>> openingsByStorey(const Document& document, const std::vector<draw::ViewSpec>& floorPlans);
}  // namespace sbr::doc
