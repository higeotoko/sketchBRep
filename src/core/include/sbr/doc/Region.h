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
// docs/lanes/region-layers.md (§5 の 3): a height district's slant as a run of pieces: from a horizontal distance due
// north (`fromMm`, the start of the piece), the height there above the ground (`baseMm`) and the slope; the last piece
// runs on. One piece (横浜市: 立上り＋0.6) or several (世田谷区の第2・3種: ×1.25 to 8 m, then ×0.6 from 15 m).
struct RegionSlantSegment {
  double fromMm = 0, baseMm = 0, slope = 0;
};
struct RegionHeightDistrict {
  std::string code;
  std::string name;  // e.g. 第1種高度地区 (shown after the region's name)
  double heightCapMm = 0;  // the absolute height (絶対高さ); 0: none
  std::optional<double> northRiseMm;  // the slant's height at the boundary (its first piece's base); none: no slant
  std::vector<RegionSlantSegment> slant;  // empty: no slant
};
// The height of a slant at a distance due north (mm above the ground).
double slantHeightAt(const std::vector<RegionSlantSegment>& slant, double distanceMm);
// The slant in words: 「立上り 5.0 m・勾配 0.6」 (one piece) or 「真北方向の距離 8 m まで ×1.25＋5 m、8 m から ×0.6＋15 m」.
std::string slantText(const std::vector<RegionSlantSegment>& slant);
// docs/391: a row of the region's intake check sheets (受付チェックシート), as the forms give it. `kind` is the 図書の
// 種類 (規則1条の3's name): the app looks for the drawing set's sheets by it. `check`: a box the project outline answers
// (outline_summary, fire_consent, agreement_form, power_of_attorney, supervisor, structural_review, energy_review).
struct RegionIntakeRow {
  std::string form, group, kind, need, note, check;
};
// A5-3 (docs/lanes/intake.md): a field of the region's intake forms (受付チェックシート・手数料算定表) the case fills in,
// as the form names it; `check` says how the app fills and compares it (IntakeSheets.h); `line` where it is in the
// form's text as read; `brackets` a table the form itself prints (様式3 ②).
struct RegionIntakeField {
  std::string form, field, check, line, note;
  std::vector<RegionFeeBracket> brackets;
};
// docs/lanes/rules-fire.md (A2-4): the region's fire prevention ordinance (火災予防条例) on 住宅用防災警報器: the places
// it adds to the national ones (消防法施行令 第5条の7・総務省令第138号, kept in the code) and where on a ceiling or a
// wall they go. `source.url` empty: the region's ordinance is not in the data.
// docs/lanes/region-layers.md (§5 の 4): `place` is "kitchen" (台所: the room kind or a cooking room),
// "habitable_room" (every 居室, not only the bedrooms: 東京都), "stair_top" (every stair's top, whatever the bedrooms)
// or "stair_bottom_two_below_top". `altKind` / `altNote`: the other kind the ordinance lets the person choose (東京都の
// 台所：光電式か定温式); `fallbackKind`: the one it allows only where the first does not suit (横浜市の台所).
struct RegionHomeFireAlarmPlace {
  std::string place;
  std::string article, kind, fallbackKind, fallbackNote;
  std::string altKind, altNote;
};
struct RegionHomeFireAlarms {
  RegionSource source;
  std::vector<RegionHomeFireAlarmPlace> extraPlaces;  // "extra_places" (横浜市) and "places" (東京都)
  double ceilingFromWallM = 0;  // 天井：壁又ははりから（以上）
  double wallBelowCeilingMinM = 0, wallBelowCeilingMaxM = 0;
  double fromAirOutletM = 0;  // 換気口等の空気吹出し口から（以上）
  // The values of a guide (解説), not of the ordinance's text: used where the text gives none, and said so.
  RegionSource guidanceSource;
  double guidanceCeilingFromWallM = 0, guidanceFromAirOutletM = 0;
  std::string note;
  // docs/lanes/smallfix4.md (A2-4): the ordinance's exemption (横浜市 第35条の5, 東京都 第55条の5の4第2項): its article,
  // its words and the equipment it names (code, words). Empty `article`: the data has no exemption text (the person is
  // told the conditions are read in the ordinance).
  struct Exemption {
    std::string article, text;
    std::vector<std::pair<std::string, std::string>> equipment;
  } exemption;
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
// docs/lanes/height2.md (法56条の2・別表第四): the region's 日影規制 ordinance as a table (docs/research/
// height_two_roads_sky_shadow.md §6): which zone x 容積率 x 高度地区 (x the region's own inputs) is an 対象区域, with the
// 号 of 別表第四(に) and the 測定面 (the hours and the buildings of 別表第四 stay in the code). An empty list in a row
// matches anything. `heightDistrict` holds the classes the ordinance names ("first"/"second"/"third"/"none", 東京都):
// a municipality maps its district codes to them (`districtClass`, in "shadow_regulation_exceptions").
struct RegionShadowRow {
  std::vector<std::string> zones, heightDistrict;
  std::vector<int> ratios;  // 容積率 (%) ("far" in the file)
  std::string building;    // 四の項: "i" (イ) / "ro" (ロ); "" other items
  int item = 0;            // 別表第四(に)の号 1-3
  double planeM = 0;       // 0: the region's default (or the law's 1.5 m for 一の項 and 四の項イ)
  std::map<std::string, std::string> inputs;  // the region's own inputs (川崎市: tokyu_toyoko_side) it needs
  std::string note;
};
// 東京都 別表第二〜第五: an area of a municipality (丁目の各地内) where the row is changed: "exclude" (対象区域から除く),
// "item" (号を変える), "plane" (測定面を変える), "add" (対象区域に加える). `area` is the ordinance's words: the app asks
// the person whether the site is in it (丁目の一部のこともある).
struct RegionShadowException {
  std::string kind, article, area;
  std::vector<std::string> zones, heightDistrict;
  std::vector<int> ratios;
  int item = 0;
  double planeM = 0;
};
struct RegionShadowRegulation {
  RegionSource source;
  std::vector<std::string> inputs;  // the region's own inputs (keys of RegionShadowRow::inputs)
  double defaultPlaneM = 0;
  std::vector<RegionShadowRow> rows;
  std::string excludedNote, note;
  // From the municipality's own key (layers replace a key's whole: the prefecture's table stays the prefecture's).
  RegionSource exceptionsSource;
  std::vector<RegionShadowException> exceptions;
  std::map<std::string, std::string> districtClass;  // the region's height district code -> the ordinance's class
  std::string exceptionsNote;
  bool known() const { return !rows.empty(); }
};
// docs/lanes/region-layers.md: one layer the region's data is made of (国 is the code itself: not a file).
struct RegionLayer {
  std::string id, name, kind;  // kind: prefecture (都道府県) / fire (消防) / municipality (市区町村)
};
struct Region {
  std::string id, name;
  // docs/lanes/region-layers.md (docs/research/regional_layers_nationwide.md §2): the file's kind, the name with its
  // prefecture (「東京都世田谷区」), and the layers under it. The region is its layers then its own file, each top key
  // of a later one taking the place of an earlier one's whole (no mixing within a key); `itemFrom` says which layer
  // each key came from, `itemNone` the keys a layer says the region has none of ("none": true).
  std::string fullName, kind;
  std::vector<RegionLayer> stack;  // the layers under it, then itself
  std::map<std::string, std::string> itemFrom;  // top key -> the layer's id
  std::vector<std::string> itemNone;
  // docs/lanes/region2.md: each top key's JSON as composed (RegionOrdinances.cpp reads its own keys from it).
  std::map<std::string, std::string> raw;
  std::map<std::string, std::string> authorities;  // building / planning / fire
  bool isSite() const { return kind == "municipality"; }
  // The name of the layer a top key came from ("" when no layer has it).
  std::string layerOf(const std::string& key) const;
  RegionHomeFireAlarms homeFireAlarms;   // docs/lanes/rules-fire.md
  RegionBasementGround basementGround;   // docs/lanes/rules-fire.md
  RegionWind wind;                       // docs/lanes/smallrules.md
  RegionShadowRegulation shadow;         // docs/lanes/height2.md
  RegionSource feeSource;
  std::vector<RegionFeeBracket> confirmationFees;  // empty: the region's fees are not in the data
  RegionSource heightDistrictSource;
  double heightDistrictNorthSlope = 0;
  std::string heightDistrictLabel = "高度地区";  // the row's name after the region's: 最高限高度地区 (横浜市)
  // Where the north slant starts over a road north: "half_width_single_north_road" (横浜市: half the width, when the
  // road is a single parallel strip the person confirmed) or "opposite_side" (世田谷区: the road's far side).
  std::string heightDistrictNorthRoad = "half_width_single_north_road";
  std::string heightDistrictNote;
  std::vector<RegionHeightDistrict> heightDistricts;
  RegionSource fireSpreadSource;   // the region's own handling of 延焼のおそれのある部分 (url empty: none)
  RegionSource intakeFormsSource;  // the region's intake forms (受付書式)
  std::vector<RegionIntakeRow> intakeRows;  // docs/391; empty: the region's intake forms are not in the data
  std::vector<RegionIntakeField> intakeFields;  // A5-3 (docs/lanes/intake.md); empty: not in the data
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
  std::vector<RegionFeeBracket> completionEnergyDetachedBrackets;  // docs/lanes/kanto2.md: by area (さいたま市)
  // docs/400 (A5-4): the energy review's fee for a detached house by its evaluation method ("a", "i", "u": the fee under
  // and at or over `energyReviewEdgeM2`); empty: not in the data.
  std::map<std::string, std::pair<int, int>> energyReviewDetached;
  double energyReviewEdgeM2 = 0;
  std::string energyReviewNote;
  RegionSource buildingOrdinance;           // the region's building ordinance (建築基準条例 ...)
  std::vector<RegionSource> links;          // more pages for the person (手続き ...)
  // Lane district2 (docs/406 その 13 の 2 ①): the pages of the 地区計画 procedures (notification 行為の届出, greening 緑化率,
  // design 形態意匠の認定, agreement_form 建築協定等手続状況届出書, ordinance 条例): URLs only, never a district's values.
  std::map<std::string, RegionSource> districtProcedures;
};

// Every region with data (built into the program from assets/regions), the layers composed; the layers themselves
// (東京都, 東京消防庁 ...) are in it too, with isSite() false.
const std::vector<Region>& regions();
// The regions a site can be in (市区町村), in the order of their ids.
std::vector<const Region*> siteRegions();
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
// docs/lanes/ordinance2.md §7 (オーナー 2026-12-24): no municipality's file for the site: the prefecture's own ordinance
// (its layer's building_ordinance, shadow_regulation and corner_coverage; nothing else of it: a prefecture's fees or
// 細則 are not a town's), always with `caution` (the municipality's own ordinance is not checked). `region` is null when
// a municipality's file is used, when the person chose "none", or when the prefecture has no file.
inline constexpr const char* kPrefectureOnlyState = "都道府県の値だけ（市町村は未確認）";
struct PrefectureOrdinance {
  const Region* region = nullptr;
  std::string municipality;  // the town the address names ("" not read)
  std::string caution;
};
PrefectureOrdinance prefectureOrdinanceOf(const Document& document);
// The region whose ordinance the site is read with: regionOf, else the prefecture's. Only for the rows that carry the
// caution (がけ・路地状・角敷地・日影・角地の建蔽率); everything else reads regionOf.
const Region* ordinanceRegionOf(const Document& document);
// Lane review10: the app reads the 床面積・建築面積 handling of porches, canopies and bay windows from 神奈川県's 取扱基準. For a
// site known to be elsewhere (its 地名地番, else its region): 「〔参考：敷地は神奈川県の外…〕」; empty in 神奈川県, or
// when the place is not known.
std::string kanagawaRuleAside(const Document& document);
// The region a 地名地番 names (「東京都世田谷区…」「世田谷区…」, docs/research/regional_layers_nationwide.md §5 の 11): its
// full name first, then its name where the address names no other prefecture before it; nullptr: none.
const Region* regionOfAddress(const std::string& address);

// docs/lanes/region-layers.md: what a region's data holds, item by item, for the person (stage 1's 地域のデータ row)
// and the AI (site_region): the list of the items every region is read for (docs/research/regional_layers_nationwide.md
// §4 の 1), each with the layer it came from, or 未確認 and what is missing in plain words.
struct RegionItem {
  std::string key, label;
  std::string state;  // データあり / 出典だけ / 無し（確かめ済み） / 未確認
  std::string from;   // the layer's name (世田谷区, 東京都, 東京消防庁 ...)
  std::string text;   // the source, or what is missing
};
std::vector<RegionItem> regionItems(const Region& region);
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
