// Lane loads (docs/lanes/loads.md): the fixed and live loads of 建築基準法施行令 第84条・第85条 as a table, which row
// (or which value of the person's own, with its source) each part of the model takes, and two sums made with them:
// - a lean-to's weight (下屋の重さ) for the single-storey value of the 四分割 (ConstructionWall's quarter balance):
//   its roof (roof surface x the roofing's row), its purlins (もや, by the spacing of their supports), its ceiling
//   and the upper half of its walls (軸組 + both finishes);
// - a steel floor post's load (鋼製束 1 本の負担): (the floor's fixed load + the 床ばり row for the 大引 + the live
//   load) x the area it holds up, compared with the product's long-term allowable load when its source gives one.
// The table's values are the article's text only (e-Gov 法令検索, the revision in force from 令和8年11月1日, read
// 2026-12-04): never a value the text does not give. A part whose row cannot be told from the model is not guessed:
// it stays without a value, the sum is not made, and what is missing is named.
#pragma once

#include <array>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {

struct LoadRow {
  std::string id;      // e.g. "roof_thin_steel"
  std::string group;   // roof | purlin | ceiling | floor | floor_beam | wall_frame | wall_finish | wall | live
  std::string part;    // 建築物の部分, as the table names it
  std::string name;    // 種別
  double value = 0.0;  // N/m2
  std::string per;     // 屋根面 | 天井面 | 床面 | 壁面
  std::string note;    // 備考
  // Lane loadsets1 (docs/lanes/loadsets1.md): a row the order's table does not have (化粧スレート, サイディング, せっこうボード, ...),
  // read from a public document. Never taken by itself: only when a person or the AI chooses it. Empty source: the order's own row.
  std::string source = {};    // the document, its version and the place in it
  std::string url = {};
  std::string includes = {};  // what the value holds
  std::string excludes = {};  // what it does not
};
// The rows for timber buildings of 令第84条's table, and 令第85条 (一)(い) (a dwelling's rooms, for the floor).
const std::vector<LoadRow>& loadTableRows();
const LoadRow* loadTableRow(const std::string& id);
// Where the table is read from (one line).
std::string loadTableBasis();

// What a part takes: a row of the table, or a value of the person's own with where it is from.
struct LoadChoice {
  std::string row;        // a LoadRow id, or ""
  double value = -1.0;    // N/m2 when no row (0 allowed: nothing there)
  std::string source;     // required with a value
};
// The setting as given (key -> choice). Keys: roof:<roof type id>, wall_out:<wall type id>, wall_in:<wall type id>,
// ceiling, floor, floor_live.
std::vector<std::pair<std::string, LoadChoice>> loadInputsOf(const Document& document);
// The setting's text for these choices, checked (a row of the right group, or a value with its source).
Result<std::string> loadInputsText(const std::vector<std::pair<std::string, LoadChoice>>& choices);

// Lane guidefix1 (docs/lanes/guidefix1.md, 不具合 4): the loads are kept by the build-up's id, so roofs / walls `ids` given
// another build-up (`type`) took their load away without a word. What becomes of the person's loads then: a load entered
// before any build-up was chosen is of this very roof (wall) and goes on with it (`carried`: `text`, the setting's new
// text; its source marked so), unless 令第84条の表 names the new build-up; a load of another build-up is not taken for this
// one, and `note` says so in words for the person ("" when nothing of theirs is touched). To be asked before the change.
struct BuildUpLoads {
  bool carried = false;
  std::string text, note;
};
BuildUpLoads loadsForBuildUp(const Document& document, const std::vector<ObjectId>& ids, const std::string& type);

// {"parts": [{key, label, group, rows: [ids to choose from], choice: {row | n_m2, source} | null, from: given |
// default | none, n_m2, text}], "table": [rows], "basis"}: every part the model has (its roofs' and walls' types, the
// ceiling, the floor), what it takes now and why. For the screen and the AI.
std::string loadInputsReport(const Document& document);

// Lane loadsets1: the rows that seem to fit a part, from the model's own layers and finishes, the likeliest first, each with why.
// Only shown: a part keeps standing without a value until one is chosen. `note`: why there is none, where that is worth saying.
struct LoadCandidate {
  std::string row, why;
};
struct LoadCandidates {
  std::vector<LoadCandidate> rows;
  std::string note;
};
LoadCandidates loadCandidates(const Document& document, const std::string& key);
// The chosen rows that are read from a public document (not from the order), as lines for the calculations' own notes.
std::vector<std::string> chosenLoadSources(const Document& document);
// What choosing `text` (loadInputsText's) would do to the beams, nothing changed: {"beams" (check_beams), "upper_column_beams":
// {"now": counts, "then": counts, "settled": how many are no longer 未評価}, "still_missing": [{text, beams}]}.
std::string loadInputsTrial(const Document& document, const std::string& text);

