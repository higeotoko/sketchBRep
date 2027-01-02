#pragma once

// docs/308: 基礎・地盤説明書. The ground survey's results as the person gives them (method, date, soil, the
// long-term allowable bearing, improvement, frost depth, the source) and the foundation the model has
// (the generated foundation plans: kind, stem, slab or footing, how deep under GL), set side by side with
// the figures of 平成12年建設省告示第1347号 (基礎の構造方法). The comparison is with the notice's figures
// only: it is not a structural calculation, and what the model does not hold (rebar) is 未評価.

#include <optional>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

struct FoundationGround {
  std::string surveyMethod;  // e.g. スクリューウエイト貫入試験
  std::string surveyDate;    // as written, e.g. 2026-10-01
  std::string soil;          // 土質・地盤の種類
  std::optional<double> allowableKNm2;  // 地盤の長期許容応力度 (kN/m²), improved ground: after improvement
  std::string basis;         // how it was found, e.g. 平成13年国交告第1113号第2 (3) 式
  std::string improvement;   // 地盤改良: empty = not given, "なし" or the method
  std::optional<double> frostDepthMm;
  std::string source;        // the survey report
  // Lane ground1 (docs/lanes/ground1.md), each a JSON object's text, "" = not given:
  //  sws: {base_depth_mm (the foundation's bottom under GL), step_cm (the length one reading stands for, 25), rows: [{depth_mm
  //       (the reading's bottom), wsw_kn, nsw (half turns per metre) | half_turns (per step), sinks}]};
  //  improvementDetail: {type surface|column|small_steel_pile|replacement, diameter_mm, length_mm, thickness_mm, depth_mm,
  //       spacing_mm, count, design (the improvement design's name)};
  //  settlementReview: {text, source}: a person's record of the 沈下の検討 the notice asks for after a layer that sank.
  std::string sws, improvementDetail, settlementReview;
  bool empty() const {
    return surveyMethod.empty() && surveyDate.empty() && soil.empty() && !allowableKNm2 && basis.empty() &&
           improvement.empty() && !frostDepthMm && source.empty() && sws.empty() && improvementDetail.empty() && settlementReview.empty();
  }
};

// Lane ground1 (JSON passed as text: this header is included where nlohmann is not). The SWS report table pasted (tab, comma or
// space separated, a header line optional) -> the text of rows [{depth_mm, wsw_kn?, nsw? | half_turns?, sinks}]. nullopt with the
// line that cannot be read in `error`.
std::optional<std::string> parseSwsText(const std::string& text, std::string& error);
// The input {text | rows, base_depth_mm, step_cm} (JSON text) checked and written in one form ("" with `error` when it cannot be).
std::string normalizeSws(const std::string& inputJson, std::string& error);
std::string normalizeImprovementDetail(const std::string& inputJson, std::string& error);
// qa as 平成13年国土交通省告示第1113号 第2 (3) 式 reads in the 審査マニュアル (p.115): qa = 30 + 0.6 Nsw (kN/m²), Nsw the mean over the
// 2 m under the foundation's bottom of the half turns per metre (a reading over 150 counts as 150); the rows weighted by
// how much of each lies in the 2 m. status: none (no table) | ok | undecided (text names what is missing).
struct SwsStudy {
  std::string status = "none";
  std::optional<double> nswMean, qa;
  std::string formula, text;
  std::string rowsUsed = "[]", sinkLayers = "[]";  // JSON texts
  std::size_t rowsUsedCount = 0, sinkCount = 0;  // sinkCount: every layer that sank
  std::size_t sinkApplies = 0;                   // lane wood2: those the notice's ただし書 names (or whose load / depth is not known)
  std::string settlementStatus = "none";  // none | needed | recorded
  std::string settlementText;
};
SwsStudy swsStudyOf(const FoundationGround& ground);
std::string swsStudyJson(const FoundationGround& ground);  // JSON text

FoundationGround foundationGroundOf(const Document& document);

inline constexpr char kFoundationNoticeSource[] = "https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf";
inline constexpr char kFoundationNoticeCheckedOn[] = "2026-11-27";

// One row of the comparison: what, what the model / input says, the notice's figure, and the result:
// 規定内 / 規定外 / 未入力 / 未評価 / 対象外 / "" (no figure to compare with).
struct FoundationRow {
  std::string part, item, value, rule, result;
};
struct FoundationGroundStudy {
  FoundationGround ground;
  std::vector<FoundationRow> rows;
  bool hasFoundation = false;
};
FoundationGroundStudy foundationGroundStudy(const Document& document);
draw::Table foundationGroundTable(const FoundationGroundStudy& study);
// Lane permitread2: the load under the foundation and the timber piles' rows, for the 基礎・地盤説明書 (FoundationLoads.cpp). Not in
// the study itself: the contact area is measured on the model's concrete.
void addFoundationLoadRows(const Document& document, FoundationGroundStudy& study);

// docs/309: 基礎断面詳細図: the section of the first strip or mat foundation plan at its outer stem, drawn from
// the plan's own figures (stem, slab or footing, edge footing, packing, the sill above) with the ground line
// (GL) and the dimensions the 基礎・地盤説明書 compares (height above ground, thicknesses, depth under GL).
// Drawn to be laid out at 1:20. Empty when the model has no strip or mat foundation plan.
// Lane rebardraw1: `works`: the construction set's, with what is laid under the concrete. The scale it is drawn for is its
// spec.paperScale.
std::optional<draw::View> foundationDetailView(const Document& document, bool works = false);
// Lane readfix: that drawing's title (構造詳細図（べた基礎の断面）…), for the sheets that point at it; empty when there is none.
std::string foundationDetailTitle(const Document& document);
// The lowest measured ground touching the building, in the model's heights; none without the points or the datum's height.
std::optional<double> lowestGroundZ(const Document& document);

}  // namespace sbr::doc
