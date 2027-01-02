#pragma once

// docs/lanes/region2.md (docs/research/regional_layers_nationwide.md §5 の 6〜10, docs/lanes/region-layers.md の残り 1〜3):
// the region's own rules a detached house meets that need the site's shape or the address, checked against the region
// data (assets/regions, the layers composed: 東京都 → 東京消防庁 → 世田谷区, or 神奈川県 → 横浜市):
//
//  - the building ordinance on the site (東京都建築安全条例 第2条 角敷地・第3条/第3条の2 路地状敷地・第6条 がけ;
//    横浜市建築基準条例 第3条 崖・第4条 敷地の形態): `building_ordinance` in the data. The flag lot's passage and the
//    cliff are what the person gives (SiteOrdinanceInputs, kept on the site outline's attribute "site_ordinance"); the
//    corner is found from the site's roads (two roads meeting at a vertex: their widths and the angle) and the
//    building's plan is compared with the cut's triangle;
//  - 法22条区域 and 新たな防火規制 (東京都建築安全条例 第7条の3) by the 地名地番's 丁目: candidates, never a pass;
//  - 世田谷区斜面地条例 第9条 (地階の住戸の居室): stage 3, when a storey is a basement;
//  - 世田谷区の高度地区の緩和 (水面・線路敷の 1/2, 北側の地盤が 1 m 以上高い時) applied to the slant, and the minimum
//    height 7 m along the roads the plan names (the person says whether the site is there).
// Where the region has no data the rows say so (未確認), never a pass.

#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {

class Document;
class Modeler;
struct Region;

// What the person gives about the site for these rules. "" not given / "yes" / "no" for the choices.
struct SiteOrdinanceInputs {
  std::string flagLot;                    // the site meets the road only by a passage (路地状部分)
  double flagLengthMm = 0, flagWidthMm = 0;  // the passage's length and its narrowest width
  std::string cliff;                      // a cliff (がけ) on or by the site
  double cliffHeightMm = 0;               // its height (がけ高)
  double cliffDistanceMm = 0;             // from the cliff's foot (下端) to the building, horizontally
  std::string cliffSide;                  // "above" (the building on top) / "below"
  std::string cliffMeasure;               // "retaining_wall" (擁壁を設ける) / "exempt" (除く場合に当たる) / "none"
  std::string cliffPlace;                 // lane tablefix 9: where the cliff is, in words (「南の隣地との境」)
  std::string cornerCut;                  // the corner's cut (隅切り) is made into road-like ground
  double northWaterMm = 0;                // 高度地区: the width of water or a railway north (水面・線路敷など)
  double northGroundHigherMm = 0;         // 高度地区: how much higher the ground north is than the site's
  std::string minimumHeightArea;          // 高度地区: the site is in the area of the minimum height
  std::string area;                       // docs/lanes/kanto2.md: the part of the city (sub_areas) the site is in
  std::string source;                     // what it was read from (現況測量図 ...)
  // docs/lanes/regionhiro.md: the site's height above sea level (m), for a 垂直積雪量 given by a formula of it (広島県
  // 細則 第12条の3). None: not given.
  std::optional<double> siteElevationM;
};
SiteOrdinanceInputs siteOrdinanceInputs(const Document& document);
// The inputs as JSON text: {"flag_lot": {"is", "length_mm", "width_mm"}, "cliff": {"is", "height_mm", "distance_mm",
// "side", "measure", "place"}, "corner": {"cut"}, "height": {"north_water_mm", "north_ground_higher_mm", "minimum_area"},
// "source"} (the same keys set_site_ordinance takes).
std::string siteOrdinanceInputsJson(const SiteOrdinanceInputs& inputs);
// Lane tablefix 9: the cliff given, in one note: on the site plan its height and place, on the sections those with its
// distance to the building and the building's side; each 未入力 when not given, empty when no cliff is given. The place is
// words: the model has no line for it.
std::string cliffPlanNote(const Document& document);
std::string cliffSectionNote(const Document& document);
// Merges the sections given (JSON text in the form above; a section's keys left out stay) and keeps them on the site
// outline: one undo step. Fails without a site boundary, on a wrong value, or a locked outline.
Status setSiteOrdinance(Modeler& modeler, const std::string& patchJson);

