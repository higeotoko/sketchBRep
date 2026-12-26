#pragma once

// Lane rebarloft (docs/428 「致命傷になりうる物」の 3, docs/lanes/rebarloft.md): 小屋裏物置 (an attic storage, ロフト).
//
// What the person puts (kept as JSON in the document's settings, DocumentSettings::atticStorages, one undo step per
// change): its outline in plan, the storey it is used from (the level's name, 「2FL」), the height of its floor, its
// highest and average inner heights (内法高さ), how one gets up (はしご / 固定階段 and the stair's plan area) and its
// windows' area. Nothing is taken from the roof's shape: the heights are the person's (見る事 when the roof changes).
//
// What it is checked against (research note rebar-loft-source.md §2, read 2026-12-05):
// - 階として扱わない（技術的助言）: 平成12年6月1日 建設省住指発第682号: 最高の内法高さ 1.4 m 以下、水平投影面積がその
//   存する部分の床面積の 1/2 未満. The advice says nothing about the floor area: that is the 特定行政庁's handling.
// - 床面積に入れない（特定行政庁の取扱い）: the region's data "attic_storage" (横浜市: 神奈川県建築基準法取扱基準 第6章
//   6-1-1, made a review standard by 横浜市建築基準法取扱基準集). Where the region has no such data: 未評価 (見る事).
// - 壁量に足す（法）: 昭和56年建設省告示第1100号 第三 第1項一号・第2項（令和6年国土交通省告示第447号、令和7年4月1日
//   施行。平成12年告示第1351号は廃止）: 当該階又は上の階の物置等は、当該階の床面積に小屋裏面積 a = (h / 2.1) × A を加え
//   る（h：内法高さの平均 m、同一階に複数ある時はそれぞれの h の最大。A：水平投影面積 m²）。A がその存する階の床面積の
//   1/8 以下なら 0 にできる. 第四（側端部分）も同じ（ここでは側端部分に掛かる分だけを足す。読みは docs/lanes/rebarloft.md）.

#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
class Modeler;
struct PermitCheck;
struct FloorLevel;

struct AtticStorage {
  std::string name, level;       // level: the storey it is used from (a level's name)
  std::vector<gp_Pnt> outline;   // plan (z = 0), counter-clockwise
  double floorZ = 0;             // world mm
  double hMax = 0, hAvg = 0;     // mm
  std::string access = "ladder"; // ladder / fixed_stair
  double stairAreaM2 = 0;        // a fixed stair's plan area (counted in the storage's, 神奈川県取扱基準)
  double windowAreaM2 = 0;
  std::string wallFloor;         // the wall quantity's storey id (else from the level's name: 2FL → 2F)
  double areaM2() const;         // the outline's area
  double countedM2() const { return areaM2() + (access == "fixed_stair" ? stairAreaM2 : 0.0); }
};
struct AtticStorages {
  std::vector<AtticStorage> items;
  bool eighthZero = true;  // 「零とすることができる」: false adds a even at 1/8 or less
  // 告示1100号 第四 一号 (四分割法): what a side part's floor area takes of a. "covered" (the default: the owner's word,
  // 2026-12-05 「掛かる分だけ」): the part of each storage over the side part. "whole": the words as they stand (「当該階の
  // 床面積に…小屋裏面積を加えた面積」): the storey's whole a added to every side part (on the safe side).
  std::string sideParts = "covered";
  std::string source;
};
AtticStorages atticStoragesOf(const Document& document);
// Lane smallfix9 (owner 2026-12-09): whether a level is the floor of a 小屋裏物置: a level put at a storage's floor_z (within
// 50 mm: 「ロフトFL」 for its slab) whose storage is no storey by its height (最高の内法高さ 1.4 m 以下, 住指発第682号). Such a
// level is not one more floor to climb to (工程 5 の階段: 平屋 stays 「対象外」), and a storage taken on it is used from the storey
// under it (atticStoragesOf gives that storey's level). A storage over 1.4 m keeps its level a storey (stage 3 says 要確認).
bool atticFloorLevel(const Document& document, const FloorLevel& level);
// The input checked and written in one form (throws nothing: the failure's words).
Result<std::string> atticStoragesText(const Document& document, const std::string& input);
// set_attic_storages: checked, then one undo step.
Status setAtticStorages(Modeler& modeler, const std::string& input);

// One storage's share of the 小屋裏面積 for the wall quantity: the wall calculation's storey (its index in `floors`, -1:
// none matched), A (m², with a fixed stair), the h used (m: the largest average of the storages of that storey), a (m²)
// and the words of how.
struct AtticWallShare {
  std::size_t item = 0;
  int floor = -1;
  double A = 0, h = 0, a = 0;
  bool zeroed = false;
  std::string basis;
};
// `floors`: the wall calculation's floors ([{id, name, area_m2}], low to high). A storage adds its a to its storey and
// every storey under it (「当該階又は上の階」).
std::vector<AtticWallShare> atticWallShares(const Document& document, const nlohmann::json& floors);
// The part of a storage's outline inside a plan rectangle (x0, x1, y0, y1, mm), m².
double atticAreaIn(const AtticStorage& storage, double x0, double x1, double y0, double y1);

// For the AI: the storages with their checks (attic_storages).
std::string atticStoragesJson(const Document& document);
// Stage 3 (平面): per storage, 階・床面積に入れないかの照合 (rows only when there are some).
std::vector<PermitCheck> atticPlanChecks(const Document& document);
// Stage 7 (耐力壁): the 小屋裏面積 added to the wall quantity (a row only when there are storages).
std::vector<PermitCheck> atticWallChecks(const Document& document);
// The drawing set's table (小屋裏物置の扱い), beside the floor-area sheets; no rows when there are none.
draw::Table atticStorageTable(const Document& document);
// A plan of the storey a storage is used from: its outline (dashed: above the cut) and its words; a section crossing it:
// its inner height as a dashed box and its words. The words go to `marks` (placed clear on the sheet).
std::vector<draw::Item> atticStorageItems(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                          std::vector<draw::View::BracingMark>& marks);

}  // namespace sbr::doc
