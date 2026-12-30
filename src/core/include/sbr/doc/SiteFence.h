#pragma once

// docs/lanes/fence.md (docs/428 §4 の 7): the site's fences (塀), as the person gives them, beside the retaining walls of
// SiteDrainage.h:
// - 法第2条第1号: a fence belonging to the building (これに附属する…塀) is part of the building.
// - 規則第1条の3 表二（一）: 配置図「補強コンクリートブロック造の塀の位置」「組積造の塀の位置」; the 構造詳細図's sizes,
//   structure, footing and materials are shown in the 仕様表's fence rows (as the 熊本県 作成例 0-3 does; the lane's
//   decision 5).
// - 令第62条の8 (補強コンクリートブロック造の塀) and 令第61条 (組積造のへい), read on e-Gov on 2026-12-05 (令和8年11月1日
//   施行の版): each new fence of those structures is compared with them. Existing fences are not compared (「既存」).
// - The height is taken from the lower side's ground at the fence's foot (the lane's decision 4: 令 does not say how;
//   the lower side is the safe side). A fence on a retaining wall is taken from the wall's top, with a row to ask the
//   確認検査機関 how to take its height.
// Kept as JSON in the document's settings (DocumentSettings::siteFences), one undo step per change. Drawn on the site
// plan; a comparison with the 令's values, never a structural approval.

#include <array>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Document;

struct SiteFence {
  std::vector<std::array<double, 2>> points;  // world X, Y (mm), 2 or more
  // reinforced_cb 補強コンクリートブロック造 / masonry 組積造 / fence フェンス / cb_fence 補強CB＋フェンス
  std::string structure;
  std::string status = "new";  // new 新設 / existing 既存 / remove 撤去
  bool baseExisting = false;   // cb_fence: the block part is there already (a new fence on it)
  double wallHeightMm = 0;     // the block (masonry) part, from the lower side's ground (on a retaining wall: its top)
  double fenceHeightMm = 0;    // the fence part (on the block part; a fence alone: from the ground)
  double thicknessMm = 0;      // the block (masonry) part's thickness
  bool noButtress = false;     // 控壁なし (given)
  double buttressSpacingMm = 0, buttressProjectionMm = 0;
  double buttressHeightMm = 0;  // lane detailrest2
  double barDiameterMm = 0, barSpacingMm = 0;  // 壁内の鉄筋（縦横）: 径・間隔
  bool edgeBars = false;       // 壁頂・基礎の横筋、端部・隅角部の縦筋を配置した
  std::string barAnchor;       // hook 末端をかぎ掛け / 40d 縦筋を径の 40 倍以上基礎に定着
  double footingDepthMm = 0;   // 基礎の丈
  double footingWidthMm = 0;   // 基礎の幅 (lane detailrest2)
  double embedmentMm = 0;      // 基礎の根入れの深さ
  std::string blockClass;      // A / B / C（建築用コンクリートブロックの種別）
  bool calculated = false;     // 令第62条の8 ただし書：構造計算で確かめた
  bool onRetainingWall = false;  // on a retaining wall (its height from the wall's top)
  std::string name, note;
};

struct SiteFences {
  std::vector<SiteFence> fences;
  bool none = false;  // the person checked: no fence (塀なし)
  std::string source;  // optional (現況測量図・既存の図面など)
  bool empty() const { return fences.empty() && !none && source.empty(); }
};

// As given, or nothing given.
SiteFences siteFencesOf(const Document& document);
// The same read from JSON as kept (the screen reads its rows with it before they are kept).
SiteFences siteFencesFromJson(const std::string& json);
// The JSON as kept (and as set_site_fences takes it), checked: {"fences": [...], "none": bool, "source": "..."}.
// "{}" for nothing.
Result<std::string> normalizeSiteFences(const std::string& json);

// One fence compared with the 令's values. `state`: 令の値内 / 規定外 / 入力不足 / 構造計算 / 既存 / 撤去 / 対象外.
struct FenceCheck {
  std::string state;
  std::string summary;              // one line: what it is and its heights
  std::vector<std::string> lines;   // per 号: 「一 高さ 1,200 ≦ 2,200 mm　令の値内」 ...
  bool attention = false;
  bool blocking = false;            // 規定外 / 入力不足 (the site plan is a study until settled)
};
FenceCheck fenceCheck(const SiteFence& fence);

// Words.
std::string fenceStructureName(const std::string& structure);
std::string fenceStatusName(const std::string& status);
// The site plan's words of a fence: 「塀（新設・補強CB造 H=1,200 t=150）」.
std::string fenceLabel(const SiteFence& fence);
// The fence's height as compared (the block part; a fence alone: its own) and the whole height over the ground.
double fenceComparedHeight(const SiteFence& fence);
double fenceTotalHeight(const SiteFence& fence);
// Whether the fence runs along a retaining wall (every point within 300 mm of one) of SiteDrainage.
bool fenceAlongRetainingWall(const Document& document, const SiteFence& fence);
// The fence's line moved sideways by `offset` mm (left of the way it runs: +), corners mitred.
std::vector<std::array<double, 2>> offsetFenceLine(const std::vector<std::array<double, 2>>& points, double offset);

// Stage 1 (敷地・配置図): a row per fence and the rows to look at (擁壁の上の塀・CB の上のフェンス).
std::vector<PermitCheck> siteFenceChecks(const Document& document);
// Stage 11 (一式の突合せ): the fences on the site plan and in the 仕様表.
PermitCheck siteFenceSetCheck(const Document& document);
// The 仕様表's fence rows (熊本 0-3 の形: 構造・高さ・厚さ・控壁・材料の種別・補強筋・補強筋端部・基礎), headers
// 区分・事項・内容・状態・詳しくは. Nothing when no fence is given.
std::vector<std::vector<std::string>> fenceSpecificationRows(const Document& document);
// The 仕様表's note on them (the 令's articles and the day they were read); empty when no fence is given.
std::string fenceSpecificationNote(const Document& document);

}  // namespace sbr::doc
