#pragma once

// Lane district (docs/406 その 13 の 2, the research note chikukeikaku-source.md §1・§2・§4): 地区計画 and 建築協定 — the
// case's inputs and the permit rows (A; the drawings, tables and forms are lane B's).
//
// - 地区計画の区域内の建築物の制限は、市町村が条例にした物だけが確認の対象（建築基準法 第68条の2 第1項、法6条1項の建築基準関係
//   規定）。条例にできる項目は令第136条の2の5 第1項（用途・容積率・建蔽率・敷地面積の最低限度・壁面の位置（高さ 2 m を超える
//   門・塀を含む）・高さの最高限度・垣又は柵の構造 ほか）。read on e-Gov on 2026-12-07.
// - 計画書にあって条例に無い項目は、都市計画法 第58条の2 の届出だけ（確認の対象でない）: listed as 「届出で確認」, never a pass
//   or a fail (the owner's decision 4).
// - 建築協定（法69〜77条）は確認の対象でない: its state and a notice only (the owner's decision 3).
// - The district's values are the case's input, never the app's data (the owner's decision 1): the 113 areas of 横浜市
//   alone change several times a year. The source (出典) is required: without it the row is 入力不足.
// - 確かめていない (the default) is never a pass: 未入力, which keeps the site plan a study (検討用).
// Kept as JSON in DocumentSettings::districtPlan: {"district": {...}, "agreement": {...}}; one undo step per change.

#include <map>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Document;
struct SiteFence;

// Row names (the panel finds its rows by them). Stage 1:
inline constexpr const char* kDistrictAreaItem = "地区計画の区域";
inline constexpr const char* kDistrictSiteAreaItem = "地区計画：敷地面積の最低限度";
inline constexpr const char* kDistrictUseItem = "地区計画：建築物の用途の制限";
inline constexpr const char* kDistrictRatioItem = "地区計画：建蔽率・容積率の最高限度";
inline constexpr const char* kDistrictNoticeItem = "地区計画：届出・認定の知らせ";
inline constexpr const char* kAgreementItem = "建築協定";
// Stage 10:
inline constexpr const char* kDistrictWallItem = "地区計画：壁面の位置の制限";
inline constexpr const char* kDistrictHeightItem = "地区計画：高さの最高限度";
inline constexpr const char* kDistrictFenceItem = "地区計画：垣又はさくの構造";
// Every district row starts with this (or is kDistrictAreaItem).
inline constexpr const char* kDistrictItemPrefix = "地区計画";

// The JSON as kept, checked and tidied (unknown keys and wrong values refused): {"district": {status, name, subarea,
// ordinance, source {title, url, checked_on, version, note}, items {...}, notification_only [{item, text}], procedures
// {notification, notification_month}}, "agreement": {status, name, consulted, source}}. "{}" for nothing.
Result<std::string> normalizeDistrictPlan(const std::string& json);
// The district part / the agreement part replaced by `section` (JSON text; {} or null takes it away), the rest kept.
Result<std::string> withDistrictSection(const std::string& keptJson, const std::string& key, const std::string& section);

// "unchecked" (default) / "outside" / "inside_no_rules" / "inside".
std::string districtStatus(const Document& document);
std::string agreementStatus(const Document& document);

// Stage 1's rows: 地区計画の区域, and when inside 敷地面積・用途・建蔽率容積率・知らせ; 建築協定.
std::vector<PermitCheck> districtSiteChecks(const Document& document);
// Stage 10's rows (inside only): 壁面の位置・高さ・垣さく.
std::vector<PermitCheck> districtElevationChecks(const Document& document);
// Everything for the AI (district_plan): the inputs, the rows, the wall position's measuring (limit_line, closest,
// under) and the height's figures, for lane B's drawings too.
std::string districtPlanJson(const Document& document);
// Words for the choices.
std::string districtStatusName(const std::string& status);
std::string agreementStatusName(const std::string& status);

