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

#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Document;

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

}  // namespace sbr::doc
