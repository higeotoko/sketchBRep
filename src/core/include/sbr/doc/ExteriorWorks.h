#pragma once

// Lane exterior1 (docs/lanes/exterior1.md): the works outside the building (外構) and the construction set's 外構図.
//
// What the site already has is not given twice: its boundary, roads, 塀 (SiteFence.h), ます・排水管・擁壁・浄化槽
// (SiteDrainage.h), the porch, steps and slopes (Porch.h) and the measured heights round the building (SiteGround) are drawn
// from where they are kept. Kept here is what had no place: 門扉, 門柱, 駐車スペース, アプローチ, 舗装, 植栽帯, 樹木 and the
// planned heights (計画高). Nothing is made up: a kind not given is told as 未入力 (or なし when the person says there is
// none), a size not given is 未入力 in the 外構表. No law's value is used here, and nothing counts towards an area.
//
// Kept as JSON in the document's settings (DocumentSettings::exteriorWorks), one undo step per change.

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

struct ExteriorWork {
  // gate 門扉 (a line across the way in) / gate_post 門柱 (an outline, or a line for a gate wall) / parking 駐車スペース /
  // approach アプローチ / paving 舗装 / planting 植栽帯 (outlines) / tree 樹木 (points, one tree each)
  // Lane exterior3: apron 犬走り / carport カーポート / shed 物置 / cycle_shed サイクルポート (outlines). The last three: whether each is a
  // building in the law's words is not judged here; it is said to be asked, and they are on the construction set alone.
  std::string kind;
  std::string status = "new";  // new 新設 / existing 既存 / remove 撤去
  std::vector<std::array<double, 2>> points;  // world X, Y (mm)
  std::string finish;        // 仕上げ・材料・樹種, as given
  double heightMm = 0;       // 門扉・門柱・樹木: its height; 0 not given
  double thicknessMm = 0;    // 門柱 (a line) / 舗装の厚さ
  double footingWidthMm = 0, footingDepthMm = 0, embedmentMm = 0;  // 門柱: 基礎の幅・丈・根入れ (lane detailrest2)
  double barDiameterMm = 0, barSpacingMm = 0;                      // 門柱: 鉄筋の径・間隔
  double spreadMm = 0;       // 樹木: 葉張り (the crown's diameter)
  int cars = 0;              // 駐車スペース: 台数
  // Lane exterior3: a paved surface (駐車・アプローチ・舗装・犬走り) from its face down: thicknessMm of `finish`, then these two; what is at its
  // edge and its joints. As given; 0 or empty: not given.
  std::string bed, base, curb, joint;                 // 下地, 砕石, 縁石, 目地: in words
  double bedMm = 0, baseMm = 0;                       // their thicknesses
  double curbWidthMm = 0, curbHeightMm = 0;           // 縁石の幅・丈
  double jointWidthMm = 0, jointSpacingMm = 0;        // 目地の幅・間隔
  std::string slope;         // the surface's fall as given (e.g. 2%, 1/50)
  std::optional<std::array<double, 4>> fall;  // the way it falls: from (high) x, y to (low) x, y
  std::string name, note;
};

// A planned height (計画高) at a point, from the drawings' ±0 (the site ground's datum, else the model's 0).
struct ExteriorHeight {
  std::array<double, 2> at{};
  double heightMm = 0;
  bool existing = false;  // 現況 (else 計画)
  std::string name;
};

struct ExteriorWorks {
  std::vector<ExteriorWork> works;
  std::vector<ExteriorHeight> heights;
  std::vector<std::array<double, 4>> slopes;  // lane exterior3: the pairs of heights whose fall is asked for: x, y of one, x, y of the other
  std::vector<std::string> none;  // the kinds the person checked: there is none (なし)
  std::string source;             // optional
  bool empty() const { return works.empty() && heights.empty() && slopes.empty() && none.empty() && source.empty(); }
};

// The kinds (code, name), in the order the 外構表 and the screen list them.
const std::vector<std::pair<std::string, std::string>>& exteriorKinds();
std::string exteriorKindName(const std::string& kind);
bool exteriorKindIsArea(const std::string& kind);  // an outline is asked for (駐車・アプローチ・舗装・植栽帯; lane exterior3: 犬走り・カーポート・物置)
// Lane exterior3
bool exteriorKindIsPaved(const std::string& kind);       // 駐車・アプローチ・舗装・犬走り: layers, an edge and joints
bool exteriorKindIsStructure(const std::string& kind);   // カーポート・物置・サイクルポート: whether it is a building is to be asked
bool exteriorKindOnlyWhenPlanned(const std::string& kind);  // not asked for when there is none (犬走り and the three)
inline constexpr const char* kExteriorBuildingWords = "建築物かどうかは確認が要る（判定していない）";

ExteriorWorks exteriorWorksOf(const Document& document);
ExteriorWorks exteriorWorksFromJson(const std::string& json);
// The JSON as kept (and as set_exterior_works takes it), checked: {"works", "heights", "none", "source"}. "{}" for nothing.
Result<std::string> normalizeExteriorWorks(const std::string& json);

