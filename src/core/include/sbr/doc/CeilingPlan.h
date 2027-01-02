// Lane ceiling1 (docs/lanes/ceiling1.md, docs/428 F5・P3): the reflected ceiling plan (天井伏図) of the construction set and the
// ceiling hatch (天井点検口).
//
// One per storey, turned the same way as the storey's floor plan (the ceiling as a mirror on the floor would show it): the
// walls cut just under the ceilings, each room's name, ceiling height (CH, from the room's floor) and finish, the ceilings'
// steps and slopes, what is on the ceilings with the distances from the walls, a legend of the marks used. What the model
// does not hold is 未入力; the ceiling's joists (野縁) are not in the model, which the drawing says.
#pragma once
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The view's preset (draw::ViewSpec::framingPreset): a named 伏図, so nothing of the ordinary plans is drawn on it.
inline constexpr const char* kCeilingPlanPreset = "ceiling";
// The hatch's device kind (Modeler::deviceKinds): in the ceiling always, drawn on this plan only.
inline constexpr const char* kCeilingHatchKind = "ceiling_hatch";

std::string ceilingPlanTitle(const std::string& storey);  // 「1FL 天井伏図」; no storey: 「天井伏図」
bool ceilingPlanName(const std::string& sheetName);
// The ceiling plan of the storey a floor plan (draw::planView over its floor) shows.
draw::ViewSpec ceilingPlanSpec(const Document& document, const draw::ViewSpec& floorPlan, const std::string& storey);
// The marks, on the view of the walls (makeView's last step for this preset).
void addCeilingPlanMarks(const Document& document, const draw::ViewSpec& spec, draw::View& view);
// The 天井仕上表 and the 天井の器具表 of the storey, beside its plan (those with rows).
std::vector<draw::Table> ceilingPlanTables(const Document& document, const draw::ViewSpec& spec);

// What is on or by a storey's ceilings, as the plan and the table list it. `place`: "ceiling" (on the ceiling), "wall" (on a
// wall, high), "" (a device that says ceiling or wall, not given).
struct CeilingFitting {
  std::string id, kind, label, note, room, place;
  gp_Pnt position;
  std::optional<gp_Dir> airflow;
  double fromFloor = 0.0;  // mm over the storey's floor
};
std::vector<CeilingFitting> ceilingFittings(const Document& document, const draw::ViewSpec& spec);
// 「450×450」 (x, X, ×, *; mm) in a note: the two sides; none written: nullopt (the drawing says 寸法 未入力).
std::optional<std::pair<double, double>> sizeInNote(const std::string& note);
// Lane ceiling2: a finish's pattern (`index` 0 for C1, 1 for C2 …: every index its own, told apart in black and white),
// thin grey lines over `areas` (outer loops, view units) less `holes`; `unit`: the length of 1 mm on paper. The plan's and
// the legend's sample are both made here.
std::vector<draw::Item> ceilingPattern(int index, const std::vector<std::vector<gp_Pnt2d>>& areas,
                                       const std::vector<std::vector<gp_Pnt2d>>& holes, double unit);
// The legend's rows of the finishes in View::symbols: "ceiling_finish:<4 digits>|words" (the digits the index; 9999: no
// finish given, no pattern).
inline constexpr const char* kCeilingFinishSymbol = "ceiling_finish:";
// The ceiling's height (world z) over a plan point of the storey whose floor is at `floorZ`; none known: nullopt.
std::optional<double> ceilingHeightAt(const Document& document, double x, double y, double floorZ);
}  // namespace sbr::doc