// ---- Lane district2 (B: the drawings, tables and forms; docs/lanes/district2.md, DistrictPlanSheets.cpp) ----
// The district's name and subarea as the papers write it (「栄長尾台地区地区計画　A地区」); empty unless inside.
std::string districtTitle(const Document& document);
// The wall position's limits (mm, 0: none on that side) when inside and given.
struct DistrictWallLimits {
  double roadMm = 0, neighborMm = 0;
};
std::optional<DistrictWallLimits> districtWallLimits(const Document& document);
// The height's limit as a height district's rule (the absolute height, the north clause the eave chooses, the relief),
// when inside and given; none otherwise, `why` saying what is missing when the item is given but cannot be made.
std::optional<HeightDistrictRule> districtHeightRule(const Document& document, std::string* why = nullptr);
// The fence item when inside and given (its words, for the road's fences only or all).
struct DistrictFenceRule {
  std::string text;
  bool roadOnly = false;
};
std::optional<DistrictFenceRule> districtFenceRule(const Document& document);
// Whether a fence faces a road (a piece whose middle is within 1 m of a road's edge; one that only ends at the corner
// does not), as the stage 10 row reads 「道路に面するもの」.
bool districtFenceFacesRoad(const Document& document, const SiteFence& fence);
// 条例11条 (the site across the district's edge, or two subareas): the line across the site (plan points, the boundary's
// z), its words (「地区計画の区域の境界（北側：区域外）」) and which side the site's greater part is (the input).
struct DistrictStraddle {
  std::vector<gp_Pnt> line;
  std::string other;       // "outside" / the other subarea's name
  std::string majority;    // "this" / "other"
  std::string label;
};
std::optional<DistrictStraddle> districtStraddle(const Document& document);
// 「地区計画・建築協定」 {item, value, basis}: 「地区計画 区域内（A地区）・届出予定／建築協定 区域外」 (or 区域外 / 未確認). The
// 計画概要 writes the value in the basis of its その他の区域 row (whose value has the name): a row of its own ran the
// outline onto more sheets (例題H).
std::vector<std::string> districtOutlineRow(const Document& document);
// 第三面 5「その他の区域、地域、地区又は街区」: the words given, with the district's name added when inside and not in them.
std::string districtOtherZones(const Document& document, const std::string& given);
// 地区計画の照合表 (調べ物 §3.3; the 届出's 「制限に適合している状況」 too): one row per stage 1・10 row of the district, and
// a 「届出で確認」 row per item the plan has and the ordinance has not. Empty unless inside.
draw::Table districtCheckTable(const Document& document);
// 提出図書: the 届出書 (都市計画法 第58条の2), the 緑化率の適合証明 and the 形態意匠の認定 when the input asks for them, with
// the region's procedure page (the region data holds URLs only, never a district's values).
struct DistrictSubmission {
  std::string name, files, drawings, notes, url;
};
std::vector<DistrictSubmission> districtSubmissions(const Document& document);
// 建築協定等手続状況届出書 第二面 (横浜市 第１号様式): the two rows' fields for the Word form: check_agreement_consulted_done /
// _in_progress / _not_required, agreement_name; check_district_notified / _planned / _not_required, district_planned_month,
// district_area_name. A row not known (確かめていない) is left blank.
std::map<std::string, std::string> agreementFormSide2(const Document& document);
// Sections: the district's height limit along the cut, added to view.heightEnvelope (source 「地区計画 高さの最高限度」, the
// same pen and drawing as the height district's). Nothing when the district has no height limit.
void appendDistrictHeightEnvelope(const Document& document, draw::ViewSpec& view);
// Lane review10: 法第55条's absolute height (the 計画概要's height_limit, in a low-rise residential zone) above the 地盤面, across the
// site: a section showed the slants and the 高度地区 only, and gave the room left under them as if nothing were lower. Nothing
// without the limit, the zone or the 地盤面.
inline constexpr char kLowRiseHeightSource[] = "絶対高さ（法55条）";
void appendLowRiseHeightEnvelope(const Document& document, draw::ViewSpec& view);
inline constexpr const char* kDistrictHeightSource = "地区計画 高さの最高限度";

}  // namespace sbr::doc
