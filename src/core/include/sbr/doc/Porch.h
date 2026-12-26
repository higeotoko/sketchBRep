#pragma once
// Lane porch (docs/428 §4 の 6 と 8 の外の段, docs/lanes/porch.md): the porch (ポーチ) outside an entrance door and the
// steps on the ground outside a door (外の段: a 勝手口's 踏み台, a terrace without a roof), as one object (kind=porch).
//
// What it is in the model: one solid (its floor from the ground up to its top, the steps in front, the posts and wing
// walls standing on it up to the canopy) made in front of a door of a wall, with what was asked kept as the attribute
// "porch" (JSON), so it can be made again and the area table, the permit stages and the drawings read it.
//
// Its kinds (`type`):
// - "canopy"   ひさし型: under a canopy (庇, kind=canopy, docs/147: the one over the same door, or the one named) or, with
//              no canopy, open to the sky;
// - "recessed" 寄り付き型: in a recess of the outer walls (its mouth on the walls' line);
// - "ground"   地面の段: steps (or a terrace) on the ground with no roof, posts or walls (a 勝手口's);
// - "slope"    スロープ (lane porch2): a ramp down from a porch (its landing) to the ground, with rails.
//
// How it counts (神奈川県 建築基準法取扱基準 令和7年4月1日版・同年12月1日一部改訂 = what 横浜市's 取扱基準集 points to,
// read in this lane on 2026-12-06: p11-12 (床面積, 図1-10), p48-49 (建築面積, 図2-7・2-8・2-9); 住指発第115号 1(2)):
// - floor area: none, unless enclosed (シャッター・扉・囲い等の常設) - then all of it; a recessed porch's part deeper than
//   it is wide (a : b = 1 : 1 を超える部分 c × b) counts;
// - building area: a recessed porch within the walls' lines, all of it; under a canopy, what lies inside the lines 1 m
//   back from the canopy's ends - where posts (or wing walls) stand under it, their centre lines are the walls' lines:
//   what they enclose counts, and a side whose overhang past them is under 1 m is cut at them (図2-9, its 8 drawings);
// - steps and a terrace with no roof, posts or walls: not counted at all (法2条1号 の読み; no item in the sources read).
// Sizes with no source in a law (the rise and tread of the steps, the posts' and walls' sizes, the defaults of the
// porch's size and height) are inputs with defaults for drawing, told as such.

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Modeler;

// A post (柱) standing at (along, out), or a wing wall (袖壁, wall = true) running from the wall's face out to `out`
// along the line `along`. In the porch's frame: `along` from its middle, to the right seen from outside; `out` from the
// wall's face (mm).
struct PorchPost {
  double along = 0.0, out = 0.0;
  bool wall = false;
  // Lane porch2: given before it is made as a plan point (`at`: world x, y) or a shortcut of a slope's ("high", "low":
  // the outer corner at that end; "from_low": on the outer edge `param` mm from the low end); placed in the frame then.
  std::string shortcut;
  double param = 0.0, x = 0.0, y = 0.0;
};

struct PorchSpec {
  ObjectId host;             // the wall with the door
  std::string opening;       // the door (opening id, or its number as text)
  std::string type = "canopy";
  double width = 0.0;        // along the wall; 0: the door's width + 600 (ground: + 200)
  double depth = 0.0;        // out from the wall's face; 0: 910 (ground: 600)
  double shift = 0.0;        // its middle from the door's middle, along the wall
  std::optional<double> top;     // z of its floor's top; none: see makePorch
  std::optional<double> ground;  // z of the ground; none: the level named GL, else 0
  int steps = -1;            // treads in front of it (-1: as many as keep each rise at 180 or less)
  double tread = 300.0;
  std::vector<PorchPost> posts;
  double postSize = 105.0, wallThickness = 120.0;
  bool enclosed = false;     // シャッター・扉・囲い等を常設 (counted as floor)
  double recessWidth = 0.0, recessDepth = 0.0;  // 寄り付き型: b, a (from the wall's centre line); 0: the porch's own
  std::string canopy;        // the canopy over it; empty: the one over the same door, if any
  std::string finish = "タイル";
  std::string name;
  // Lane porch2 (docs/lanes/porch2.md, 例題I 抜-7): a porch under the house's own roof (no canopy: posts stand up to the
  // roof's underside), and the slope (スロープ, type "slope") going down from a porch (its landing).
  std::string roof;            // the roof over it; empty: the one found over it (when it has no canopy)
  std::string landing;         // slope: the porch it goes down from (its id)
  std::string side = "right";  // slope: right / left (along the wall, seen from outside) or front (out from the landing)
  double length = 0.0;         // slope: its run; 0: its rise × gradient
  double gradient = 12.0;      // slope: 1 / gradient (12: 1/12) when no length is given (for drawing, not a law's value)
  double offset = 0.0;         // slope: right / left: its near edge out from the wall's face; front: its middle along
  std::string rails = "none";  // slope: none / outer / wall / both (front: none / left / right / both)
  double railHeight = 800.0;   // slope: the rail's top above its surface (for drawing)
  int nonSlip = -1;            // slope: 粗面・滑りにくい材料の仕上げ (令26条1項二号): 1 yes, 0 no, -1 not given
};

