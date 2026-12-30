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
  std::vector<std::string> none;  // the kinds the person checked: there is none (なし)
  std::string source;             // optional
  bool empty() const { return works.empty() && heights.empty() && none.empty() && source.empty(); }
};

// The kinds (code, name), in the order the 外構表 and the screen list them.
const std::vector<std::pair<std::string, std::string>>& exteriorKinds();
std::string exteriorKindName(const std::string& kind);
bool exteriorKindIsArea(const std::string& kind);  // an outline is asked for (駐車・アプローチ・舗装・植栽帯)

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
// Lane refcompare5: beside it, of what set_site_drainage has: each ます (size, depth, 管底, cover; 「未入力」 where not given), and
// what each pipe falls by the 管底 at its two ends beside the slope given. A table with no row is not there.
inline constexpr const char* kExteriorBasinTitle = "外構のますの表";
inline constexpr const char* kExteriorPipeFallTitle = "外構の排水管の勾配の表";
std::vector<draw::Table> exteriorDrainageTables(const Document& document);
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
}  // namespace sbr::doc