// Lane beamcheck: what one part takes now (loadInputsReport's row for a key) and its label; and a roof's もや: how
// many purlins / ridges the frame has under it and the widest spacing of their supports (mm).
struct LoadValue {
  bool known = false;
  double value = 0.0;  // N/m2
  std::string from;    // given | default | none
  std::string text;
};
LoadValue loadValueFor(const Document& document, const std::string& key);
std::string loadPartLabel(const std::string& key);
std::pair<int, double> roofPurlinSupports(const Document& document, const construction::RoofFit& roof);

// Lane wronganswer1 (docs/406 その 46, A): a roof with no 母屋・棟木 (登り梁, 小屋梁 with the rafters alone) has no もや row, and its
// timbers were weighed as nothing. They are weighed by their own volume and the 小屋組's unit weight given with its source
// (set_seismic_inputs others.roof_frame, N/㎥); without one, `missing` says what to give. No unit weight is made up here.
struct RoofTimber {
  double m3 = 0, slopeM2 = 0;       // the timbers that hold this roof up, and the roof's own surface
  double weighedM3 = 0;             // of them, those the asker has weighed already, each on its own place
  std::optional<double> unit;       // N/㎥
  std::string source;
  double newtons() const { return unit ? (m3 - weighedM3) * *unit : 0; }
  double nPerM2() const { return slopeM2 > 0 ? newtons() / slopeM2 : 0; }
  std::string missing(const std::string& roof) const;  // "": nothing is
  std::string text() const;                            // 「小屋組の材 0.512 ㎥ × 5,000 N/㎥（出典：…）」
};
RoofTimber roofTimberOf(const Document& document, const ObjectId& roof, const std::set<ObjectId>* weighed = nullptr);  // in SeismicLoad.cpp, by the same reading as the seismic force's

// The lean-to's weight from the model. `upperPlan`: the upper floor's plan (x0, x1, y0, y1; world mm): the roofs and
// walls outside it are the lean-to's. `leanAreaM2`: its floor area (its ceiling's). {"status": ok | not_evaluated,
// "weight_kn", "parts": [{part, name, unit_n_m2, area_m2, kn, basis}], "missing": [text], "not_included", "text"}.
std::string leanToLoad(const Document& document, const std::optional<std::array<double, 4>>& upperPlan, double leanAreaM2);

// Each steel floor post's load and its product's allowable load: {"posts": [{id, frame_key, product, status: within |
// over | not_evaluated, reason, area_m2, along_mm, across_mm, load_n_m2, load_kn, allowable_kn, text}], "counts",
// "assumptions": [text], "basis"}.
std::string floorPostLoads(const Document& document);

