#pragma once
// Lane baywindow (docs/428 §4 の 5, docs/lanes/baywindow.md): the bay window (出窓) standing out from an opening of a
// wall, as one object (kind=baywindow).
//
// What it is in the model: one solid built round a window opening of a wall, out from the wall's outer face: its base
// (台: its top at the opening's foot), its walls (the sides 袖 and the front, with the holes of their windows), and its
// roof (a lean-to 下屋, a flat board, or none of its own when it runs up into the building's roof). What was asked is kept
// as the attribute "baywindow" (JSON), so it can be made again and the area table, the permit stages and the drawings
// read it. The wall's opening stays what it was: the hole from the room into the bay, and the carrier of the front
// window's mark, product (サッシ), daylight factor, performance and 防火設備 - its fitting is drawn at the bay's front
// instead of in the wall.
//
// Its shapes (`shape`): "box" 箱 (square sides), "trapezoid" 台形 (the sides run in by `inset`), "triangle" 三角 (two
// faces meeting at a point `depth` out; no front).
//
// How it counts (read in this lane on 2026-12-06):
// - 昭和61年4月30日 建設省住指発第115号 記 1 (10): not floor area when イ its foot is 30 cm or more above the floor,
//   ロ it stands out less than 50 cm from the outer wall's face, ハ half or more of its 見付け面積 is window;
// - 神奈川県 建築基準法取扱基準 (令和7年4月1日版・同年12月1日一部改訂 = what 横浜市's 取扱基準集 points to) p34-35
//   1-2-10: (1) イ's foot is the top of the bay's base on the room's side; (2) ハ's 見付け面積 is the bay's vertical
//   projection (図1-40: its whole outline from where its roof meets the wall down to its underside); (3) even so, one
//   whose ceiling is at or above the room's, or that is one with the roof and not a lean-to, counts; (4) a part of it
//   that is a shelf of its own (棚等) counts, the rest judged by the three; (5) one with a cupboard under it (地袋)
//   counts;  p57 2-2-6: what counts as floor counts as building area.
// What the sources do not say (the window's area by its frame or its glass, where the walls' line of a counted bay
// runs, where the daylight factor's D is measured) is told as 見る事, not filled in.

#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "sbr/OpeningSymbols.h"
#include "sbr/Types.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

// One face's window. `width` along the face (0: all its clear length), `height` (0: up to the bay's ceiling), `sill`
// above the base's top.
struct BayWindowFace {
  bool window = true;
  double width = 0.0, height = 0.0, sill = 0.0;
  std::string product;  // a side window's product, as words (the front's is the wall opening's: set_opening_sash)
};

struct BayWindowSpec {
  ObjectId host;             // the wall
  std::string opening;       // its opening (id, or its number as text)
  std::string shape = "box"; // box / trapezoid / triangle
  double depth = 400.0;      // d: from the wall's outer face to the bay's outermost face
  double inset = 0.0;        // trapezoid: how far each side runs in along the wall (0: as much as the depth, 45°)
  double thickness = 90.0;   // of its walls
  double baseThickness = 100.0;
  double ceilingAbove = 0.0; // its ceiling above the opening's head
  std::string roof = "lean_to";  // lean_to 下屋 / flat 板 / integrated 建物の屋根・軒と一体 (no roof of its own)
  double roofRise = 150.0, roofThickness = 40.0, roofOverhang = 50.0;
  std::string under = "open";    // open / storage 地袋 (closed down to the floor)
  double shelf = 0.0;            // 棚等: the width along the wall of a part that is a shelf of its own (0: none)
  std::string shelfSide = "left";  // seen from outside
  BayWindowFace front, left, right;
  bool sidesGiven = false;       // false: the sides' windows by the shape (box: none; trapezoid / triangle: windows)
  std::optional<double> roomCeiling;  // the room's ceiling above its floor; none: the room's own (its finish), if given
  std::string name;
};

// A window of a bay window as built.
struct BayWindowPane {
  std::string face;        // front / left / right
  gp_Pnt a, b;             // its ends on the bay's outer face (world, z = its foot)
  gp_Dir inward;           // into the bay
  double height = 0.0, thickness = 0.0;
  double projected = 0.0;  // its width seen square to the wall (鉛直投影)
  std::string product;
};

struct BayWindowInfo {
  ObjectId id;
  std::string name;
  BayWindowSpec spec;      // as asked, with the defaults filled in
  std::string openingId;
  gp_Pnt face;             // the opening's middle on the wall's outer face (z 0)
  gp_Dir out, along;       // out from the wall; to the right seen from outside
  double behind = 0.0;     // from the outer face back to the wall's centre line
  double openingWidth = 0.0;
  double floorLevel = 0.0; // the storey's FL
  double sillZ = 0.0;      // the base's top (the opening's foot)
  double ceilingZ = 0.0, bottomZ = 0.0, topZ = 0.0;  // its ceiling, its underside, its roof's top at the wall
  double outerWidth = 0.0; // at the wall
  std::vector<gp_Pnt> outline;        // its walls' outer faces on the plan (world, from the wall round and back)
  std::vector<BayWindowPane> panes;
  bool frontDrawnByOpening = false;   // the wall opening has a fitting: it is drawn at the front
  std::vector<std::string> problems;  // what no longer matches
};
std::optional<BayWindowInfo> bayWindowOf(const Document& document, const Object& object);
std::vector<BayWindowInfo> bayWindowsIn(const Document& document);
// Lane sheeteyes2: what the 断熱範囲図 and the 断熱仕様表 say of the bay windows (their floor, ceiling and side walls have no insulation
// given, and are neither in the table nor round the 断熱ライン): 「出窓 1（AW3）」 of the storey at `floorLevel` (NaN: all). Empty: none.
std::string bayWindowInsulationNote(const Document& document, double floorLevel, bool plan);

