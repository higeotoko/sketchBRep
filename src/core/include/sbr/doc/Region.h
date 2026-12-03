#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace sbr::doc {

class Document;

// docs/388: the rules that change with the city (市町村・特定行政庁) are data, one file per region in assets/regions
// (docs/research/regional_rules_layer.md): the national rules stay in the code and are always checked; a region's own
// values (its fees, its height districts ...) come from its file, each with its source and the day it was checked.
// Where a region has no data, the results say so (未確認), never a pass. 横浜市 (jp-14100) is the first.
struct RegionSource {
  std::string title, url, checkedOn, record;
  std::string citation;  // how the drawings and tables name it (e.g. the leaflet and its edition)
};
struct RegionFeeBracket {
  std::optional<double> upToM2;  // inclusive; none: no upper bound
  std::string text;
  int fee = 0;
};
struct RegionHeightDistrict {
  std::string code;
  std::string name;  // e.g. 第1種高度地区 (shown after the region's name)
  double heightCapMm = 0;
  std::optional<double> northRiseMm;
};
// docs/391: a row of the region's intake check sheets (受付チェックシート), as the forms give it. `kind` is the 図書の
// 種類 (規則1条の3's name): the app looks for the drawing set's sheets by it. `check`: a box the project outline answers
// (outline_summary, fire_consent, agreement_form, power_of_attorney, supervisor, structural_review, energy_review).
struct RegionIntakeRow {
  std::string form, group, kind, need, note, check;
};
// docs/lanes/rules-fire.md (A2-4): the region's fire prevention ordinance (火災予防条例) on 住宅用防災警報器: the places
// it adds to the national ones (消防法施行令 第5条の7・総務省令第138号, kept in the code) and where on a ceiling or a
// wall they go. `source.url` empty: the region's ordinance is not in the data.
struct RegionHomeFireAlarmPlace {
  std::string place;  // "kitchen" (the room kinds of roomKinds())
  std::string article, kind, fallbackKind, fallbackNote;
};
struct RegionHomeFireAlarms {
  RegionSource source;
  std::vector<RegionHomeFireAlarmPlace> extraPlaces;
  double ceilingFromWallM = 0;  // 天井：壁又ははりから（以上）
  double wallBelowCeilingMinM = 0, wallBelowCeilingMaxM = 0;
  double fromAirOutletM = 0;  // 換気口等の空気吹出し口から（以上）
  std::string note;
};
// docs/lanes/smallrules.md (A8-6): the region's 基準風速 V0 (令第87条第2項, 平成12年建設省告示第1454号 第2). 0: not in the
// data (never the notice's (1) 30 m/s by default: which area a town is in is read from the notice's list).
struct RegionWind {
  RegionSource source;
  double v0Mps = 0;
  std::string note;
};
// docs/lanes/rules-fire.md (A4-4): the region's own 地盤面 for 法52条3項 (法52条5項の条例). `source.url` empty: none.
struct RegionBasementGround {
  RegionSource source, handling;
  std::vector<std::string> zones;  // codes of the height zones (heightZoneChoices) it covers
  std::vector<std::string> uses;   // words of the uses it covers (共同住宅・長屋・老人ホーム等)
  std::string rule, note;
  double lowestBandM = 0;
};
struct Region {
  std::string id, name;
  RegionHomeFireAlarms homeFireAlarms;   // docs/lanes/rules-fire.md
  RegionBasementGround basementGround;   // docs/lanes/rules-fire.md
  RegionWind wind;                       // docs/lanes/smallrules.md
  RegionSource feeSource;
  std::vector<RegionFeeBracket> confirmationFees;  // empty: the region's fees are not in the data
  RegionSource heightDistrictSource;
  double heightDistrictNorthSlope = 0;
  std::vector<RegionHeightDistrict> heightDistricts;
  RegionSource fireSpreadSource;   // the region's own handling of 延焼のおそれのある部分 (url empty: none)
  RegionSource intakeFormsSource;  // the region's intake forms (受付書式)
  std::vector<RegionIntakeRow> intakeRows;  // docs/391; empty: the region's intake forms are not in the data
  std::string drawingListForm;              // the form whose drawing list (図面リスト) names the kinds per sheet
  std::string feeNote;                      // how the fee table was read and checked
  // docs/394 (A5-4): the rest of the fees (the region's ordinance): the factor for a change of plan (計画の変更等), the
  // interim inspection, the completion inspection (after an interim inspection / without), what an energy-reviewed
  // detached house adds to it; with the ordinance as read.
  RegionSource feeOrdinance;
  double changeFactor = 0;  // 0: not in the data
  std::string changeNote;
  std::vector<RegionFeeBracket> interimFees, completionFeesAfterInterim, completionFees;
  std::string interimNote, completionNote, completionEnergyNote;
  int completionEnergyDetachedAdd = 0;
  // docs/400 (A5-4): the energy review's fee for a detached house by its evaluation method ("a", "i", "u": the fee under
  // and at or over `energyReviewEdgeM2`); empty: not in the data.
  std::map<std::string, std::pair<int, int>> energyReviewDetached;
  double energyReviewEdgeM2 = 0;
  std::string energyReviewNote;
  RegionSource buildingOrdinance;           // the region's building ordinance (建築基準条例 ...)
  std::vector<RegionSource> links;          // more pages for the person (手続き ...)
};

// Every region with data (built into the program from assets/regions).
const std::vector<Region>& regions();
const Region* regionById(const std::string& id);
// docs/390 (A10-2): the region of the site and how it was found. The project outline's 地域のデータ ("region") is
// the person's choice: a region's id, or "none" (the national rules only). Not given (the default): the first
// region whose name the 地名地番 starts with (or holds); else the one whose height district the site is given; else
// none.
struct RegionChoice {
  const Region* region = nullptr;
  std::string how;  // 選択 / 地名地番から / 高度地区から / 使わない（選択） / 該当なし
};
RegionChoice regionChoiceOf(const Document& document);
const Region* regionOf(const Document& document);
// The choices of the project outline's 地域のデータ: every region's id and name, then "none".
std::vector<std::pair<std::string, std::string>> regionOutlineChoices();
// A region's confirmation fee for a floor area (m2), as its data gives it; 0 when it has none.
int regionConfirmationFee(const Region& region, double squareMetres, std::string* bracket = nullptr);
// docs/394: the fee of a bracket table for an area (m2); 0 when none fits or the area is not positive.
int bracketFee(const std::vector<RegionFeeBracket>& table, double squareMetres, std::string* bracket = nullptr);
// A height district's rule by its code, in whichever region has it.
const RegionHeightDistrict* heightDistrictByCode(const std::string& code, const Region** region = nullptr);
// The height districts the data knows, for a message: e.g. 「横浜市の第1種〜第7種高度地区」.
std::string heightDistrictsKnown();

}  // namespace sbr::doc