// Lane lw1 (docs/lanes/lw1.md): each storey's own weight w (kN) for the earthquake, from the model's parts and the
// rows / values chosen for them, as 告示1100号 第三 第1項第一号 (令和7年国交告第215号) takes Σwi: 「当該階が地震時に負担する
// 固定荷重と積載荷重の和」 (the caller adds the storeys above). How the parts are put to the storeys (the reading, said in
// every result): a roof to the storey it bears on (the highest whose floor is below its plates); a storey's ceiling
// to it (its floor area); a storey's floor (≥ 2nd) with its 床ばり and the live load of 令第85条 (は) to the storey
// below; a wall's upper half to its storey and its lower half to the storey below (the 1st storey's lower half to the
// foundation). Openings are not taken out of the walls. A part whose row is not known is not guessed: the storey is
// not evaluated and the part is named in `missing`.
struct SeismicStorey {
  std::string id, name;
  double elevation = 0.0;  // mm, the storey's floor level
  double floorM2 = 0.0;    // its floor area (the ceiling under the storey above, the live load's area)
  // Lane seismic1: its ceiling's area where it differs from the floor's: under a 吹抜け there is no ceiling, and the
  // 吹抜け's own ceiling is the upper storey's. Below 0: the floor's area.
  double ceilingM2 = -1.0;
};
// {"storeys": [{"floor", "name", "status": ok | not_evaluated, "w_kn", "parts": [{part, name, unit_n_m2, area_m2, kn,
// basis}], "missing": [text]}], "how", "not_included", "reading", "basis"}; storeys bottom to top as given.
// `timbersApart`: the caller counts the 小屋組's timbers itself (the seismic force: every roof's).
std::string seismicStoreyLoads(const Document& document, const std::vector<SeismicStorey>& storeys, bool timbersApart = false);
// Lane seismic1 (docs/lanes/seismic1.md): each storey's ceilingM2 from the 吹抜け of each storey (m2, bottom to top): with
// its own 吹抜け (the ceiling up there is this storey's), without the one of the storey above.
void ceilingsByVoid(std::vector<SeismicStorey>& storeys, const std::vector<double>& voidM2);
// The storey a height is in: the highest whose floor is at or below it (100 mm allowed), or -1 under the 1st.
int seismicStoreyAt(const std::vector<SeismicStorey>& storeys, double z);
// Lane structload1 (docs/lanes/structurecalc.md): a wall as its weight is read: along its line from t0 to t1 (mm from px, py), from its foot
// z0 to its own head, which a roof may cut on a slope (a 妻 up to the roof was weighed as the rectangle to its highest point). The
// openings are not taken out; the head across the thickness is the mean of both faces'. Every chapter that weighs a wall reads this.
struct WallFace {
  double px = 0.0, py = 0.0, ux = 1.0, uy = 0.0;
  double t0 = 0.0, t1 = 0.0, z0 = 0.0, z1 = 0.0;  // z1: its highest point
  struct Piece {
    double from = 0.0, to = 0.0, high = 0.0, slope = 0.0;  // the head: high at `from`, then by the slope
  };
  std::vector<Piece> head;  // empty: level at z1
  double along(double x, double y) const { return (x - px) * ux + (y - py) * uy; }
  double headAt(double t) const;
  double lowestHead() const;
  double areaM2(double from, double to, double low, double high) const;  // of the wall between two places and two heights
};
std::optional<WallFace> wallFace(const Document& document, const Object& wall);  // none: its line is not read
// Lane structfig1 (docs/406 その 41): the windows and doors cut in a wall, on its face (t along its line, z). The wall's weight is counted over them
// (more: the safe side where it presses); where the weight holds something down, theirs is taken off.
struct WallGap {
  double t0 = 0.0, t1 = 0.0, z0 = 0.0, z1 = 0.0;
};
std::vector<WallGap> wallGaps(const Document& document, const Object& wall, const WallFace& face);
// Lane structload1: the plan of the stairs that arrive at each floor. The law counts it as that floor's area and the earthquake's weight has it;
// the floor's own shape is open there, so what is read from the shape alone left it out. Taken as that floor, over its hole.
struct StairPlan {
  ObjectId id;
  double z = 0.0;                                             // of the floor it arrives at
  std::vector<std::vector<std::pair<double, double>>> treads;  // in plan (mm)
  bool holds(double x, double y) const;
};
std::vector<StairPlan> stairPlans(const Document& document);
// Each wall's halves by storey, as seismicStoreyLoads takes them (openings not taken out). fromAbove: the lower half of
// a wall of the storey above.
struct SeismicWallShare {
  ObjectId id;
  std::size_t storey = 0;
  bool fromAbove = false;
  double areaM2 = 0.0;
  // Lane gable2: the outer wall up to the roof that is not drawn over this one (UndrawnWalls.h), all of it the storey's. With
  // `lacks`: what could not be worked out, in words, areaM2 0.
  bool undrawn = false;
  std::string lacks;
};
std::vector<SeismicWallShare> seismicWallShares(const Document& document, const std::vector<SeismicStorey>& storeys);
// The outer walls not drawn up to the roof (妻の三角, a 片流れ's high side) as seismicWallShares' `undrawn` ones, with their places: for the
// columns' and the foundation's loads. Lane structload2: UndrawnWalls reads them for every check (before: another reading here).
struct RoofSideWall {
  struct Part {
    double x = 0.0, y = 0.0, areaM2 = 0.0;
  };
  ObjectId wall;
  std::size_t storey = 0;
  double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;  // its line in plan (mm)
  double areaM2 = 0.0;
  double head = 0.0;         // z of the drawn wall's top under it
  std::vector<Part> parts;   // along the line, 50 mm at the most each, by the height the roof leaves there
};
std::vector<RoofSideWall> wallsUnderRoofs(const Document& document, const std::vector<SeismicStorey>& storeys);
// The plan (m2) of each storey under no storey and no roof that is in the model (a 下屋 whose roof is not drawn), by storey.
// `courts` (lane topublic): the part of each storey read as a 中庭 (as the frame from the walls reads it, WallFrame.cpp): no floor and no roof is missing there.
std::vector<double> unroofedAreas(const Document& document, const std::vector<SeismicStorey>& storeys, std::vector<double>* courts = nullptr);

}  // namespace sbr::doc