// A porch as made (read from its object).
struct PorchInfo {
  ObjectId id;
  std::string name;
  PorchSpec spec;            // as asked, with the defaults filled in
  gp_Pnt face;               // its middle on the wall's face (z 0)
  gp_Dir out, along;         // out from the wall; to the right seen from outside
  double behind = 0.0;       // from the face back to the wall's centre line
  double rise = 0.0;         // of each step
  double groundZ = 0.0, topZ = 0.0;  // the ground at its foot, its floor
  double glZ = 0.0;                  // lane houses3: the design GL the drawings' 「GL+」 are from (the ground at its foot may be lower)
  double floorLevel = 0.0;   // the FL of the storey behind the door (the door's foot when unknown)
  std::string canopy;        // the canopy found over it (empty: none)
  std::vector<std::string> problems;  // what no longer matches (the door gone, the canopy gone, moved by hand)
  // Lane porch2: the roof over it (when no canopy; empty: none); its plan in its frame (along from its middle, out from
  // the wall's face: u0..u1 × v0..v1); a slope's run (its high and low ends' middles in the frame) and rise.
  std::string roof;
  double u0 = 0.0, v0 = 0.0, u1 = 0.0, v1 = 0.0;
  double highU = 0.0, highV = 0.0, lowU = 0.0, lowV = 0.0;
  bool slope() const { return spec.type == "slope"; }
};
std::optional<PorchInfo> porchOf(const Document& document, const Object& object);
std::vector<PorchInfo> porchesIn(const Document& document);

// How one porch counts. `floorMm2` added to the lowest storey's floor area; `building` (world plan polygons) joined to
// the building area; `canopy` the canopy whose own count it takes over.
struct PorchCount {
  ObjectId id;
  std::string name, type;
  double floorMm2 = 0.0;
  double behind = 0.0;  // the wall's centre line they are counted from, behind its face (lane sheeteyes2)
  std::vector<std::vector<gp_Pnt>> floorParts, building;
  double buildingMm2 = 0.0;  // the cells' sum (before joining with the rest)
  std::string canopy;
  std::string floorText, buildingText;   // the rule and its source, with the numbers
  std::vector<std::string> lookAt;       // 見る事 (left to the person / the 確認検査機関)
};
// `inBuilding(x, y)`: whether a plan point lies within some storey's wall lines (a canopy's side against a wall is not
// an end).
using PlanTest = std::function<bool(double, double)>;
std::vector<PorchCount> porchCounts(const Document& document, const PlanTest& inBuilding);
// The wall's centre line behind `face` (the lines the areas are counted by), probed at the offsets `at` along it; nothing
// when the plan cannot be read there (lane sheeteyes2; the balconies too, lane mockreview3).
std::optional<double> centreLineBehind(const gp_Pnt& face, const gp_Vec& out, const gp_Vec& along, const std::vector<double>& at, const PlanTest& inBuilding);
// A canopy no porch takes: the part inside the lines 1 m back from its ends (令2条1項2号, 神奈川 図2-8). Empty when none.
std::vector<std::vector<gp_Pnt>> canopyCounted(const Document& document, const Object& canopy, const PlanTest& inBuilding);

// The rule of 図2-8・2-9 in a frame with the wall's centre line on y = 0 and the canopy's front edge at y = y1:
// the cells (x0, y0, x1, y1) counted. `lines`: posts and wing walls as (x, y) - the line from (x, 0) to (x, y).
struct PlanRect {
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
std::vector<PlanRect> eavesCountedCells(const PlanRect& canopy, const std::vector<std::pair<double, double>>& lines,
                                        bool leftFree = true, bool rightFree = true);

// One undo step; nothing changes when it is refused. Defaults: the top, for "canopy"/"recessed", the earth floor's (土間)
// behind the door when there is one, else the door's foot − 180 (the 玄関 of 熊本県's example: not a law's value); for
// "ground", one rise under the door's foot. Returns its id.
Result<ObjectId> makePorch(Modeler& modeler, const PorchSpec& spec);
// Made again with `spec` (its name and id kept). Returns its id.
Result<ObjectId> changePorch(Modeler& modeler, const ObjectId& id, const PorchSpec& spec);
// The spec of `args` (JSON as make_porch takes it) over `base`.
Result<PorchSpec> porchSpecFromJson(const std::string& argsJson, PorchSpec base = {});
// {porches: [{id, name, type, host, opening, width, depth, top_z, ground_z, gl_offset, fl_offset, steps, rise, tread,
//  posts, enclosed, canopy, finish, floor_area {counted_m2, text}, building_area {counted_m2, text}, look_at, problems}],
//  doors_without: [{host, opening, name}] (outer doors with no porch or steps in front), text}.
std::string porchesJson(const Document& document);

// The permit stages' rows: 1 (敷地・配置図), 3 (平面・床面積), 6 (屋根・庇・建築面積), 10 (立面・断面).
std::vector<PermitCheck> porchSiteChecks(const Document& document);
std::vector<PermitCheck> porchFloorChecks(const Document& document);
std::vector<PermitCheck> porchRoofChecks(const Document& document);
std::vector<PermitCheck> porchElevationChecks(const Document& document);
// The drawings: on the site plan each one's words (its kind and its height from GL) beside the outline the plan's
// projection draws; on the plan of the storey it is under, its finish and heights, and the steps' way up (an arrow across
// them towards the door with 上). The words go to the marks (placed clear on the sheet).
std::vector<draw::Item> porchItems(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                   std::vector<draw::View::BracingMark>& marks);
// Lane porch2: the lowest underside of a roof (kind roof) or canopy over the plan point (x, y) above `above` (none: none).
std::optional<double> coverAbove(const Document& document, double x, double y, double above, std::string* id = nullptr);
// The slope's rows of the law (令26条・23条・25条, バリアフリー法, the region's 福祉のまちづくり条例 when its data has it).
std::vector<PermitCheck> slopeLawChecks(const Document& document);
// "GL+420" / "FL−180" style texts.
std::string porchLevelText(double z, double datum, const char* name);
}  // namespace sbr::doc