// The mark of a work on the drawing and in the 外構表: 門1 門扉・門柱, 駐1, ア1, 舗1, 植1, 樹1
// (kanji: P1 is a measured point of the building's contact line on the same drawing).
std::vector<std::string> exteriorMarks(const ExteriorWorks& works);
// Its size in words: 「13.75 m²（2,500×5,500）」, 「幅 1,800」, 「3 本」.
std::string exteriorSizeText(const ExteriorWork& work);

// ---- 外構図 ----
inline constexpr const char* kExteriorPlanPreset = "exterior_plan";  // draw::ViewSpec::framingPreset, on a site plan
inline constexpr const char* kExteriorPlanTitle = "外構図";
inline bool exteriorPlan(const draw::ViewSpec& spec) { return spec.framingPreset == kExteriorPlanPreset; }
// Whether the construction set has one: a site, with something outside the building given.
bool hasExteriorPlan(const Document& document);
draw::ViewSpec exteriorPlanSpec();
// makeView's last step for this preset: the works, the heights, and the site plan's notes cut to what this drawing is for.
void addExteriorPlanMarks(const Document& document, const draw::ViewSpec& spec, draw::View& view);
// Lane housefix2: the works on the application's 配置図: thin outlines with their names (it has no 外構図 in its set, and what
// was given was on none of its papers). What is to be taken away is left to the 外構図.
void addSitePlanExterior(const Document& document, const draw::ViewSpec& spec, draw::View& view);
// 外構表: a row per work and per 塀 (its own input's words), then the kinds not given.
draw::Table exteriorTable(const Document& document);
// Lane refcompare5: beside it, of what set_site_drainage has: each ます (lane exterior3: where it is, its top too, and the 管底 worked
// out by the pipes' slopes where it can be; 「未入力」 where not given), and what each pipe falls by the 管底 at its two ends beside the
// slope given. A table with no row is not there.
inline constexpr const char* kExteriorBasinTitle = "外構のますの表";
inline constexpr const char* kExteriorPipeFallTitle = "外構の排水管の勾配の表";
std::vector<draw::Table> exteriorDrainageTables(const Document& document);
struct DrainagePoint;
struct DrainageInvert;
// Lane exterior3: what does not go together in one ます by its own 天端・深さ・管底 (「要確認：…」); empty: nothing to say.
std::string basinProblem(const DrainagePoint& point, const std::optional<DrainageInvert>& invert);
// Lane detailrest2 (ExteriorSections.cpp): the new 塀 and 門柱 cut across and the 門扉 from their front, at 1:20, by the sizes given
// alone; the same section once for all it is of. No sheet when none has its height.
inline constexpr const char* kExteriorSectionTitle = "塀・門の断面図";
inline constexpr const char* kExteriorSectionWallTitle = "塀・門・擁壁の断面図";  // lane detailrest3: with a 擁壁 on it
struct ExteriorSectionSheet {
  std::string name;
  draw::View view;
  double scale = 20.0;
};
std::vector<ExteriorSectionSheet> exteriorSectionSheets(const Document& document);
// Lane exterior3 (ExteriorPaving.cpp): the new paved surfaces cut across at 1:10, by the thicknesses given alone.
inline constexpr const char* kExteriorPavingTitle = "舗装の断面図";
std::vector<ExteriorSectionSheet> exteriorPavingSheets(const Document& document);

// Lane exterior3 (ExteriorGround.cpp): where a point of the site is, for a person to set it out: from the 通り芯, else from the two
// nearest sides of the boundary （「K1-K2 から 500・K2-K3 から 1,200」）, else its X and Y.
std::string outsidePlace(const Document& document, double x, double y);
// The ground's fall between two heights: the pairs a person asked for, then each height with its nearest (計画高 with 計画高, 現況 with
// 現況; not through the building). `high`, `low`: indices of ExteriorWorks::heights.
struct ExteriorGroundFall {
  std::size_t high = 0, low = 0;
  double runMm = 0, dropMm = 0;
  bool asked = false;       // by a person
  bool toBuilding = false;  // it falls to the building: the low end is by it, and nearer than the high one
  bool level() const { return dropMm < 1.0; }
  bool step() const { return runMm < dropMm; }  // a wall or a step between
  std::string slope() const;                    // 「1/50（2.0%）」, 「平ら」, 「段差」
};
std::vector<ExteriorGroundFall> exteriorGroundFalls(const Document& document);
inline constexpr const char* kExteriorGroundTitle = "地面の高さと勾配の表";
draw::Table exteriorGroundTable(const Document& document);  // no row: no height given
// What a person must look at: a ます whose pipe does not go down, a 管底 under its bottom, ground falling to the building, what may
// be a building (SiteFit.h: siteFitsMade).
struct SiteFit;
void siteFitsOfTheExterior(const Document& document, std::vector<SiteFit>& out);
}  // namespace sbr::doc
