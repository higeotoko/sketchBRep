#pragma once
// Lane digdetail1 (docs/lanes/digdetail1.md): the rebar and the earth of the places a foundation is dug down
// (FoundationDeep.h), counted from the shapes made and from what the person gives (generate_foundation inputs.deep_work):
//
//   work_space_mm  余掘りの幅 at the concrete's underside; bank  法の勾配, horizontal per 1 of height (0 = upright)
//   wall {vertical {bar, pitch} | "stem" (the stems' own vertical bars), horizontal {bar, pitch | count}, layers 1|2}
//   haunch {bar, pitch}  the bars along the sloped concrete (a mat's)
//   anchorage  ×径 (else the plan's rebar.anchorage); source
//
// The lowered slab (footings) has the plan's own rebar (inputs.rebar slab / footing / footing_edge / bottom). A size, a pitch or an
// anchorage nobody gave is 未入力: no bars are counted for it. No soil pressure, strength or water-tightness is judged.

#include <optional>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/FoundationSections.h"
#include "sbr/doc/FoundationDeep.h"

namespace sbr::doc {
// inputs.deep_work checked and written back in one form; null when nothing is given. Throws std::runtime_error in the person's words.
nlohmann::json normalizeDeepWork(const nlohmann::json& given, bool mat);

struct DeepBar {  // a row of the taking-off
  int zone = 0;
  std::string place;  // the room's name, or its number
  std::string part, bar;  // 「段差の壁の縦筋」, "D13" ("" = 未入力)
  int count = 0;
  double eachMm = 0, totalM = 0;  // eachMm 0: of several lengths
  std::string how;  // the formula, or what is missing
  bool given = false;
  int perLayer = 0;  // lane stepcrawl1: the wall's 列 (シングル・ダブル) not given: how many one row would be (count stays 未入力)
  int passage = 0;   // lane stepcrawl1: of the 人通口 of this number (its bars, or the wall's cut by it)
};
// Lane stepcrawl1: the stem's own upright bars a 人通口 in the wall of a step cuts (they are in no taking-off): how many and what goes.
DeepBar stepStemCut(const Document& document, const ObjectId& plan, int passage);
std::vector<DeepBar> deepBars(const Document& document, const ObjectId& plan);

// All the places of one plan together: what is more than for the usual foundation, in the ground's own volume (no loosening).
// A part's volume and box as made (kept in the plan's deep_from.parts). Changed, moved, deleted or added to by hand, the earth is
// not counted: 未評価 until the foundation is made again. A name, a colour or an attribute changes nothing of it.
nlohmann::json deepPartMade(const TopoDS_Shape& shape);

struct DeepEarth {
  bool any = false;
  std::optional<double> workSpace, bank;  // as given
  double shapeM3 = 0;    // the concrete's own shape (DeepFoundation::excavationM3, added)
  double beddingM3 = 0;  // under the sloped faces, by the thicknesses given
  std::optional<double> digM3, backfillM3;  // 根切りの計, 埋戻し: none = 未入力 (no 余掘り given) or 未評価 (`why`)
  double surplusM3 = 0;  // 残土
  double reachMm = 0;    // how far from the concrete the bank's top is on the ground
  std::string why;
  std::string missing;  // lane stepcrawl1: 「法の勾配」 or 「余掘りの幅」: only the other was given, the numbers are for 0 of it
  std::vector<std::string> notes;
};
DeepEarth deepEarth(const Document& document, const ObjectId& plan);
// Lane detailrest2: the same with other inputs.deep_work (not yet applied), and in one line: as the window shows them while typed.
DeepEarth deepEarthWith(const Document& document, const ObjectId& plan, const nlohmann::json& work);
std::string deepEarthLine(const DeepEarth& earth);
// Lane stdspec2: from the GL to the bottom of what is laid under the deepest concrete dug down, mm; none: nothing dug, no GL, or
// the thickness of the blinding or the gravel is not given.
std::optional<double> deepDigMm(const Document& document);

// The plan's earth in one line, after the words of its last place (deepQuantityWords); "" for another place.
std::string deepEarthWords(const Document& document, const DeepFoundation& deep);
// 「段差の壁の縦筋 D13@200 …」 of what is given; "" for nothing.
std::string deepBarWords(const Document& document, const ObjectId& plan);
draw::Table deepBarTable(const Document& document);    // 基礎の段差の配筋表（鉄筋の拾い）; no rows: none dug
draw::Table deepEarthTable(const Document& document);  // 掘り下げた所の土の量（増える分）と地業の量（全部）
// The tables beside the section through the step; the earth's on the construction set's only.
std::vector<draw::Table> deepWorkTables(const Document& document, bool works);
// The same rows for the AI: {zones, bars, earth, laid, unassessed}; null when none is dug.
nlohmann::json deepWorkJson(const Document& document, const ObjectId& plan);

// The bars given, on the section through the step (foundationStepDetailView: the wall centred on u = 0, the dug place on the right).
struct DeepSection {
  double base = 0, low = 0, thick = 0;  // the usual slab's (footing's) top, the lowered one's, its thickness
  double half = 0, wide = 0, right = 0, left = 0; // half the wall; the 根入れ部's or the beam's (the footing's) half width; the drawing's right and left ends
  double beam = 0;                      // how much lower than the slab the concrete under the wall is
  double stemTop = 0;
};
// Lane rebardraw1: their real shapes (docs/lanes/rebardraw1.md), each named where its leader starts; the notes go into `notes`.
struct DeepBarShapes {
  std::vector<StemBar> bars;                                // what is in front first
  std::vector<std::pair<gp_Pnt2d, std::string>> names;
};
DeepBarShapes deepBarShapes(const Document& document, const DeepFoundation& deep, const DeepSection& at, const std::vector<gp_Pnt2d>& concrete,
                            const std::vector<std::size_t>& open, bool ribs, std::vector<std::string>& notes);
}  // namespace sbr::doc