// One corner of the site where two roads meet.
struct SiteCorner {
  gp_Pnt at;
  double angleDeg = 0;            // the site's inner angle there
  double widthA = 0, widthB = 0;  // the roads' widths (0: not given)
  bool needsCut = false;          // the region's rule asks for a cut here
  std::vector<gp_Pnt> triangle;   // the cut (base = the rule's base), when needed
  bool buildingInside = false;    // the building's plan (under the clear height) reaches into it
  bool buildingKnown = false;     // there was a building plan to compare with
};
std::vector<SiteCorner> siteCorners(const Document& document);
std::vector<SiteCorner> siteCorners(const Document& document, const Region& region);  // with that region's corner rule

// Stage 1's rows: 路地状敷地, がけ, 角敷地の隅切り (the building ordinance) and 防火の区域（法22条・新たな防火規制）.
// Item names start with the words below (the panel finds them by these).
inline constexpr const char* kFlagLotItem = "路地状敷地の幅員";
inline constexpr const char* kCliffItem = "がけと擁壁";
inline constexpr const char* kCornerItem = "角敷地の隅切り";
inline constexpr const char* kFireAreaItem = "防火の区域（法22条区域・新たな防火規制）";
// docs/lanes/kanto2.md: a city whose values differ by its parts (相模原市: V0 and 垂直積雪量 by the former towns; さいたま市:
// V0 by the former cities): the region's "sub_areas" (each an id, a name, its values) and the part the person chose.
inline constexpr const char* kSubAreaItem = "市の中の区域（基準風速・垂直積雪量）";
// docs/lanes/regionhiro.md: a 垂直積雪量 given as a formula of the site's height above sea level (広島県建築基準法施行細則
// 第12条の3): d = do + alpha × (elevation − base), never under `minM`. `doM` 0: none.
struct RegionSnowFormula {
  double doM = 0, baseElevationM = 0, alpha = 0, minM = 0;
  std::string article;
  bool known() const { return doM > 0; }
};
struct RegionSubArea {
  std::string id, name;
  double windV0 = 0, snowDepthM = 0;  // 0: the region's own value (or none)
  std::string note;  // docs/lanes/kanto3.md: the value in words where it is not a number (告示式による数値)
  // docs/lanes/regionhiro.md: the 省エネ 地域の区分 of the part (告示265号 別表第10, 0: the region's own or none), the
  // 垂直積雪量's formula of the part, and the town names (町名) the 地名地番 starts with after the city's name, so the
  // part is found from the address (a town not listed: the person chooses).
  int energyZone = 0;
  RegionSnowFormula snowFormula;
  std::vector<std::string> towns;
};
struct RegionSubAreas {
  std::string label, question, note, sourceText;
  std::vector<RegionSubArea> areas;
  std::string townsSource;  // docs/lanes/regionhiro.md: where the towns of each part were read
};
RegionSubAreas regionSubAreas(const Region* region);
// docs/lanes/regionhiro.md: the part of the city the site is in: the person's choice, else the one whose towns the
// 地名地番 names (after the city's name); `how` 入力 / 地名地番から, "" (none).
struct SiteSubArea {
  std::optional<RegionSubArea> area;
  std::string how;
};
SiteSubArea siteSubArea(const Document& document);
// The town (町名) of a 地名地番 after the region's name: 「広島県庄原市三日市町496番地1」 → 三日市町496番地1 (the rest
// is compared with the parts' towns by their start).
std::string addressAfterRegion(const Region& region, const std::string& address);
// The site's 基準風速 V0 (告示1454号): the chosen part's value, else the region's one; 0 when not known, with `missing`
// saying why in words (no data, or the part not chosen); `basis` the source and the part.
struct SiteWind {
  double v0 = 0;
  std::string basis, missing;
  std::string part;  // the part of the city it was taken for ("" when the city has one value)
};
SiteWind siteWind(const Document& document);
// Lane region1: the above from the region's own data only (siteWind also takes a national candidate the person confirmed,
// RegionValues.h, where the region's data has none).
SiteWind siteWindOfRegion(const Document& document);
// docs/lanes/regionhiro.md: the site's 省エネ 地域の区分 as the region's data gives it (告示265号 別表第10; the part of
// the city where it differs): 0 when not known, `missing` saying why.
inline constexpr const char* kEnergyZoneItem = "省エネの地域区分（地域のデータ）";
struct SiteEnergyZone {
  int zone = 0;
  std::string basis, missing, part;
};
SiteEnergyZone siteEnergyZone(const Document& document);
SiteEnergyZone siteEnergyZoneOfRegion(const Document& document);  // lane region1: the region's own data only
// docs/lanes/regionhiro.md: the site's 垂直積雪量 (令86条3項, the 特定行政庁's 細則): a number of the region (or its
// part), or a formula of the site's height above sea level; 0 when not known, `missing` saying why (no data, the part
// not chosen, or the height not given: 「敷地の標高の入力が要る」). `formula` the formula and the numbers in words.
inline constexpr const char* kSnowItem = "垂直積雪量（特定行政庁の細則）";
struct SiteSnow {
  double depthM = 0;
  std::string basis, missing, formula, part;
  bool byFormula = false;  // the region gives a formula (the height is needed)
  bool hasData = false;    // the region has a 垂直積雪量 at all (a number or a formula)
};
SiteSnow siteSnow(const Document& document);
SiteSnow siteSnowOfRegion(const Document& document);  // lane region1: the region's own data only
// docs/lanes/regionhiro.md: the cliff rule's height for the building's side (広島県: above, a cliff over 2 m; below, one
// of 5 m or more): `heightM`, and whether a cliff of exactly that height is in (以上) or not (超). In the data:
// "cliff": {"height_over_m": 2, "below": {"height_min_m": 5}} ("above" / "below", each "height_over_m" (超) or
// "height_min_m" (以上), and "distance_factor" where the side's differs); a side left out takes "height_over_m".
struct CliffThreshold {
  double heightM = 0;
  bool inclusive = false;
  double factor = 0;
  bool reaches(double cliffHeightMm) const;  // the cliff is in the rule on this side
  std::string text() const;                  // 「2 m を超える」「5 m 以上の」
};
struct CliffRule {
  bool known = false;  // the region's data has a cliff rule
  CliffThreshold above, below;
  bool belowFromTop = false;  // a building below: measured from the cliff's top (上端), else its foot (下端)
  bool sidesDiffer() const;
  std::string article;
};
CliffRule siteCliffRule(const Document& document);
std::vector<PermitCheck> siteOrdinanceChecks(const Document& document);
// docs/lanes/ordinance2.md: the 路地状・がけ・角敷地 rows alone, by a given region's building ordinance (a prefecture's
// layer can be read before a municipality of it is in the data). In the data, beyond the forms above: "flag_lot":
// {"large": {"floor_area_over_m2", "rows"}} (any structure); "cliff": {"by_text": true} (measured another way: the words
// are shown, nothing judged) or {"none": true}; "corner_cut": "leg_m" (隅角をはさむ辺の長さ) for "base_m",
// "either_road" (one narrow road is enough), "other_road_width_under_m"; no "clear_above_m": the whole height.
std::vector<PermitCheck> buildingOrdinanceChecks(const Document& document, const Region& region);
PermitCheck fireAreaCheck(const Document& document);
// docs/lanes/kanto3.md: a 路地状 table's rows (JSON: [{length_up_to_m | length_under_m, width_m}, ...], 「以下」 or 「未満」):
// the width a passage of the length needs (mm, 0: none) and the rows in words.
double flagLotWidthFor(const std::string& rowsJson, double lengthMm);
std::string flagLotRowsText(const std::string& rowsJson);
// The 丁目 of a 地名地番 after the region's name: 「東京都世田谷区太子堂二丁目1番」 → town 太子堂, 2 (0: none).
struct AddressChome {
  std::string town;
  int chome = 0;
};
AddressChome addressChome(const std::string& address);

// Stage 3 (when a storey is a basement): the region's rule on a basement dwelling's rooms (世田谷区 第9条). Nothing
// when no storey is a basement.
inline constexpr const char* kBasementDwellingItem = "地階の住戸の居室（区市の条例）";
void addBasementDwellingCheck(const Document& document, std::vector<PermitCheck>& out);

// Stage 10: the site's height district with the region's relief applied (the slant's distance moved out by half the
// water's width, its height raised by (difference − 1 m) × factor), the relief in words, and the minimum height row.
std::optional<HeightDistrictRule> siteHeightDistrictRule(const Document& document);
std::optional<HeightDistrictRule> relievedHeightDistrictRule(const Document& document, const std::string& code);  // lane twozones1: of any 高度地区
std::string heightDistrictReliefText(const Document& document);
inline constexpr const char* kMinimumHeightItem = "高さの最低限度（高度地区）";
void addMinimumHeightCheck(const Document& document, std::vector<PermitCheck>& out);

// Everything above for the AI (site_ordinance): the inputs, the region's values used, the corners and the rows.
std::string siteOrdinanceJson(const Document& document);

}  // namespace sbr::doc