// How one bay window counts.
struct BayWindowCount {
  ObjectId id;
  std::string name;
  double floorLevel = 0.0;
  double h = 0.0, d = 0.0;             // イ, ロ
  double faceMm2 = 0.0, windowMm2 = 0.0;  // ハ: 見付け面積 and the windows in it (鉛直投影)
  bool heightOk = false, depthOk = false, windowOk = false;
  std::optional<bool> ceilingOk;       // (3): none when the room's ceiling is not known
  double bayCeiling = 0.0, roomCeiling = 0.0;  // above the floor (roomCeiling 0: not known)
  bool roofOk = true, underOk = true;  // (3) 屋根と一体, (5) 地袋
  bool counted = false;                // all of it counts as floor and building area
  double shelfMm2 = 0.0;               // (4) the shelf's part alone
  double floorMm2 = 0.0;               // what is added (all of it, or the shelf's part)
  std::vector<std::vector<gp_Pnt>> parts;  // on the plan (world): joined to the floor's and the building's
  std::string state;                   // 入れない / 入れる / 一部入れる（棚等）/ 要確認
  std::string text;                    // the judgement with its numbers and sources
  std::string note;                    // the short line for the 求積図
  std::vector<std::string> lookAt;
};
std::vector<BayWindowCount> bayWindowCounts(const Document& document);

// One undo step; nothing changes when it is refused. Returns its id.
Result<ObjectId> makeBayWindow(Modeler& modeler, const BayWindowSpec& spec);
// Made again with `spec` (its name and id kept). Returns its id.
Result<ObjectId> changeBayWindow(Modeler& modeler, const ObjectId& id, const BayWindowSpec& spec);
// The spec of `args` (JSON as make_bay_window takes it) over `base`.
Result<BayWindowSpec> bayWindowSpecFromJson(const std::string& argsJson, BayWindowSpec base = {});
// {bay_windows: [{id, name, host, opening, shape, depth, ..., windows, judgement {...}, floor_area, building_area,
//  daylight, envelope, look_at, problems}], text}.
std::string bayWindowsJson(const Document& document);

// The permit stages' rows: 3 (平面・床面積), 4 (居室・採光), 6 (屋根・庇・建築面積), 9 (省エネ・外皮), 10 (立面・断面).
std::vector<PermitCheck> bayWindowFloorChecks(const Document& document);
std::vector<PermitCheck> bayWindowDaylightChecks(const Document& document);
std::vector<PermitCheck> bayWindowRoofChecks(const Document& document);
std::vector<PermitCheck> bayWindowEnergyChecks(const Document& document);
std::vector<PermitCheck> bayWindowElevationChecks(const Document& document);

// The drawings: on the plan of its storey, its words (出窓, its d and the base's height) and the glass lines of the
// windows the wall opening's fitting does not draw.
std::vector<draw::Item> bayWindowItems(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                       std::vector<draw::View::BracingMark>& marks);

// For the openings' symbols and fitting solids (OpeningSymbols.cpp): the openings that carry a bay window.
// `adjust` moves an opening to the bay's front window (its middle, width, height, foot, the bay wall's thickness);
// false: its fitting is not drawn there (no front, or no window in it).
struct BayWindowFronts {
  struct Front {
    bool drawn = false;
    gp_Pnt outer;  // the front window's middle on the bay's outer face (z 0)
    gp_Dir out;
    double width = 0.0, height = 0.0, bottom = 0.0, thickness = 0.0;
  };
  std::map<std::pair<ObjectId, std::string>, Front> fronts;
  bool adjust(const ObjectId& host, Modeler::OpeningInfo& opening) const;
};
BayWindowFronts bayWindowFronts(const Document& document);
// The frames and glass of the windows the wall opening's fitting does not draw (the sides; the front of an opening
// without a fitting). `only`: the hosts drawn (a bay is drawn with its wall or by its own id).
std::vector<draw::FittingSolid> bayWindowFittings(const Document& document, const std::set<std::string>* only,
                                                 draw::FittingUse use = draw::FittingUse::Screen);
// The bay's outer outline on the plan for an opening that carries one (world; empty: none): what the 延焼ライン is
// measured to.
std::vector<gp_Pnt> bayWindowOutlineAt(const Document& document, const ObjectId& host, const std::string& openingId);
}  // namespace sbr::doc
