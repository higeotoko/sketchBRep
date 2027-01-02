#pragma once
// Lane bearingwall (M-5, docs/lanes/framerules.md §5.5.2, docs/452 決まり 6 案 A, docs/406 その 25): put one bearing
// wall (耐力壁) in, on a wall drawn in the model, between two grid crossings or two columns of the timber frame, as one
// undo step:
// - the 筋かい (generate_frame's braces, with the kind's section, single or cross) or, for a 面材 kind, no member (M-7);
// - the columns at its two ends (a brace's end always has one, G-4; a 面材 wall's ends get columns asked for), and on
//   the first storey inside the plan a 土台 under it (横架材 to 横架材);
// - the 柱頭・柱脚 joints of those columns read by the N value / 告示1460号 第二号's tables (column_n_values: never a
//   product);
// - the wall calculation's wall (set_wall_calculation's walls, tagged bearing_wall).
// What does not stand as a bearing wall is refused with the reason and how to put it right, nothing changed: an opening
// in the interval (G-1〜G-3, G-5), a brace or a wall already there, a kind the table has not, and every new fail that
// check_structure (check_frame's rows, the wall quantity) would show after it.
#include <array>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "sbr/doc/Document.h"

namespace sbr::doc { class Modeler; }

namespace sbr::construction {
// The kinds (rows of the wall calculation's table, with how the frame makes them): bearing_walls.json.
const nlohmann::json& bearingWallKinds();
// add_bearing_wall: args {wall?, from, to | columns:[id,id], storey?, kind, kind2?, verified?, id?, height_mm?,
// brace_section?, pattern?, frame?, preview (default true), expected_revision, on_modified}. Preview: what would be
// made and its effect (status ok | refused, refused [{rule, reason, fix}]); apply: the same, or throws the refusal.
// Lane trialguide1: complete_when_enough (default false; add_bearing_walls too): on apply, a storey whose walls are now enough
// (wall quantity and 四分割, both directions) gets its walls_complete in the same undo step; answered as walls_complete
// {marked: [names], balance: [names enough in length, not in the 四分割]}.
nlohmann::json addBearingWall(doc::Modeler& m, const nlohmann::json& args);
// remove_bearing_wall: args {id, preview, expected_revision, on_modified}: the wall, its braces, the columns and sills
// asked for it, in one undo step.
nlohmann::json removeBearingWall(doc::Modeler& m, const nlohmann::json& args);
// Lane wallmove1 (docs/lanes/wallmove1.md): fit_bearing_walls: args {walls?: [ids], to?: {id: drawn wall id}, remove?: [ids], frame?,
// preview (default true), expected_revision, on_modified (default preserve)}: the walls of the calculation that the walls drawn no
// longer hold (check_wall_quantity's walls_off), put right in one undo step: each goes with its wall (its 筋かい・面材, the columns,
// 土台 and studs that stood under it; on a grid line that is there, the old line moved, or a new one), or is taken out where no wall
// is left. One with two walls it could go to is not decided here (action choose). items [{id, action move | move_line | remove |
// choose | refused, text, to_wall?, candidates?}].
nlohmann::json fitBearingWalls(doc::Modeler& m, const nlohmann::json& args);
// Lane structfig1: fit_wall_heights: args {walls?: [ids], all?: bool (also those higher than the model's), preview (default true), expected_revision}: the
// height_mm of the walls of the calculation that is not there, or less than the model's (doc::wallHeightsOf), made the model's, in one undo step.
// items [{id, floor, given_mm, model_mm}], unread [ids]: no 横架材 read under or over them.
nlohmann::json fitWallHeights(doc::Modeler& m, const nlohmann::json& args);
// Lane fix1: add_frame_column: args {at ("X3/Y2" or [x, y]), storey (1|2), frame?, preview (default true),
// expected_revision, on_modified}: one column of the frame at a grid crossing (inputs.columns), previewed with what it
// fixes (fails_fixed) and refused when it brings a new fail of check_structure.
nlohmann::json addFrameColumn(doc::Modeler& m, const nlohmann::json& args);
// Lane fix2 (docs/lanes/fix2.md): the wall calculation's table row of a wall kind (name, ratio, conditions), or null.
nlohmann::json bearingWallKindRow(const doc::Document& d, const std::string& kind);
// Lane fix2: add_bearing_walls: args {walls: [add_bearing_wall args...], preview (default true), expected_revision,
// on_modified, frame?}: every wall planned on the model as it is, the frame made again ONCE for all, checked once (end
// columns, new fails); apply in one undo step, all or nothing. `step` is told what is being done (a progress bar).
// Lane structfig1: raise: [{id, kind, panel?}]: walls counted already made better: a 面材 on a 筋かい (kind2 of it), or a better row for a wall of 面材.
nlohmann::json addBearingWalls(doc::Modeler& m, const nlohmann::json& args, const std::function<void(const std::string&)>& step = {});
// Lane fix2: whether a column of the frame can be asked for at a crossing (cheap: no frame made again).
nlohmann::json frameColumnCandidate(const doc::Modeler& m, const nlohmann::json& at, int storey);
// bearing_walls (read back): each wall put in by add_bearing_wall: its interval, kind, the frame's braces and end
// columns found now, the end columns' joints (N value) and its share of the wall quantity (ratio x length, counted or
// why not, and its storey and direction's row).
nlohmann::json bearingWalls(const doc::Modeler& m);
// For the properties panel: the intervals a selected wall (or two selected columns) offers, and the kinds.
// {intervals: [{from, to, storey, length_mm, label, taken?}], kinds: [{id, name, ratio}], problem?}
nlohmann::json bearingWallChoices(const doc::Modeler& m, const std::vector<doc::ObjectId>& selection);
// Lane gui2 (docs/453 §2.3): the bearing walls on the drawn wall `wall` (put in on it), and the one called `id`:
// [{id, kind, kind_name, kind2_name?, storey, from, to, verified}], read from the wall calculation only (cheap), for the
// properties panel's 「耐力壁を外す」 (remove_bearing_wall).
nlohmann::json bearingWallsHosted(const doc::Document& d, const doc::ObjectId& wall, const std::string& id = {});
// Lane structview1 (docs/lanes/structurecalc.md): the crossings of the frame's grid on the plan line from -> to (its ends left out) with no
// column of the storey whose top is the nearest to `topMm` (a beam's top): [{at: "X3/Y2", storey, along_mm}]. Empty without a frame.
nlohmann::json freeFrameCrossings(const doc::Modeler& m, std::pair<double, double> from, std::pair<double, double> to, double topMm);
// Lane structfig1 (docs/406 その 41): where a 土台, and so a foundation beam under it, may cross the foundation beam from -> to (plan mm) on the frame's
// grid, up to the nearest of `others` ([x0, y0, x1, y1]: the other foundation beams) that runs along it: the nearest to its middle first:
// [{frame, at: "X3", from: [i, j], to: [i, j], off_mm (from the middle), interior_sills (the frame's own and this one)}]. Empty without a frame.
nlohmann::json crossingSills(const doc::Modeler& m, std::pair<double, double> from, std::pair<double, double> to, const std::vector<std::array<double, 4>>& others);
// The frame made again with `inputs` over its own, and the foundations made from it with theirs. `args`: on_modified. Throws with the reason.
void remakeFrame(doc::Modeler& m, const std::string& frame, const nlohmann::json& inputs, const nlohmann::json& args);
}  // namespace sbr::construction
