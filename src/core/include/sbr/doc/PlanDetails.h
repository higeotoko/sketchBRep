// Lane plandetail (docs/lanes/plandetail.md): the plan details (平面詳細図) of the construction set, one per storey at 1:50.
//
// The storey's floor plan grown, not a drawing of its own: the same cut, openings, fixtures, stairs and steps (makeView),
// with the walls' layers told apart, and without what is the application's (延焼ライン, 防火区画, 筋かい, 防, 空気の流れ, the
// rooms' areas). Added here: the rooms' clear sizes between the finished faces (内法), the columns and openings off the grid
// lines, the walls' and floors' symbols (部位の構成表's, BuildUps.h) and the openings' (建具表's). Every one of them is placed in
// one pass on what is drawn already, so no word lies on a line or another word; what finds no place is named in the notes.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The view's preset (draw::ViewSpec::framingPreset).
inline constexpr const char* kPlanDetailPreset = "plan_detail";
inline bool planDetail(const draw::ViewSpec& spec) { return spec.framingPreset == kPlanDetailPreset; }
// A storey's plan as people read one (the 平面図 or its detail), not a named 伏図.
inline bool storeyPlan(const draw::ViewSpec& spec) { return spec.framingPreset.empty() || planDetail(spec); }

// Paper mm from the building to the first tier of dimensions: the outer openings' marks stand in it.
inline constexpr double kPlanDetailBand = 10.5;

std::string planDetailTitle(const std::string& storey);  // 「1FL 平面詳細図」; no storey: 「平面詳細図」
draw::ViewSpec planDetailSpec(const draw::ViewSpec& floorPlan, const std::string& title, double scale);
// makeView's last step for this preset, before the view is cut to its window.
void addPlanDetailMarks(const Document& document, const draw::ViewSpec& spec, draw::View& view);

// The storey's sheets: one on `paper` when it fits, else one on A2, else in parts at grid lines on A2.
struct PlanDetailSheet {
  std::string name;
  draw::View view;
  std::string paper;  // empty: the set's
};
std::vector<PlanDetailSheet> planDetailSheets(const Document& document, const draw::ViewSpec& floorPlan, const std::string& title,
                                              double scale, const std::string& paper);

// Lane refcompare4: where the walls are looked at and the house is cut, on the plan detail. A room with a 展開図 has a ring with
// the ways a・b・c・d round it (kElevationMark in it until its sheet's number is known); the sections and the 矩計図 are marked at
// the ends of their cuts, outside the dimensions. numberDetailMarks puts the sheets' numbers in: of a room's 展開図 and of a
// cut by its label; an empty number leaves the word (the ring) or no number (the cut).
inline constexpr const char* kElevationMark = "展開";
void numberDetailMarks(const Document& document, draw::View& view, const std::function<std::string(const ObjectId& room)>& elevation,
                       const std::function<std::string(const std::string& label)>& cut);
}  // namespace sbr::doc
