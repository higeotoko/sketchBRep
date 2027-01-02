// Lane forms1 (docs/lanes/forms1.md): the 確認申請書 and the 建築計画概要書 as sheets, and the values of the Word forms.
#include "sbr/doc/PermitApplication.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <regex>
#include <set>
#include <tuple>

#include <nlohmann/json.hpp>

#include "sbr/ConstructionQuantity.h"
#include "sbr/doc/AttachmentExemption.h"  // lane formcheck1
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/DistrictPlan.h"  // lane auditfix2
#include "sbr/doc/Document.h"
#include "sbr/doc/EnvelopeInputs.h"  // lane formcheck1: envelopeRoute
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Mep.h"  // lane auditfix2
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SepticTank.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SiteDrainage.h"  // lane auditfix2
#include "sbr/doc/SubmissionSet.h"
#include "sbr/doc/Zoning.h"

namespace sbr::doc {

const char* const kPermitSummaryThirdFace = "建築計画概要書（第三面）";
const char* const kPermitFormSource =
    "様式：建築基準法施行規則 別記第二号様式・第三号様式（e-Gov 法令検索の API の様式の図、令和8年11月1日施行の版。"
    "令和8年11月24日施行の版は e-Gov に様式の図が無い）";

namespace {

// QString::simplified as the Word route read the outline: the ends trimmed, every run of spaces (the ideographic one too)
// one space, and the control characters out.
std::string simplified(const std::string& in) {
  std::string out;
  bool space = false;
  for (std::size_t i = 0; i < in.size();) {
    const unsigned char c = static_cast<unsigned char>(in[i]);
    std::size_t n = 1;
    bool isSpace = c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
    if (in.compare(i, 3, "\xE3\x80\x80") == 0) isSpace = true, n = 3;              // U+3000
    else if (in.compare(i, 2, "\xC2\xA0") == 0) isSpace = true, n = 2;             // U+00A0
    else if (in.compare(i, 2, "\xC2\x85") == 0) isSpace = true, n = 2;             // U+0085
    if (isSpace) {
      space = true;
      i += n;
      continue;
    }
    if (c < 0x20) {
      ++i;
      continue;
    }
    if (space && !out.empty()) out += ' ';
    space = false;
    out += in[i++];
  }
  return out;
}

std::string metres(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, "%.3f m", mm / 1000.0);
  return b;
}

// 「2027年6月1日」 of an ISO date (YYYY-MM-DD), else empty.
std::string japaneseDate(const std::string& iso) {
  static const std::regex format(R"(^([0-9]{4})-([0-9]{2})-([0-9]{2})$)");
  std::smatch m;
  if (!std::regex_match(iso, m, format)) return {};
  const int y = std::stoi(m[1]), mo = std::stoi(m[2]), d = std::stoi(m[3]);
  static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (y < 1 || mo < 1 || mo > 12 || d < 1) return {};
  const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
  if (d > days[mo - 1] + (mo == 2 && leap ? 1 : 0)) return {};
  return std::to_string(y) + "年" + std::to_string(mo) + "月" + std::to_string(d) + "日";
}

std::string number0(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", v);
  return b;
}

// Lane forms2: 第四面 7 (法第61条) as the fire inputs read: outside a 防火地域・準防火地域 適用を受けない; inside, the building's
// construction chosen for 令第136条の2 (set_fire_envelope's building: 第一号イ 耐火建築物, 第二号イ 準耐火建築物, 各号ロ by the 号
// 延焼防止建築物・準延焼防止建築物・その他 — 様式の注意 4⑧), else a building of 第三号・第四号 その他. The code of
// form_building_article61 and why; "" when the inputs do not say (no 防火地域 given, or a 第一号・第二号 building with no
// construction chosen).
std::pair<std::string, std::string> article61Proposal(const Document& document, const std::string& zone) {
  if (zone.empty()) return {};
  if (zone != "fire" && zone != "quasi_fire")
    return {"not_applicable", "計画概要の防火地域「" + projectOutlineText("fire_zone", zone) + "」（防火地域・準防火地域の外）"};
  const std::string where = zone == "fire" ? "防火地域" : "準防火地域";
  const FireDistrictClause clause = fireDistrictClause(document);
  const char* numbers[] = {"", "一", "二", "三", "四"};
  const std::string item = clause.clause >= 1 && clause.clause <= 4 ? "令第136条の2第" + std::string(numbers[clause.clause]) + "号" : std::string();
  const FireEnvelope envelope = fireEnvelopeOf(document);
  if (const FireSpecOption* o = fireSpecOption(envelope.building); o && o->part == "building") {
    const std::string chosen = where + "・建築物の防火上の構造（" + o->basis + "）";
    if (o->level == "fr") return {"fireproof", chosen};
    if (o->level == "qfr") return {"quasi_fireproof", chosen};
    if (o->level == "time") {
      if (clause.clause == 1) return {"fire_prevention", chosen + "・" + item + "ロ"};
      if (clause.clause == 2) return {"quasi_fire_prevention", chosen + "・" + item + "ロ"};
      if (clause.clause == 3 || clause.clause == 4) return {"other", chosen + "・" + item + "ロ"};
      return {};
    }
  }
  if (clause.clause == 3 || clause.clause == 4) return {"other", where + "・" + item + "（" + clause.scale + "）"};
  return {};
}

// Lane auditfix2 (審査の目 B-1): 第三面 5 欄 「その他の区域、地域、地区又は街区」: the 地区計画 (as the 計画概要 writes it: districtOtherZones)
// and the 高度地区 of the heights' conditions, after what the person gave (not twice). They were on the 計画概要 only.
std::string withDistricts(const Document& document, std::string zones) {
  zones = districtOtherZones(document, zones);
  const std::string code = siteHeightConditions(document).district;
  if (code.empty() || code == "none" || zones.find("高度地区") != std::string::npos) return zones;
  std::string name = code;
  for (const auto& [key, label] : heightDistrictChoices())
    if (key == code) name = label;
  if (const auto space = name.find(' '); space != std::string::npos) name = name.substr(space + 1);  // 「横浜市 第1種高度地区」
  if (name.find("高度地区") == std::string::npos) name = "高度地区（" + name + "）";
  return zones.empty() ? name : zones + "、" + name;
}

// Lane auditfix2 (審査の目 B-2): 第四面 10 欄: the 建築設備 (法第2条第3号: 電気、ガス、給水、排水、換気、暖房、冷房 … 汚物処理) the
// sheets of the set draw or list: from the outline's words (給水・給湯・排水・ガス), the fixtures and devices placed, the drains
// and the 機器表. A gas given as none (「なし（オール電化）」) is none.
std::string buildingServices(const Document& document) {
  const auto outline = projectOutline(document);
  const auto given = [&](const char* key) {
    const auto it = outline.find(key);
    if (it == outline.end()) return false;
    const std::string w = simplified(it->second);
    for (const char* none : {"なし", "無し", "無", "該当なし", "引込みなし", "―", "-"})
      if (w.rfind(none, 0) == 0) return false;
    return !w.empty();
  };
  std::set<std::string> devices, equipment, materials;
  for (const auto& d : Modeler::devicesIn(document)) devices.insert(d.kind);
  for (const auto& e : Modeler::equipmentOf(document)) equipment.insert(e.kind);
  const PlumbingData mep = plumbingOf(document);
  for (const auto& m : mep.materials) materials.insert(m.system);
  const bool fixtures = !fixturePlumbing(document).empty();
  const auto any = [&](std::initializer_list<const char*> kinds) {
    return std::any_of(kinds.begin(), kinds.end(), [&](const char* k) { return devices.count(k) > 0; });
  };
  const bool heat = equipment.count("heating_cooling") > 0;
  // Lane review10: a gas cooker placed is a gas installation too (例題N's こんろ, 都市ガス: the 10 欄 had no ガス設備).
  const auto placed = Modeler::devicesIn(document);
  const bool gasCooker = std::any_of(placed.begin(), placed.end(), [](const auto& d) {
    return d.kind == "cooking_appliance" && (d.fuel == "city_gas" || d.fuel == "lpg");
  });
  const std::pair<bool, const char*> all[] = {
      {any({"service_point", "power_meter", "distribution_board", "smoke_detector", "heat_detector"}) || !mep.electrical.empty() ||
           equipment.count("lighting"),
       "電気設備"},
      {given("supply_gas") || any({"gas_meter", "gas_cock"}) || gasCooker || materials.count("gas"), "ガス設備"},
      {given("supply_water") || fixtures || any({"water_meter", "stop_valve"}), "給水設備"},
      {given("supply_hot_water") || any({"water_heater"}) || equipment.count("hot_water"), "給湯設備"},
      {given("supply_drainage") || fixtures || !drainBasins(document).empty(), "排水設備"},
      {any({"exhaust_fan", "supply_vent", "range_hood"}) || equipment.count("ventilation"), "換気設備"},
      {heat, "暖房設備・冷房設備"},
      {!siteDrainageOf(document).septicTanks.empty(), "汚物処理設備（浄化槽）"},
  };
  std::string out;
  for (const auto& [on, word] : all)
    if (on) out += (out.empty() ? "" : "、") + std::string(word);
  return out;
}

// Lane formcheck1: two areas as they are written, added (「49.27 ㎡」 and 「12.00」).
std::string addedAreas(const std::string& own, const std::string& other) {
  char b[48];
  std::snprintf(b, sizeof b, "%.2f ㎡", std::strtod(own.c_str(), nullptr) + std::strtod(other.c_str(), nullptr));
  return std::string(b);
}

// Lane formcheck1: a person's item written 「なし」 (a 建築士 in no 事務所, no 建設業の許可, no program).
bool saidNone(const std::string& s) { return s == "なし" || s == "無し" || s == "無" || s == "―" || s == "-"; }
bool saidUndecided(const std::string& s) { return s.rfind("未定", 0) == 0; }

// Lane formcheck1: 第三面 13 ハ: 「（　）造　一部（　）造」 of the outline's words (「木造」「木造一部鉄骨造」「木造、一部鉄筋コンクリート造」
// 「木造（一部鉄骨造）」), each without its 造; none when the words are something else.
std::optional<std::pair<std::string, std::string>> structureSlots(const std::string& words) {
  static const std::string kind = "(木|鉄骨|軽量鉄骨|鉄筋コンクリート|鉄骨鉄筋コンクリート|組積|補強コンクリートブロック)造";
  static const std::regex form("^" + kind + "(?:(?:、|・|（|\\(| )*一部 ?" + kind + "(?:）|\\))?)?$");
  std::smatch m;
  if (!std::regex_match(words, m, form)) return std::nullopt;
  return std::make_pair(std::string(m[1]), std::string(m[2]));
}

// Lane formcheck1: 第三面 7 ハ: 法第52条第1項及び第2項の規定による容積率 (the smaller of the 指定 and the 前面道路's: lane persona4).
// Lane auditfix1 (審査 A-14; 法第52条第1項・第2項): without the 指定 the item is not known: empty, the road's limit in `aside`.
struct FarLimit {
  std::string percent, aside;
};
FarLimit farLimit(const Document& document, const std::string& designatedFar) {
  FarLimit out{designatedFar, {}};
  // Lane wronganswer1: in two 用途地域: each part's own (第1項・第2項), as the columns of the form; their sum by the areas is ヘ.
  if (const StraddledZones zones = straddledZones(document); zones.two) {
    if (!zones.open.empty()) return {{}, zones.open};
    return {ratioLimitText(zones.far[0]) + " %／" + ratioLimitText(zones.far[1]), zones.farText};
  }
  const RoadFloorAreaRatio road = roadFloorAreaRatio(document);
  // Lane lawsafe1: 第2項's limit not worked out: the item (第1項及び第2項) is not known, the 指定 is not written as it.
  if ((!road.known || road.lengthOpen) && !designatedFar.empty())
    return {{}, "指定容積率は " + designatedFar + " %。前面道路による限度（法第52条第2項）が定まらない：" + road.note};
  if (road.applies) {
    double designated = 0;
    try {
      designated = designatedFar.empty() ? 0 : std::stod(designatedFar);
    } catch (...) {
    }
    if (designated > 0 && road.percent < designated) out.percent = ratioLimitText(road.percent);  // lane lawaudit1: 法第52条第2項 has no rounding
    if (designated <= 0)
      out = {{}, "指定容積率が未入力。前面道路の幅員による限度は " + ratioLimitText(road.percent) + " %、法第52条第2項"};
  }
  return out;
}

}  // namespace

std::string permitOtherZones(const Document& document) {
  const auto given = projectOutline(document);
  const auto get = [&](const char* key) {
    const auto it = given.find(key);
    return it == given.end() ? std::string() : projectOutlineText(key, it->second);
  };
  std::string zones = get("other_zones");
  const auto is22 = [&](const char* key) { return given.count(key) && given.at(key) == "article22"; };
  if (is22("fire_zone") || is22("fire_zone2")) {
    static const std::regex article("(第)?( |　)*(2|２)(2|２)( |　)*条");
    if (!std::regex_search(zones, article)) zones = zones.empty() ? std::string("法第22条区域") : zones + "、法第22条区域";
  }
  return withDistricts(document, zones);
}

std::string permitDesignDocumentsProposal(const std::vector<std::string>& sheetNames, const std::string& purpose) {
  bool design = false, structure = false, equipment = false;
  const auto has = [](const std::string& name, std::initializer_list<const char*> words) {
    return std::any_of(words.begin(), words.end(), [&](const char* w) { return name.find(w) != std::string::npos; });
  };
  for (const std::string& name : sheetNames) {
    if (has(name, {"確認申請書", "建築計画概要書", "図面リスト", "表紙"})) continue;
    if (has(name, {"伏図", "軸組", "基礎", "構造", "壁量", "耐力壁", "N値", "金物", "柱", "梁", "杭", "地盤"})) structure = true;
    else if (has(name, {"設備", "給排水", "給水", "排水", "配管", "電気", "ガス"})) equipment = true;
    else design = true;
  }
  std::string kinds;
  for (const auto& [on, word] : {std::pair<bool, const char*>{design, "意匠図"}, {structure, "構造図"}, {equipment, "設備図"}})
    if (on) kinds += (kinds.empty() ? "" : "・") + std::string(word);
  return drawingListTitle(purpose == "submit" || purpose == "keep" ? purpose : std::string()) + "に掲げる図書" +
         (kinds.empty() ? std::string() : "（" + kinds + "）");
}

PermitFormTransfer permitFormTransfer(const Document& document, bool applyArea, const std::vector<std::string>& sheetNames,
                                      const std::string& purpose) {
  PermitFormTransfer result;
  const auto outline = projectOutline(document);
  const std::string outlineSource = "計画概要";
  const auto get = [&](const std::string& key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : simplified(it->second);
  };
  const auto row = [&](const std::string& label, const std::string& value, const std::string& source, const std::string& state,
                       bool only = false) { result.rows.push_back({label, value, source, state, only}); };
  // Lane forms2: a 案 (the sheets write it with 「（案）」; the Word forms do not) and its row for the person.
  const auto proposal = [&](const std::string& valueKey, const std::string& value, const std::string& label, const std::string& outlineKey,
                            const std::string& outlineValue, const std::string& basis, const std::string& shown, bool only = false) {
    result.proposals.push_back({valueKey, value, label, outlineKey, outlineValue, basis});
    row(label, shown, basis, "案（未確認）", only);
    result.rows.back().outlineKey = outlineKey;
    result.rows.back().outlineValue = outlineValue;
  };
  const auto field = [&](const std::string& key, const std::string& label, const std::string& value, const std::string& source,
                         bool optional = false) {
    if (!value.empty()) result.values[key] = value;
    row(label, value, source, value.empty() ? (optional ? "該当時に記入" : "要記入") : "転記");
  };
  const auto choice = [&](const char* key, const std::string& prefix, const std::string& label, bool only = false) {
    const auto value = get(key);
    if (!value.empty()) result.values["check_" + prefix + value] = "1";
    row(label, value.empty() ? std::string() : projectOutlineText(key, value), outlineSource, value.empty() ? "要選択" : "転記", only);
    return value;
  };
  // Areas as every paper of the set writes them (permitArea: the project's rule, 小数第3位以下を切り捨て by default).
  const auto squareMetres = [&](double mm2) { return permitArea(document, mm2, false) + " ㎡"; };

  field("client", "建築主氏名", get("client"), outlineSource);
  field("client_kana", "建築主のフリガナ", get("form_client_kana"), outlineSource);
  field("client_postcode", "建築主の郵便番号", get("form_client_postcode"), outlineSource);
  field("client_address", "建築主の住所", get("form_client_address"), outlineSource);
  const auto clientPhone = get("form_client_phone");
  if (!clientPhone.empty()) result.values["client_phone"] = clientPhone;
  row("建築主の電話番号", clientPhone, outlineSource, clientPhone.empty() ? "要記入" : "転記", true);
  for (const auto& [role, label] : {std::pair<const char*, const char*>{"agent", "代理者"}, {"designer", "代表設計者"},
                                    {"supervisor", "代表工事監理者"}, {"contractor", "代表工事施工者"}}) {
    const std::string prefix = std::string("form_") + role + "_";
    const auto memo = get(role);
    auto name = get(prefix + "name");
    // Lane formcheck1 (様式の注意 3⑦): a 工事監理者・工事施工者 not decided yet is told before the work begins: 「未定」 is written.
    const bool mayWait = std::string(role) == "supervisor" || std::string(role) == "contractor";
    if (name.empty() && mayWait && saidUndecided(memo)) name = "未定";
    if (!name.empty()) result.values[std::string(role) + "_name"] = name;
    if (mayWait && saidUndecided(name)) {
      row(label, name, outlineSource, "転記");
      continue;
    }
    row(label, name.empty() ? memo : name, outlineSource,
        !name.empty() ? "転記" : (!memo.empty() ? "従来のメモ・氏名欄を入力" : "該当時に記入"));
    if (name.empty()) continue;
    for (const auto& contact : projectOutlineFields()) {
      if (contact.key.compare(0, prefix.size(), prefix) != 0 || contact.key == prefix + "name") continue;
      const auto raw = get(contact.key);
      field(contact.key.substr(5), std::string(label) + "・" + contact.label, projectOutlineText(contact.key, raw), outlineSource, true);
    }
  }
  const auto projectName = get("project_name");
  if (!projectName.empty()) result.values["project_name"] = projectName;
  row("建築物の名称・工事名", projectName, outlineSource, projectName.empty() ? "該当時に記入" : "転記", true);
  choice("structural_review", "struct_", "構造計算適合性判定", true);
  choice("energy_plan", "energy_", "省エネ適判の計画提出", true);
  field("address", "地名地番", get("address"), outlineSource);
  field("residence", "住居表示", get("residence"), outlineSource, true);
  const auto city = choice("city_planning", "city_", "都市計画区域");
  if (city == "urbanization" || city == "control" || city == "non_divided") result.values["check_city_inside"] = "1";
  const auto fire = choice("fire_zone", "fire_", "防火地域");
  if (fire == "article22") result.values["check_fire_none"] = "1";
  if (const std::string other = get("fire_zone2"); !other.empty() && other != "same" && other != fire) {  // lane twozones1: in two, both are marked
    result.values["check_fire_" + (other == "article22" ? std::string("none") : other)] = "1";
    row("防火地域（もう一つ）", projectOutlineText("fire_zone2", other), outlineSource, "転記");
  }
  field("other_zones", "その他の区域", permitOtherZones(document), outlineSource, true);
  const auto& boundary = document.settings().siteBoundary;
  std::string width, frontage, siteArea, zone;
  double measuredSiteMm2 = 0.0;
  if (boundary) {
    if (const auto geometry = document.siteBoundaryGeometry(boundary->outline)) {
      measuredSiteMm2 = geometry->areaMm2;
      siteArea = squareMetres(measuredSiteMm2);
      // Lane formcheck1 (様式の注意 4⑤): the widest of the roads touching the site by 2 m or more, not the first given.
      if (const SiteRoad* road = widestSiteRoad(document); road && document.siteRoadsOnOutline(*geometry)) {
        if (road->widthMm > 0) width = metres(road->widthMm);
        if (road->frontageMm > 0) frontage = metres(road->frontageMm);
      }
    }
  }
  const std::string reading = roadFloorAreaRatio(document).otherReading;  // lane codereview3
  field("road_width", "道路幅員", width, "敷地・道路の登録値" + (reading.empty() ? std::string() : "。" + reading));
  field("frontage", "接道長さ", frontage, "敷地・道路の登録値");
  // The registered zone is a candidate (the height conditions', else the outline's: lane persona4 F-07). A zoning split
  // requires area allocation by hand.
  std::string zoneKey = siteHeightConditions(document).zone;
  if (zoneKey.empty()) zoneKey = get("use_district");
  for (const auto& [key, label] : heightZoneChoices())
    if (key == zoneKey && !key.empty()) zone = label;
  if (const StraddledZones zones = straddledZones(document); zones.two && !zone.empty())  // lane wronganswer1
    for (const auto& [key, label] : heightZoneChoices())
      if (key == zones.zone[1] && !key.empty())
        zone += (zones.open.empty() ? "（" + squareMetres(zones.areaM2[0] * 1e6) + "）" : std::string()) + "／" + label +
                (zones.open.empty() ? "（" + squareMetres(zones.areaM2[1] * 1e6) + "）" : std::string());
  field("main_use", "主要用途", get("main_use"), outlineSource);
  field("use_code", "主要用途の区分", get("use_code"), outlineSource);
  // Lane auditfix2 (審査の目 A-9): a 改築・移転 of the whole building (work_extent) is written as a new one: the 申請部分 is the
  // building. Any other work: what does not depend on the 申請部分 (the site, the 用途地域, the storeys, the heights) is written,
  // and the areas' totals; the 申請部分 stays 未入力 (the model does not say which part it is).
  const std::string workKind = choice("work_kind", "work_", "工事種別");
  const bool wholeWork = (workKind == "rebuild" || workKind == "relocation") && get("work_extent") == "whole";
  result.newBuilding = workKind == "new" || wholeWork;
  const auto area = areaTable(document);
  const bool knownFloor = applicationFloorAreaKnown(area);
  const auto candidate = [&](const std::string& key, const std::string& label, const std::string& value, const std::string& source,
                             bool anyWork = false) {
    const bool use = applyArea && (result.newBuilding || (anyWork && !workKind.empty())) && !value.empty();
    if (use) result.values[key] = value;
    row(label, value, source, use ? "転記" : value.empty() ? "要記入" : "候補");
  };
  candidate("site_area", "敷地面積", siteArea, "敷地境界", true);
  candidate("zone", "用途地域", zone, "高さの制限の設定", true);
  candidate("building_area", "建築面積", area.buildingKnown && area.buildingArea > 0 ? squareMetres(area.buildingArea) : std::string(),
            "面積の根拠図");
  // Lane persona5 の申し送り: the 延べ面積 as the papers write it (the storeys as written, added: permitTotalFloorArea), not
  // the unrounded total cut once (例題H: 122.13 m², not 122.14).
  const auto totalWritten = [&] {
    char b[48];
    std::snprintf(b, sizeof b, "%.2f ㎡", permitTotalFloorArea(document, area));
    return std::string(b);
  };
  candidate("floor_area", "延べ面積", knownFloor ? totalWritten() : std::string(), "面積の根拠図");
  if (applyArea && !result.newBuilding && !workKind.empty()) {
    if (area.buildingKnown && area.buildingArea > 0) result.values["building_area_total"] = squareMetres(area.buildingArea);
    if (knownFloor) result.values["floor_area_total"] = totalWritten();
  }
  const auto structure = get("structure");
  // Each slot ends in a printed 造: 「（木）造　一部（鉄骨）造」 (lane formcheck1: the second one too).
  const auto structures = structureSlots(structure);
  const bool singleStructure = structures.has_value();
  const std::string structureWord = structures ? structures->first : std::string();
  if (structures) {
    result.values["structure"] = structureWord;
    if (!structures->second.empty()) result.values["structure_part"] = structures->second;
  } else if (!structure.empty()) {
    result.values["structure_words"] = structure;
  }
  row("構造", structure, outlineSource, singleStructure ? "転記" : structure.empty() ? "要記入" : "様式の構造欄に記入");
  field("permissions", "許可・認定等", get("permissions"), outlineSource, true);
  for (const auto& [key, label] : {std::pair<const char*, const char*>{"start_date", "着手予定"}, {"finish_date", "完了予定"}}) {
    const auto raw = get(key);
    const auto date = japaneseDate(raw);
    if (!date.empty()) field(std::string("date_") + key, label, date, outlineSource);
    else row(label, raw, outlineSource, raw.empty() ? "要記入" : "様式の日付欄に記入");
  }
  field("other_matters", "その他必要な事項", get("other_matters"), outlineSource, true);
  const auto integer = [&](const char* key, int minimum) {
    static const std::regex format("^[0-9]{1,4}$");
    const auto value = get(key);
    return std::regex_match(value, format) && std::stoi(value) >= minimum ? std::to_string(std::stoi(value)) : std::string();
  };
  const auto height = [&](const char* key) {
    static const std::regex format(R"(^[0-9]{1,4}(\.[0-9]{1,3})?$)");
    const auto value = get(key);
    return std::regex_match(value, format) && std::stod(value) > 0.0 ? value : std::string();
  };
  const std::string checked = "確認済みの建築物情報";
  const auto verified = [&](const char* formKey, const std::string& label, const std::string& value) {
    const auto entered = get(std::string("form_") + formKey);
    if (value.empty() && !entered.empty()) row(label, entered, checked, "入力値を確認");
    else candidate(formKey, label, value, checked, true);
  };
  const auto buildingHeight = height("form_building_height");
  auto eaves = height("form_building_eaves");
  if (!buildingHeight.empty() && std::stod(eaves.empty() ? "0" : eaves) > std::stod(buildingHeight)) eaves.clear();
  const auto otherBuildings = integer("form_building_other", 0);
  auto above = integer("form_building_above", 1);
  auto below = integer("form_building_below", 0);
  const bool buildingDetail = result.newBuilding && knownFloor && area.legalTotal > 10'000'000.0;
  const bool anyWorkDetail = !workKind.empty() && knownFloor && area.legalTotal > 10'000'000.0;
  candidate("building_count", "申請に係る建築物の数", buildingDetail ? std::string("1") : std::string(), wholeWork ? "単一棟の全部の工事・延べ面積が10㎡超" : "単一棟の新築・延べ面積が10㎡超");
  verified("building_other", "同一敷地の他の建築物の数（10㎡超）", otherBuildings);
  // Lane blankwalk2 (S38): the storeys the model has as 案 where the person has given none; the floor areas per storey (第四面 12,
  // 第五面), the model's own, were left out for want of the count alone.
  {
    const int all = static_cast<int>(buildingStoreys(document).size()), over = static_cast<int>(storeysAboveGround(document).size());
    const auto storeys = [&](const char* key, const char* outlineKey, const char* label, std::string& given, int count) {
      if (!given.empty() || !get(outlineKey).empty() || workKind.empty() || over < 1) return verified(key, label, given);
      given = std::to_string(count);
      proposal(key, given, label, outlineKey, given, "モデル（床のある階）", given);
    };
    storeys("building_above", "form_building_above", "地上階数", above, over);
    storeys("building_below", "form_building_below", "地下階数", below, all - over);
  }
  // Lane forms2: the heights the model gives (as the elevations measure them: shadowMeasure, from the 地盤面; the 軒 at the
  // 軒桁's top, else where the roof bears on the wall) as 案 where the person has given none.
  const ShadowMeasure measure = shadowMeasure(document);
  const auto figure = [](double mm) {
    char b[32];
    std::snprintf(b, sizeof b, "%.3f", mm / 1000.0);
    return std::string(b);
  };
  if (const std::string differs = confirmedBuildingDiffers(document); !differs.empty())  // lane codereview3
    row("確認した高さ・階数とモデルの違い", differs, checked, "要確認", true);
  std::string proposedHeight;
  if (buildingHeight.empty() && get("form_building_height").empty() && !workKind.empty() && measure.heightMm && *measure.heightMm > 0) {
    proposedHeight = figure(*measure.heightMm);
    proposal("building_height", proposedHeight + " m", "最高の高さ", "form_building_height", proposedHeight,
             "モデル（" + measure.groundName + "から最も高い部分まで）", proposedHeight + " m");
  } else {
    verified("building_height", "最高の高さ", buildingHeight.empty() ? std::string() : buildingHeight + " m");
  }

  if (applyArea && anyWorkDetail) {
    if (!eaves.empty()) result.values["building_eaves"] = eaves + " m";
    result.values["detail_main_use"] = get("main_use");
    result.values["detail_use_code"] = get("use_code");
    result.values["check_detail_work_" + workKind] = "1";
    if (singleStructure) result.values["detail_structure"] = structureWord;
    if (structures && !structures->second.empty()) result.values["detail_structure_part"] = structures->second;
  }
  const auto ratioSource = get("form_building_ratio_source");
  const auto ratioArea = [&](const char* key) {
    const auto entered = get(key);
    static const std::regex decimal(R"(^[0-9]{1,9}(\.[0-9]{1,4})?$)");
    return std::regex_match(entered, decimal) ? std::stod(entered) * 1e6 : -1.0;
  };
  const auto entered2 = [](double mm2) {  // a confirmed area as entered (the person's figure, written to 2 decimals)
    char b[48];
    std::snprintf(b, sizeof b, "%.2f ㎡", mm2 / 1e6);
    return std::string(b);
  };
  const double confirmedSite = ratioArea("form_building_ratio_site");
  const bool sameSite = confirmedSite > 0 && measuredSiteMm2 > 0 && entered2(confirmedSite) == squareMetres(measuredSiteMm2);
  const auto addRatio = [&](const char* key, const std::string& label, const std::string& areaKey, const std::string& percentKey,
                            double gross) {
    const double numerator = ratioArea(key);
    std::string state;
    if (ratioSource.empty()) state = "確認資料を入力";
    else if (!sameSite) state = "算定用敷地面積とモデルを照合";
    else if (otherBuildings != "0") state = "同一敷地の既存棟・別棟を確認";
    else if (numerator < 0.0 || gross <= 0.0 || numerator > gross + 5'000.0) state = "算定面積とモデルを照合";
    if (!state.empty()) {
      row(label, get(key), ratioSource, state);
      return;
    }
    // Lane persona5 (区切りの点検 C-4): the papers' rule (permitRatioPercent: 小数第3位を切り上げ) on the confirmed areas as entered.
    const auto percentage = permitRatioText(std::ceil(numerator / confirmedSite * 100.0 * 100.0 - 1e-6) / 100.0);
    const bool transfer = applyArea && result.newBuilding;
    if (transfer) {
      result.values[areaKey] = entered2(numerator);
      result.values[percentKey] = percentage;
    }
    row(label, entered2(numerator) + " ÷ " + entered2(confirmedSite) + " ＝ " + percentage, ratioSource, transfer ? "転記" : "候補");
  };
  addRatio("form_building_ratio_coverage", "建蔽率", "coverage_area", "coverage_percent", area.buildingKnown ? area.buildingArea : 0.0);
  addRatio("form_building_ratio_floor", "容積率", "ratio_floor_area", "floor_percent", knownFloor ? area.legalTotal : 0.0);

  // The fourth face has six rows. Require a complete correspondence to the entered legal storey count; levels such as
  // GL/RF or split levels cannot silently take a numbered storey's place.
  std::map<int, double> floors;
  const int aboveCount = above.empty() ? 0 : std::stoi(above), belowCount = below.empty() ? 0 : std::stoi(below);
  bool validFloors = buildingDetail && !above.empty() && !below.empty() && aboveCount + belowCount <= 6;
  // docs/295: a frame's prefix ("木造架構 1 2FL") is allowed.
  static const std::regex levelName("^(?:.*\\s)?([Bb])?([1-6])(?:FL|fl|Fl|fL|F|f|階)?$");
  const auto trimmed = [](std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
    return s;
  };
  double floorSum = 0.0;
  for (const auto& floor : area.rows) {
    if (!floor.legalKnown || floor.legalFloor <= 0.0) continue;
    std::smatch match;
    const std::string name = trimmed(floor.level);
    const bool matched = std::regex_match(name, match, levelName);
    const int number = matched ? std::stoi(match[2]) : 0;
    const bool basement = matched && match[1].matched;
    const int index = basement ? -number : number;
    if (!matched || floor.unreadableWalls || number > (basement ? belowCount : aboveCount) || floors.count(index)) {
      validFloors = false;
      continue;
    }
    floors[index] = floor.legalFloor;
    floorSum += floor.legalFloor;
  }
  validFloors = validFloors && static_cast<int>(floors.size()) == aboveCount + belowCount && std::abs(floorSum - area.legalTotal) <= 1.0;
  if (!validFloors) {
    row("第四面の階別床面積", {}, "面積の根拠図", "階名・階数・面積を照合", true);
  } else {
    int i = 0;
    for (auto it = floors.rbegin(); it != floors.rend(); ++it, ++i) {
      const std::string number = it->first < 0 ? "B" + std::to_string(-it->first) : std::to_string(it->first);
      const std::string key = "detail_floor_" + std::to_string(i);
      const auto value = squareMetres(it->second);
      if (applyArea) {
        result.values[key] = value;
        result.values[key + "_number"] = number;
      }
      row("第四面・" + number + "階の床面積", value, "面積の根拠図", applyArea ? "転記" : "候補", true);
    }
    if (applyArea) result.values["detail_floor_total"] = totalWritten();  // lane persona5 の申し送り: the storeys' sum
    // docs/294: the fifth face per storey, lowest first: the storey, its height to the next level, the lowest ceiling of its
    // 居室, the use and floor area of a single-use building, the smallest column of its frame.
    const auto& levels = document.settings().levels;
    const auto rooms = roomSchedule(document);
    std::vector<std::pair<std::string, double>> columns;  // (tag, smaller side mm)
    if (const auto made = construction::takeOff(document)) {
      const auto report = nlohmann::json::parse(*made, nullptr, false);
      if (report.is_object() && report.contains("rows"))
        for (const auto& r : report.at("rows")) {
          const auto role = r.value("role", std::string());
          if (role != "column" && role != "through_column") continue;
          if (!r.contains("width_mm") || !r.at("width_mm").is_number() || !r.contains("depth_mm") || !r.at("depth_mm").is_number())
            continue;
          const double side = std::min(r.at("width_mm").get<double>(), r.at("depth_mm").get<double>());
          for (const auto& tag : r.value("tags", nlohmann::json::array()))
            columns.push_back({role == "through_column" ? std::string() : tag.get<std::string>(), side});
        }
    }
    const auto useCode = get("use_code"), mainUse = get("main_use");
    int number = 0;
    for (const auto& [index, storeyArea] : floors) {
      std::map<std::string, std::string> storey;
      const std::string floorText = index < 0 ? "地下" + std::to_string(-index) + "階" : std::to_string(index) + "階";
      storey["fifth_number"] = std::to_string(++number);
      storey["fifth_floor"] = floorText;
      const AreaRow* floorRow = nullptr;
      for (const auto& f : area.rows) {
        std::smatch m;
        const std::string name = trimmed(f.level);
        if (std::regex_match(name, m, levelName) && (m[1].matched ? -1 : 1) * std::stoi(m[2]) == index && f.legalKnown && f.legalFloor > 0)
          floorRow = &f;
      }
      std::vector<std::string> said{floorText};
      if (floorRow) {
        std::optional<double> z;
        for (const auto& l : levels)
          if (l.name == floorRow->level) z = l.elevation;
        if (z && floorRow->hasTop && floorRow->top > *z) {
          storey["fifth_storey_height"] = metres(floorRow->top - *z);
          said.push_back("階の高さ " + metres(floorRow->top - *z));
          // docs/315: ニ 横架材間の垂直距離: the longest of the columns standing in the storey (column_table).
          if (const auto clear = clearDistanceIn(document, *z - 1000.0, floorRow->top - 1.0)) {
            storey["fifth_clear"] = metres(*clear);
            said.push_back("横架材間の垂直距離 " + metres(*clear));
            // Lane review10: the smallest 小径 and the longest distance can be of two columns: the pair looked worse than any
            // column there is (105 mm at 3.903 m). Which column is which is said beside.
            if (const std::string pair = columnPairWords(document, *z - 1000.0, floorRow->top - 1.0); !pair.empty()) {
              storey["fifth_clear_note"] = pair;
              said.push_back(pair);
            }
          }
        }
        double ceiling = 0.0;
        bool missing = false;
        for (const auto& r : rooms.rows) {
          if (r.level != floorRow->level || r.daylightKind == "none") continue;
          if (r.ceilingHeight <= 0) missing = true;
          else if (ceiling <= 0 || r.ceilingHeight < ceiling) ceiling = r.ceilingHeight;
        }
        if (ceiling > 0 && !missing) {
          storey["fifth_ceiling"] = metres(ceiling);
          said.push_back("居室の天井高 " + metres(ceiling));
        }
        // docs/324: 7.用途別床面積: the storey's rooms given a use, summed per use (壁芯), and the rest of the storey's floor
        // area to the outline's main use; one row (the main use) when no room has a use.
        std::vector<std::tuple<std::string, std::string, double>> uses;  // code, name, mm2
        double given = 0.0;
        for (const auto& r : rooms.rows) {
          if (r.level != floorRow->level || !r.counted || r.useCode.empty()) continue;
          auto found = std::find_if(uses.begin(), uses.end(), [&](const auto& u) { return std::get<0>(u) == r.useCode && std::get<1>(u) == r.useName; });
          if (found == uses.end()) uses.push_back({r.useCode, r.useName, r.centreArea});
          else std::get<2>(*found) += r.centreArea;
          given += r.centreArea;
        }
        const double rest = storeyArea - given;
        if (!useCode.empty() && !mainUse.empty() && rest > 0.5e6) uses.insert(uses.begin(), {useCode, mainUse, rest});
        // Lane codereview3: the rest of the storey, with no main use to write it as, was left out without a word.
        if (rest > 0.5e6 && !uses.empty() && (useCode.empty() || mainUse.empty())) {
          storey["fifth_use_rest"] = squareMetres(rest);
          said.push_back("残りの " + squareMetres(rest) + " の用途が未入力（計画概要の主要用途と、その区分）");
        }
        if (rest < -0.5e6) said.push_back("用途を入れた室の面積が階の床面積を超えています（用途別床面積は要確認）");
        else if (uses.size() > 6) said.push_back("用途が7つ以上あります（様式の6行に入りきりません）");
        else
          for (std::size_t k = 0; k < uses.size(); ++k) {
            const std::string suffix = k == 0 ? std::string() : "_" + std::to_string(k);
            const auto& [code, name, mm2] = uses[k];
            storey["fifth_use_code" + suffix] = code;
            storey["fifth_use_name" + suffix] = name;
            storey["fifth_use_area" + suffix] = squareMetres(mm2);
            said.push_back(name + " " + squareMetres(mm2));
          }
      }
      double column = 0.0;
      const std::string frameTag = index > 0 ? std::to_string(index) + "階軸組" : std::string("-");
      for (const auto& [tag, side] : columns)
        if ((tag.empty() || tag == frameTag) && (column <= 0 || side < column)) column = side;
      if (column > 0) {
        storey["fifth_column"] = number0(column) + " mm";
        said.push_back("柱の小径 " + number0(column) + " mm");
      }
      if (applyArea) result.storeys.push_back(storey);
      std::string joined;
      for (const auto& s : said) joined += (joined.empty() ? "" : "、") + s;
      row("第五面・" + floorText, joined, "モデル・木造架構", applyArea ? "転記" : "候補", true);
    }
  }
  const auto eavesInput = get("form_building_eaves");
  const std::string heightCap = !buildingHeight.empty() ? buildingHeight : proposedHeight;
  if (eaves.empty() && eavesInput.empty() && anyWorkDetail && measure.eaveMm && *measure.eaveMm > 0 &&
      (heightCap.empty() || *measure.eaveMm <= std::stod(heightCap) * 1000.0 + 0.5)) {
    const std::string e = figure(*measure.eaveMm);
    proposal("building_eaves", e + " m", "最高の軒の高さ", "form_building_eaves", e,
             std::string("モデル（") + measure.groundName + "から" + (eaveBeamTopZ(document) ? "軒桁の上端" : "屋根を支える壁の上端") + "まで）" +
                 (measure.highWallMm ? "。要確認：片流れの高い側の壁の上端は " + figure(*measure.highWallMm) + " m" : std::string()),
             e + " m", true);
  } else {
    row("最高の軒の高さ", eaves.empty() ? eavesInput : eaves + " m", checked,
        eaves.empty() ? (eavesInput.empty() ? "要記入" : "入力値を確認") : applyArea && anyWorkDetail ? "転記" : "候補", true);
  }
  // Lane forms2: 第二面 3ト・5ト (the 設計図書 of the 代表となる設計者・工事監理者): given, written; else, with the person named,
  // the drawing list as 案.
  for (const auto& [role, label] : {std::pair<const char*, const char*>{"designer", "代表設計者・作成又は確認した設計図書"},
                                    {"supervisor", "代表工事監理者・工事と照合する設計図書"}}) {
    const std::string key = std::string(role) + "_documents", outlineKey = "form_" + key;
    const auto given = get(outlineKey);
    if (!given.empty()) {
      result.values[key] = given;
      row(label, given, outlineSource, "転記");
    } else if (const auto who = get(std::string("form_") + role + "_name"); !who.empty() && !saidUndecided(who)) {
      const std::string text = permitDesignDocumentsProposal(sheetNames, purpose);
      proposal(key, text, label, outlineKey, text, sheetNames.empty() ? "図面一式の図面リスト" : "図面一式の図面リスト（図面の名前）", text);
    }
  }
  // Lane auditfix2 (審査の目 B-2): 第四面 16・17: the person's, else the 案 the drawings show: the lowest storey's floor over the GL
  // (as the 令第22条 row reads it) and 水洗 when the toilets' drains go to a public sewer or a septic tank.
  {
    const auto given = get("form_building_floor_height");
    double floor = 0;
    if (const auto h = lowestFloorHeight(document)) floor = *h;
    if (!given.empty()) {
      result.values["floor_height"] = given + " mm";
      row("居室の床の高さ", given + " mm", outlineSource, "転記", true);
    } else if (floor > 0) {
      proposal("floor_height", number0(floor) + " mm", "居室の床の高さ", "form_building_floor_height", number0(floor),
               "モデル（GL から最下階の床の上面まで）", number0(floor) + " mm", true);
    }
    const auto toilet = get("form_building_toilet");
    bool toilets = false;
    for (const auto& f : fixturePlumbing(document)) toilets = toilets || f.kind == "toilet";
    const std::string disposal = sewageDisposalOf(document);
    const SiteDrainage site = siteDrainageOf(document);
    if (!toilet.empty()) {
      result.values["toilet_kind"] = projectOutlineText("form_building_toilet", toilet);
      row("便所の種類", result.values["toilet_kind"], outlineSource, "転記", true);
    } else if (toilets && (disposal == "septic" || disposal == "public_sewer" || !site.sewers.empty())) {
      proposal("toilet_kind", "水洗", "便所の種類", "form_building_toilet", "flush",
               std::string("置いた便器と敷地の排水（") + (disposal == "septic" ? "浄化槽" : "公共下水道") + "）", "水洗", true);
    }
  }
  // Lane forms2: 第四面 7 (法第61条): the person's choice, else the 案 of the fire inputs.
  const auto article61 = get("form_building_article61");
  if (!article61.empty()) {
    result.values["check_article61_" + article61] = "1";
    row("法第61条の規定の適用", projectOutlineText("form_building_article61", article61), outlineSource, "転記", true);
  } else if (const auto [code, why] = article61Proposal(document, strictFireZone(document)); !code.empty()) {
    proposal("check_article61_" + code, "1", "法第61条の規定の適用", "form_building_article61", code, why,
             projectOutlineText("form_building_article61", code), true);
  } else {
    row("法第61条の規定の適用", {}, "防火の入力", "要選択", true);
  }
  // ---- Lane formcheck1 (docs/lanes/formcheck1.md): the items the form asks for that had no place to be given or written.
  // The person's word is written; a 案 only where the model or the inputs say it, with the article it is read by.
  const auto text = [&](const std::string& key, const char* outlineKey, const std::string& label, bool optional, bool only) {
    const auto value = get(outlineKey);
    if (!value.empty()) result.values[key] = value;
    row(label, value, outlineSource, value.empty() ? (optional ? "該当時に記入" : "要記入") : "転記", only);
    return value;
  };
  // A choice of the outline: given, its box; else the 案 (`code`, why) when there is one.
  const auto choose = [&](const char* outlineKey, const std::string& prefix, const std::string& label, const std::string& code,
                          const std::string& why, bool only) {
    const auto value = get(outlineKey);
    if (!value.empty()) {
      result.values["check_" + prefix + value] = "1";
      row(label, projectOutlineText(outlineKey, value), outlineSource, "転記", only);
    } else if (!code.empty()) {
      proposal("check_" + prefix + code, "1", label, outlineKey, code, why, projectOutlineText(outlineKey, code), only);
    } else {
      row(label, {}, outlineSource, "要選択", only);
    }
    return value;
  };
  // 第一面
  if (const auto to = get("form_application_to"); !to.empty()) result.values["application_to"] = to;
  if (const auto on = japaneseDate(get("form_application_date")); !on.empty()) result.values["date_application"] = on;
  // 第二面 3・4・5 の「その他の」 and the 意見を聴いた者: whatever is given (a name missing among them is then 未入力 on the sheet).
  for (const auto& [role, label] : {std::pair<const char*, const char*>{"designer", "その他の設計者"}, {"supervisor", "その他の工事監理者"},
                                    {"consulted", "意見を聴いた者"}})
    for (int n = std::string(role) == "consulted" ? 1 : 2; n <= 4; ++n) {
      const std::string prefix = std::string("form_") + role + (n == 1 ? std::string() : std::to_string(n)) + "_";
      for (const auto& f : projectOutlineFields()) {
        if (f.key.compare(0, prefix.size(), prefix) != 0) continue;
        if (const auto value = get(f.key); !value.empty())
          field(f.key.substr(5), std::string(label) + " " + std::to_string(n == 1 || std::string(role) == "consulted" ? n : n - 1) + "・" + f.label,
                projectOutlineText(f.key, value), outlineSource, true);
      }
    }
  // 第二面 7・8 の括弧 (様式の注意 3⑨・⑩), beside the box chosen.
  {
    const auto review = get("structural_review"), energy = get("energy_plan");
    const auto where = get("form_structural_review_to"), detail = get("form_energy_plan_detail");
    if (review == "submitted" || review == "not_yet") {
      if (!where.empty()) result.values["struct_" + review + "_to"] = where;
      row("構造計算適合性判定の申請先", where, outlineSource, where.empty() ? "要記入" : "転記", true);
    }
    if (!energy.empty()) {
      const std::string key = "energy_" + energy + "_detail", label = energy == "not_required" ? "省エネ適判の提出不要の理由" : "省エネ適判の提出先";
      if (!detail.empty()) {
        result.values[key] = detail;
        row(label, detail, outlineSource, "転記", true);
      } else if (energy == "not_required" && envelopeRoute(document) == "spec") {
        // 建築物のエネルギー消費性能の向上等に関する法律施行規則 第2条第1項第1号イ: 住宅 meeting the 仕様基準 (e-Gov, read 2026-12-24).
        const std::string reason = "建築物省エネ法施行規則第2条第1項第1号イ（仕様基準）";
        proposal(key, reason, label, "form_energy_plan_detail", reason, "省エネの進め方（仕様基準）", reason, true);
      } else if (energy == "not_required" && attachmentExemption(document).state == "適用") {
        // 様式の注意 3⑩: of a building of 法第6条の4第1項第3号 the reason need not be written.
        result.values["energy_reason_needless"] = "1";
        row(label, {}, outlineSource, "記入不要（法第6条の4第1項第3号の建築物）", true);
      } else {
        row(label, {}, outlineSource, "要記入", true);
      }
    }
  }
  // 第三面 7 ハ〜チ
  const auto percent = [](const std::string& v) { return v.empty() ? std::string() : v + " %"; };
  if (const auto far = farLimit(document, get("designated_far")); !far.percent.empty()) result.values["far_limit"] = percent(far.percent);
  const StraddledZones zones = straddledZones(document);  // lane wronganswer1
  const bool twoZones = zones.two && zones.open.empty();
  if (const auto coverage = get("designated_coverage"); !coverage.empty() && (!zones.two || twoZones))
    result.values["coverage_limit"] = percent(twoZones ? ratioLimitText(zones.coverage[0]) + " %／" + ratioLimitText(zones.coverage[1]) : coverage);
  if (twoZones) {  // ヘ・ト: 法第52条第7項・法第53条第2項 (the person's own, after another relief, goes before)
    for (const auto& [key, item, label, value] : {std::tuple{"far_special", "form_far_special", "容積率の限度（2 つの用途地域）", zones.farPercent},
                                                  std::tuple{"coverage_special", "form_coverage_special", "建蔽率の限度（2 つの用途地域）", zones.coveragePercent}})
      if (get(item).empty()) {
        result.values[key] = percent(ratioLimitText(value));
        row(label, percent(ratioLimitText(value)), "計画概要の「用途地域のまたがり」", "転記", true);
      }
  }
  if (const auto v = text("far_special", "form_far_special", "緩和などの後の容積率の限度", true, false); !v.empty()) result.values["far_special"] = percent(v);
  if (const auto v = text("coverage_special", "form_coverage_special", "緩和などの後の建蔽率の限度", true, false); !v.empty())
    result.values["coverage_special"] = percent(v);
  text("site_remarks", "form_site_remarks", "敷地面積の備考", true, false);
  // 第三面 10・11 の「申請以外の部分」: the other buildings of the site; 11 ロ〜カ: the parts the model marks (the areas as
  // marked: the shares of 様式の注意 4⑰ are taken off in ヨ), ワ・カ the 住宅・老人ホーム等 (様式の注意 4⑮).
  if (applyArea && result.newBuilding) {
    const OtherSiteBuildings others = otherSiteBuildings(document);
    // The 合計 of the Word forms: with the other buildings' areas (none written while those are not given).
    for (const auto& [key, otherMm2] : {std::pair<std::string, double>{"building_area", others.buildingMm2}, {"floor_area", others.floorMm2}}) {
      if (!result.values.count(key) || !others.known) continue;
      if (others.count <= 0) {
        result.values[key + "_all"] = result.values.at(key);
        continue;
      }
      result.values["other_" + key] = squareMetres(otherMm2);
      result.values[key + "_all"] = addedAreas(result.values.at(key), permitArea(document, otherMm2, false));
    }
    const auto part = [&](const std::string& key, const std::string& written) {
      result.values["part_" + key] = written;
      if (others.count <= 0) result.values["part_" + key + "_all"] = written;
    };
    if (area.ratioKnown && get("city_planning") != "outside") {
      for (const AreaTable::RatioPart& marked : area.ratioParts)
        if (marked.area > 0) {
          part(marked.code, squareMetres(marked.area));
          row("延べ面積のうち " + marked.label, squareMetres(marked.area), "室の容積率の区分", "転記");
        }
      if (area.dwelling.state == "算出" && area.dwelling.area > 0) {
        const bool care = area.dwelling.mainKind == "老人ホーム等";
        const std::string written = std::abs(area.dwelling.area - area.legalTotal) < 1.0 ? totalWritten() : squareMetres(area.dwelling.area);
        part(care ? "care" : "dwelling", written);
        row(care ? "延べ面積のうち 老人ホーム等の部分" : "延べ面積のうち 住宅の部分", written, "主要用途・室の用途", "転記");
      }
    }
  }
  // 第三面 13 の「他の建築物」
  if (!otherBuildings.empty() && otherBuildings != "0")
    for (const auto& [key, outlineKey, label, unit] :
         {std::tuple{"other_height", "form_building_other_height", "他の建築物の最高の高さ", " m"},
          std::tuple{"other_above", "form_building_other_above", "他の建築物の地上階数", ""},
          std::tuple{"other_below", "form_building_other_below", "他の建築物の地下階数", ""}})
      if (const auto v = text(key, outlineKey, label, false, false); !v.empty()) result.values[key] = v + unit;
  // 13 ニ・ホ: this app compares the slants only (no 天空率): the set made here rests on 「無」 once the heights are being looked at.
  {
    const auto special = choose("form_slant_exception", "slant_special_", "高さの制限の特例（法第56条第7項）",
                                siteHeightConditions(document).zone.empty() ? "" : "no",
                                "高さ制限の条件（斜線で比べている。天空率の検討はモデルに無い）", false);
    if (special == "yes")
      for (const char* kind : {"road", "neighbor", "north"})
        if (("_" + get("form_slant_exception_kind") + "_").find("_" + std::string(kind) + "_") != std::string::npos)
          result.values[std::string("check_slant_kind_") + kind] = "1";
  }
  // 17: 「（第 回）年月日（特定工程）」, three of them; words with a date in them already are written as they are.
  for (int n = 1; n <= 3; ++n) {
    const std::string base = n == 1 ? std::string("specific_process") : "form_specific_process_" + std::to_string(n);
    const std::string key = "process_" + std::to_string(n), label = "特定工程" + (n == 1 ? std::string() : " " + std::to_string(n));
    const auto name = get(base), on = get(n == 1 ? std::string("form_specific_process_date") : base + "_date"), date = japaneseDate(on);
    if (!name.empty()) result.values[key + "_name"] = name;
    if (!name.empty() || !date.empty()) result.values[key + "_no"] = std::to_string(n);
    if (!date.empty()) result.values["date_" + key] = date;
    static const std::regex dated("[0-9０-９](年|-[0-9]|/[0-9])");
    const bool inWords = std::regex_search(name, dated);
    if (inWords && on.empty()) result.values[key + "_dated"] = "1";
    if (n == 1 || !name.empty() || !on.empty())
      row(label, name + (on.empty() ? "" : "　" + (date.empty() ? on : date)), outlineSource,
          name.empty() && on.empty() ? "該当時に記入" : name.empty() ? "工程の名前を入力" : date.empty() && !inWords ? "終了予定年月日を入力" : "転記");
  }
  // What the articles below are read by: a 一戸建ての住宅 and nothing else (法別表第一（い）欄 names no such use), its size.
  const bool house = get("main_use").find("一戸建ての住宅") != std::string::npos && area.dwelling.state == "算出" && area.legalTotal > 0 &&
                     std::abs(area.dwelling.area - area.legalTotal) < 1.0;
  const std::string writtenHeight = !buildingHeight.empty() ? buildingHeight : proposedHeight;
  // 第四面 5
  {
    std::string code, why;
    const FireEnvelope envelope = fireEnvelopeOf(document);
    static const std::map<std::string, std::string> byBuilding = {
        {"b_108_4", "r108_4"}, {"b_107_2", "quasi"}, {"b_109_3_1", "ro1"}, {"b_109_3_2", "ro2"}};  // b_107: which of the two 耐火構造 is not known
    if (const auto it = byBuilding.find(envelope.building); it != byBuilding.end()) {
      code = it->second;
      why = "構造の仕様（防火）の「建築物」（" + fireSpecOption(envelope.building)->basis + "）";
    } else if (envelope.building.empty()) {
      const auto given61 = get("form_building_article61");
      const auto [read61, why61] = article61Proposal(document, strictFireZone(document));
      if (const std::string now = given61.empty() ? read61 : given61; now == "not_applicable" || now == "other")
        code = "other", why = "耐火・準耐火の構造を選んでいない（構造の仕様（防火）の「建築物」）、法第61条は「" + projectOutlineText("form_building_article61", now) + "」";
    }
    choose("form_building_main_structure", "main_structure_", "主要構造部", code, why, true);
  }
  // 第四面 6: 法第21条第1項 (地階を除く階数 4 以上・高さ 16 m 超), 第2項 (延べ 3,000 ㎡超); 法第27条 (特殊建築物).
  {
    const bool outside = house && !above.empty() && std::stoi(above) <= 3 && !writtenHeight.empty() && std::stod(writtenHeight) <= 16.0 &&
                         area.legalTotal <= 3000.0e6;
    choose("form_building_article21_27", "article21_27_", "法第21条・第27条の規定の適用", outside ? "not_applicable" : "",
           "地階を除く階数 " + above + "・高さ " + writtenHeight + " m・延べ面積 " + totalWritten() + "（法第21条の規模でない）、一戸建ての住宅（法第27条の特殊建築物でない）", true);
  }
  text("rooftop_storeys", "form_building_rooftop_storeys", "昇降機塔等の階の数", true, true);
  text("cellar_storeys", "form_building_cellar_storeys", "地階の倉庫等の階の数", true, true);
  // 第四面 10・13〜15 (one place for the sheet and the Word form)
  if (const auto services = buildingServices(document); !services.empty()) result.values["services"] = services;
  row("建築設備の種類", result.values.count("services") ? result.values.at("services") : std::string(), "図・機器表・設備概要",
      result.values.count("services") ? "転記" : "要記入", true);
  {
    const FireEnvelope e = fireEnvelopeOf(document);
    const auto spec = [&](const std::string& code, const std::string& cert) {
      const FireSpecOption* o = fireSpecOption(code);
      return o ? o->label + (cert.empty() ? std::string() : "（認定 " + cert + "）") : std::string();
    };
    // Lane auditfix2 (B-5): no fire choice: the 軒天's words (外部仕上げ), as the 外部仕上表 has them.
    const std::string eave = spec(e.eave, e.eaveCert);
    for (const auto& [key, label, value] : {std::tuple{"roof_spec", "屋根", spec(e.roof, e.roofCert)}, std::tuple{"wall_spec", "外壁", spec(e.wall, e.wallCert)},
                                            std::tuple{"eave_spec", "軒裏", eave.empty() ? get("ext_soffit") : eave}}) {
      if (!value.empty()) result.values[key] = value;
      row(label, value, "構造の仕様（防火）", value.empty() ? "要記入" : "転記", true);
    }
  }
  // 第四面 11
  if (const auto v = get("review_exception"); !v.empty()) result.values["check_exception_" + v] = "1";
  {
    const AttachmentExemption rule = attachmentExemption(document);
    std::string code, why;
    if (rule.state == "適用") code = "yes", why = "第3号の建築物・建築士の設計（法第6条の4第1項第3号、" + rule.rule + "）";
    else if (rule.effectiveClass == "1" || rule.effectiveClass == "2" || rule.architect == "no")
      code = "no", why = rule.summary + "。認定型式（同項第1号・第2号）を使う時は「有」";
    const auto chosen = choose("form_building_article6_4", "article6_4_", "確認の特例（法第6条の4第1項）", code, why, true);
    if (chosen == "yes" || (chosen.empty() && code == "yes")) {
      const auto item = get("form_building_article6_4_item");
      const std::string read = rule.state != "適用" ? "" : rule.rule == "令第10条第3号" ? "3" : rule.rule == "令第10条第4号" ? "4" : "";
      if (!item.empty()) {
        result.values["article6_4_item"] = item;
        row("令第10条の建築物の区分", "第" + item + "号", outlineSource, "転記", true);
      } else if (!read.empty()) {
        proposal("article6_4_item", read, "令第10条の建築物の区分", "form_building_article6_4_item", read, why, "第" + read + "号", true);
      } else {
        row("令第10条の建築物の区分", {}, outlineSource, "要選択", true);
      }
    }
    text("type_approval", "form_building_type_approval", "認定型式の認定番号", true, true);
    if (const auto v = get("form_building_type_rules"); !v.empty()) result.values["check_type_rules_" + v] = "1";
    text("certified_parts", "form_building_certified_parts", "認証型式部材等の認証番号", true, true);
  }
  text("building_matters", "form_building_matters", "建築物のその他必要な事項", true, true);
  text("building_remarks", "form_building_remarks", "建築物の備考", true, true);
  // 第五面 6 ロ・8 (each storey's copy). 平成25年国土交通省告示第771号 第二 第二号: a 特定天井 has a part over 6 m high of more than
  // 200 ㎡ in plan (read in the ministry's PDF, 2026-12-24).
  {
    bool small200 = !area.rows.empty() && area.legalTotal > 0;
    for (const AreaRow& r : area.rows) small200 = small200 && r.enclosedArea <= 200.0e6;
    choose("form_building_special_ceiling", "special_ceiling_", "特定天井（令第39条第3項）", small200 ? "no" : "",
           "どの階も壁で囲まれた所が 200 ㎡以下（平成25年国土交通省告示第771号 第二 第二号の水平投影面積を超える天井は無い）", true);
    const auto matters = text("storey_matters", "form_building_storey_matters", "階のその他必要な事項", true, true);
    for (auto& storey : result.storeys) {
      for (const char* v : {"yes", "no"})
        if (result.values.count(std::string("check_special_ceiling_") + v)) storey[std::string("check_special_ceiling_") + v] = "1";
      if (!matters.empty()) storey["storey_matters"] = matters;
    }
  }
  // 第六面 4〜6: only of a building worked out by 構造計算.
  if (get("structural_method") == "calculation") {
    choose("form_building_calc_kind", "calc_", "構造計算の区分", "", "", true);
    if (const auto v = get("form_building_calc_standard"); !v.empty()) result.values["check_calc_standard_" + v] = "1";
    text("calc_program", "form_building_calc_program", "構造計算のプログラム", false, true);
    if (const auto v = get("form_building_calc_program_kind"); !v.empty()) result.values["check_calc_program_" + v] = "1";
    text("calc_program_number", "form_building_calc_program_number", "プログラムの大臣認定番号", true, true);
  }
  // 概要書 第二面 18・19: 法第12条第1項・第3項, 令第16条・第14条の2 (e-Gov, read 2026-12-24): of the 特殊建築物 of 法別表第一（い）欄 and
  // the 事務所等 of three storeys or more; a 一戸建ての住宅 is neither, and only those may be designated by the 特定行政庁.
  {
    const std::string why = "一戸建ての住宅（法第12条の特定建築物＝法別表第一（い）欄の用途の建築物・令第14条の2の建築物に当たらない）";
    choose("form_periodic_survey", "survey_", "定期の調査の要否（概要書）", house ? "not_required" : "", why, false);
    choose("form_periodic_fire_equipment", "fire_equipment_", "定期の検査を要する防火設備（概要書）", house ? "no" : "", why, false);
  }
  row("申請日・宛先", get("form_application_date").empty() && get("form_application_to").empty()
                          ? std::string()
                          : get("form_application_to") + " " + japaneseDate(get("form_application_date")),
      outlineSource, get("form_application_date").empty() || get("form_application_to").empty() ? "確認申請書の第一面に記入" : "転記", true);
  return result;
}

namespace {

// A face as a table: the 様式's items, each with what is written in it. `need`: the form asks for it (未入力 when not
// given), or it is written only when it applies (left empty, as on the paper).
enum class Need { Required, IfAny };
class Face {
 public:
  // `proposals`: the 案 by their value's key (lane forms2), written by field() and boxes() only.
  Face(std::string title, std::string where, const std::map<std::string, std::string>& values,
       const std::map<std::string, const PermitFormTransfer::Proposal*>* proposals = nullptr)
      : where_(std::move(where)), values_(values), proposals_(proposals) {
    face_.title = title;
    face_.table.title = std::move(title);
    face_.table.headers = {"欄", "記入"};
  }
  // The value of a key; one not given is kept for the item it is for (lane wallsfirst2: missingKeys).
  std::string v(const std::string& key) const {
    const auto it = values_.find(key);
    if (it == values_.end() || it->second.empty()) unset_.push_back(key);
    return it == values_.end() ? std::string() : it->second;
  }
  bool has(const std::string& key) const {
    const auto it = values_.find(key);
    return it != values_.end() && !it->second.empty();
  }
  // A heading of the form (「【1．建築主】」, 「（代表となる設計者）」): its words, nothing to write.
  void head(const std::string& label) {
    unset_.clear();
    section_ = label;
    face_.table.rows.push_back({label, ""});
  }
  // An item and its words; empty words and Required: 「未入力」 and named in the missing list.
  // `aside`: written after 「未入力」 (a figure known that is not the item's: lane auditfix1).
  void item(const std::string& label, const std::string& value, Need need = Need::Required, const std::string& aside = {}) {
    topLevel(label);
    std::string written = value;
    if (written.empty() && need == Need::Required) {
      written = "未入力" + (aside.empty() ? std::string() : "（" + aside + "）");
      missing(label);
    }
    unset_.clear();
    face_.table.rows.push_back({label, written});
  }
  // Lane forms2: an item of one value by its key: given, written; a 案, written with 「（案）」 and listed apart (not 未入力).
  void field(const std::string& label, const std::string& key, Need need = Need::Required) {
    if (has(key)) return item(label, v(key), need);
    if (const auto* p = proposal(key)) {
      topLevel(label);
      face_.table.rows.push_back({label, p->value + kProposedMark});
      proposed(label, *p, p->value);
      return;
    }
    item(label, {}, need);
  }
  // Slots: the parts of an item written together (「（一級）建築士（国土交通大臣）登録第12345号」); `filled`: every part given.
  // Lane houses5: `blanks`: what is not given, for the check's list (「営業所名 未入力」 was said of a 許可番号 not given).
  void slots(const std::string& label, const std::string& value, bool filled, bool anyGiven, Need need = Need::Required,
             const std::string& blanks = {}) {
    topLevel(label);
    if (!anyGiven) return item(label, {}, need);
    if (!filled && need == Need::Required) {
      missing(label + (blanks.empty() ? std::string() : "（" + blanks + "）"));
      return face_.table.rows.push_back({label, value + "　未入力の所あり"});
    }
    unset_.clear();
    face_.table.rows.push_back({label, value});
  }
  // Check boxes: each choice marked ■ when its key is given, else □; none and Required: 未入力 after them. Short choices on one
  // line; long ones (第四面 5・6 欄 ...) one a line, as the 様式 prints them (one line ran off the A3 paper).
  void boxes(const std::string& label, const std::vector<std::pair<std::string, std::string>>& choices, Need need = Need::Required) {
    topLevel(label);
    std::vector<std::string> marked;
    bool any = false;
    std::size_t length = 0;
    // Lane forms2: none given, a 案's box marked with 「（案）」 (and listed apart).
    bool given = false;
    for (const auto& [key, words] : choices) given |= !key.empty() && has("check_" + key);
    for (const auto& [key, words] : choices) {
      const auto* p = !given && !key.empty() ? proposal("check_" + key) : nullptr;
      const bool on = !key.empty() && (has("check_" + key) || p);
      any |= on;
      marked.push_back(std::string(on ? "■" : "□") + words + (p ? kProposedMark : ""));
      if (p) proposed(label, *p, words);
      length += words.size();
    }
    const std::string unset = !any && need == Need::Required ? "　未入力" : "";
    if (!unset.empty()) missing(label);
    unset_.clear();
    if (length <= 180) {  // bytes of the choices' words (about 60 characters): one line fits the table
      std::string line;
      for (const auto& m : marked) line += (line.empty() ? "" : "　") + m;
      face_.table.rows.push_back({label, line + unset});
      return;
    }
    for (std::size_t k = 0; k < marked.size(); ++k) face_.table.rows.push_back({k == 0 ? label : std::string(), marked[k] + (k == 0 ? unset : "")});
  }
  void note(const std::string& n) { face_.table.notes.push_back(n); }
  PermitFormFace done() {
    note(kPermitFormSource);
    return std::move(face_);
  }

 private:
  // An item of the face's own (no indent, 「【13．屋根】」) is under no heading.
  void topLevel(const std::string& label) {
    if (label.rfind(kIndentWord, 0) != 0) section_.clear();
  }
  static constexpr const char* kIndentWord = "　";
  static constexpr const char* kProposedMark = "（案）";
  // An item as the lists name it: the face, its heading, the item (「第二面 【1．建築主】 【ニ．住所】」).
  std::string named(const std::string& label) const {
    auto bare = [](std::string s) {
      while (s.rfind("　", 0) == 0) s.erase(0, std::string("　").size());
      return s;
    };
    const std::string item = bare(label);
    const std::string section = bare(section_);
    return where_ + " " + (section.empty() || section == item ? item : section + " " + item);
  }
  void missing(const std::string& label) {
    face_.missing.push_back(named(label));
    face_.missingKeys.insert(face_.missingKeys.end(), unset_.begin(), unset_.end());
    unset_.clear();
  }
  void proposed(const std::string& label, const PermitFormTransfer::Proposal& p, const std::string& written) {
    face_.proposed.push_back({named(label), written, p.outlineKey, p.outlineValue, p.basis});
  }
  const PermitFormTransfer::Proposal* proposal(const std::string& key) const {
    if (!proposals_) return nullptr;
    const auto it = proposals_->find(key);
    return it == proposals_->end() ? nullptr : it->second;
  }
  PermitFormFace face_;
  mutable std::vector<std::string> unset_;
  std::string where_, section_;
  const std::map<std::string, std::string>& values_;
  const std::map<std::string, const PermitFormTransfer::Proposal*>* proposals_ = nullptr;
};

constexpr const char* kIndent = "　";
std::string in(int n, const std::string& s) {
  std::string out;
  for (int i = 0; i < n; ++i) out += kIndent;
  return out + s;
}

// The names of the values not given, in one line.
std::string blanksOf(const std::vector<std::pair<const char*, std::string>>& values) {
  std::string out;
  for (const auto& [name, value] : values)
    if (value.empty()) out += (out.empty() ? "" : "・") + std::string(name);
  return out;
}

// 第二面 2・3・5 欄 (and the 概要書's 第一面): a 建築士's 資格, 氏名, 事務所, 郵便番号, 所在地, 電話番号 (ト: 設計図書).
void architect(Face& f, const std::string& role, int depth, Need need, const char* lastItem) {
  const auto v = [&](const std::string& k) { return f.v(role + "_" + k); };
  const std::string grade = v("grade"), authority = v("authority"), number = v("number");
  f.slots(in(depth, "【イ．資格】"), "（" + grade + "）建築士　（" + authority + "）登録第" + number + "号",
          !grade.empty() && !authority.empty() && !number.empty(), !grade.empty() || !authority.empty() || !number.empty(), need,
          blanksOf({{"級別", grade}, {"登録した大臣・知事名", authority}, {"登録番号", number}}));
  f.item(in(depth, "【ロ．氏名】"), v("name"), need);
  const std::string og = v("office_grade"), op = v("office_prefecture"), on = v("office_number"), office = v("office");
  // Lane formcheck1: a 建築士 in no 事務所 (様式の注意 3③: then the 住所 is the person's own).
  if (saidNone(office)) f.item(in(depth, "【ハ．建築士事務所名】"), "なし（建築士事務所に属していない）");
  else f.slots(in(depth, "【ハ．建築士事務所名】"),
          "（" + og + "）建築士事務所（" + op + "）知事登録第" + on + "号" + (office.empty() ? "" : "　" + office),
          !og.empty() && !op.empty() && !on.empty() && !office.empty(), !og.empty() || !op.empty() || !on.empty() || !office.empty(), need,
          blanksOf({{"事務所の級別", og}, {"登録した知事名", op}, {"登録番号", on}, {"事務所の名前", office}}));
  f.item(in(depth, "【ニ．郵便番号】"), v("postcode"), need);
  f.item(in(depth, "【ホ．所在地】"), v("address"), need);
  f.item(in(depth, "【ヘ．電話番号】"), v("phone"), need);
  if (lastItem) f.field(in(depth, lastItem), role + "_documents", need);  // lane forms2: 3ト・5ト
}
// The people of 「その他の」 (lane formcheck1): the first block always, as on the paper (empty when there is nobody); the second and
// third when given. One of them given: all their items are asked for.
bool givenAny(const Face& f, const std::string& role, std::initializer_list<const char*> items) {
  for (const char* i : items)
    if (f.has(role + "_" + i)) return true;
  return false;
}
void otherArchitect(Face& f, const char* heading, const std::string& role, const char* lastItem) {
  for (int n = 2; n <= 4; ++n) {
    const std::string who = role + std::to_string(n);
    const bool any = givenAny(f, who, {"name", "grade", "authority", "number", "office", "office_grade", "office_prefecture", "office_number", "postcode",
                                       "address", "phone", "documents"});
    if (n > 2 && !any) continue;
    f.head(in(1, n == 2 ? std::string(heading) : std::string(heading) + " " + std::to_string(n - 1)));
    architect(f, who, 2, any ? Need::Required : Need::IfAny, lastItem);
  }
}
void consulted(Face& f) {
  for (int n = 1; n <= 4; ++n) {
    const std::string who = "consulted" + (n == 1 ? std::string() : std::to_string(n)) + "_";
    const bool any = givenAny(f, who.substr(0, who.size() - 1), {"name", "office", "postcode", "address", "phone", "number", "documents"});
    if (n > 2 && !any) continue;
    f.head(in(1, n == 1 ? std::string("（代表となる建築設備の設計に関し意見を聴いた者）")
                        : "（その他の建築設備の設計に関し意見を聴いた者）" + (n == 2 ? std::string() : " " + std::to_string(n - 1))));
    const Need need = any ? Need::Required : Need::IfAny;
    f.item(in(2, "【イ．氏名】"), f.v(who + "name"), need);
    f.item(in(2, "【ロ．勤務先】"), f.v(who + "office"), need);
    f.item(in(2, "【ハ．郵便番号】"), f.v(who + "postcode"), need);
    f.item(in(2, "【ニ．所在地】"), f.v(who + "address"), need);
    f.item(in(2, "【ホ．電話番号】"), f.v(who + "phone"), need);
    f.item(in(2, "【ヘ．登録番号】"), f.v(who + "number"), Need::IfAny);  // only of one registered (様式の注意 3⑥)
    f.item(in(2, "【ト．意見を聴いた設計図書】"), f.v(who + "documents"), need);
  }
}
void contractor(Face& f) {
  // 第二面 6 欄：未定のときは後で届け出る（注意 3 ⑦）: written when there is one.
  const Need need = f.has("contractor_name") && !saidUndecided(f.v("contractor_name")) ? Need::Required : Need::IfAny;
  f.item(in(1, "【イ．氏名】"), f.v("contractor_name"), need);
  // Lane formcheck1: 「建設業の許可（　）第　号」 before the 営業所's name; a contractor without one (「なし」) says so.
  const std::string office = f.v("contractor_office"), by = f.v("contractor_license_authority"), number = f.v("contractor_license_number");
  if (saidNone(by) || saidNone(number))
    f.slots(in(1, "【ロ．営業所名】"), "建設業の許可　なし" + (office.empty() ? "" : "　" + office), !office.empty(), true, need);
  else
    f.slots(in(1, "【ロ．営業所名】"), "建設業の許可（" + by + "）第" + number + "号" + (office.empty() ? "" : "　" + office),
            !office.empty() && !by.empty() && !number.empty(), !office.empty() || !by.empty() || !number.empty(), need,
            blanksOf({{"建設業の許可の大臣・知事名", by}, {"許可番号", number}, {"営業所の名前", office}}));
  f.item(in(1, "【ハ．郵便番号】"), f.v("contractor_postcode"), need);
  f.item(in(1, "【ニ．所在地】"), f.v("contractor_address"), need);
  f.item(in(1, "【ホ．電話番号】"), f.v("contractor_phone"), need);
}

// The 建築主等の概要 (第二号様式 第二面 1〜6 欄; the 概要書's 第一面 the same without 建築主の電話番号).
void ownersAndArchitects(Face& f, bool application) {
  f.head("【1．建築主】");
  f.item(in(1, "【イ．氏名のフリガナ】"), f.v("client_kana"));
  f.item(in(1, "【ロ．氏名】"), f.v("client"));
  f.item(in(1, "【ハ．郵便番号】"), f.v("client_postcode"));
  f.item(in(1, "【ニ．住所】"), f.v("client_address"));
  if (application) f.item(in(1, "【ホ．電話番号】"), f.v("client_phone"));
  f.head("【2．代理者】");
  architect(f, "agent", 1, f.has("agent_name") ? Need::Required : Need::IfAny, nullptr);
  f.head("【3．設計者】");
  f.head(in(1, "（代表となる設計者）"));
  architect(f, "designer", 2, Need::Required, "【ト．作成又は確認した設計図書】");
  otherArchitect(f, "（その他の設計者）", "designer", "【ト．作成又は確認した設計図書】");
  f.head(in(1, "（構造設計一級建築士又は設備設計一級建築士である旨の表示をした者）"));
  f.boxes(in(2, "上記の設計者のうち、"),
          {{"", "建築士法第20条の2第1項の表示をした者"}, {"", "建築士法第20条の2第3項の表示をした者"},
           {"", "建築士法第20条の3第1項の表示をした者"}, {"", "建築士法第20条の3第3項の表示をした者"}},
          Need::IfAny);
  f.head("【4．建築設備の設計に関し意見を聴いた者】");
  consulted(f);
  f.head("【5．工事監理者】");
  f.head(in(1, "（代表となる工事監理者）"));
  // Lane formcheck1 (様式の注意 3⑦): not decided yet: 「未定」, the rest told before the work begins.
  architect(f, "supervisor", 2, saidUndecided(f.v("supervisor_name")) ? Need::IfAny : Need::Required, "【ト．工事と照合する設計図書】");
  otherArchitect(f, "（その他の工事監理者）", "supervisor", "【ト．工事と照合する設計図書】");
  f.head("【6．工事施工者】");
  contractor(f);
}

// 「（木）造　一部（鉄骨）造」 as the form prints it; words that are no such 造 as they are (lane formcheck1).
std::string structureText(const Face& f, const std::string& key) {
  if (f.has(key)) return f.v(key) + "造" + (f.has(key + "_part") ? "　一部 " + f.v(key + "_part") + "造" : std::string());
  return f.v("structure_words");
}

// 第二号様式 第三面 1〜17 欄 (the 概要書's 第二面 1〜17 the same).
void siteAndBuilding(const Document& document, Face& f) {
  f.item("【1．地名地番】", f.v("address"));
  f.item("【2．住居表示】", f.v("residence"), Need::IfAny);
  f.boxes("【3．都市計画区域及び準都市計画区域の内外の別等】",
          {{"city_inside", "都市計画区域内"}, {"city_urbanization", "（市街化区域"}, {"city_control", "市街化調整区域"},
           {"city_non_divided", "区域区分非設定）"}, {"city_quasi", "準都市計画区域内"}, {"city_outside", "都市計画区域及び準都市計画区域外"}});
  f.boxes("【4．防火地域】", {{"fire_fire", "防火地域"}, {"fire_quasi_fire", "準防火地域"}, {"fire_none", "指定なし"}});
  f.item("【5．その他の区域、地域、地区又は街区】", f.v("other_zones"), Need::IfAny);
  f.head("【6．道路】");
  f.item(in(1, "【イ．幅員】"), f.v("road_width"));
  f.item(in(1, "【ロ．敷地と接している部分の長さ】"), f.v("frontage"));
  if (const std::string reading = roadFloorAreaRatio(document).otherReading; !reading.empty()) f.note("6 欄・7 欄ハ " + reading + "。");  // lane codereview3
  f.head("【7．敷地面積】");
  f.item(in(1, "【イ．敷地面積】（1）"), f.v("site_area"));
  f.item(in(1, "【ロ．用途地域等】"), f.v("zone"));
  // ハ・ニ: farLimit, the 指定建蔽率 (lane formcheck1: the values shared with the Word form); ヘ・ト・チ: the person's, where they apply.
  std::string designated;
  if (const auto outline = projectOutline(document); outline.count("designated_far")) designated = simplified(outline.at("designated_far"));
  f.item(in(1, "【ハ．建築基準法第52条第1項及び第2項の規定による建築物の容積率】"), f.v("far_limit"), Need::Required, farLimit(document, designated).aside);
  f.item(in(1, "【ニ．建築基準法第53条第1項の規定による建築物の建蔽率】"), f.v("coverage_limit"));
  f.item(in(1, "【ホ．敷地面積の合計】（1）"), f.v("site_area"));
  f.item(in(1, "【ヘ．敷地に建築可能な延べ面積を敷地面積で除した数値】"), f.v("far_special"), Need::IfAny);
  f.item(in(1, "【ト．敷地に建築可能な建築面積を敷地面積で除した数値】"), f.v("coverage_special"), Need::IfAny);
  f.item(in(1, "【チ．備考】"), f.v("site_remarks"), Need::IfAny);
  // Lane formcheck1: the 区分 (様式の注意 4⑫) not given is said.
  f.slots("【8．主要用途】", "（区分 " + f.v("use_code") + "）" + f.v("main_use"), f.has("use_code") && f.has("main_use"),
          f.has("use_code") || f.has("main_use"));
  f.boxes("【9．工事種別】", {{"work_new", "新築"}, {"work_extension", "増築"}, {"work_rebuild", "改築"}, {"work_relocation", "移転"},
                             {"work_use_change", "用途変更"}, {"work_major_repair", "大規模の修繕"}, {"work_major_remodel", "大規模の模様替"}});
  // The areas: 申請部分・申請以外の部分・合計 (a new single building: the whole is the 申請部分, nothing else on the site).
  // Lane formcheck1: other buildings on the site (form_building_other): their areas are the 申請以外の部分, and in the 合計.
  const OtherSiteBuildings others = otherSiteBuildings(document);
  const auto sum = [&](const std::string& own, double otherMm2) { return addedAreas(own, permitArea(document, otherMm2, false)); };
  const auto three = [&](const std::string& label, const std::string& own, double otherMm2) {
    if (own.empty()) return f.item(label, {});
    if (others.count <= 0) return f.item(label, "（申請部分）" + own + "　（合計）" + own);
    if (!others.known) return f.slots(label, "（申請部分）" + own + "　（申請以外の部分）　（合計）", false, true);
    f.item(label, "（申請部分）" + own + "　（申請以外の部分）" + permitArea(document, otherMm2, false) + " ㎡　（合計）" + sum(own, otherMm2));
  };
  // The 建蔽率・容積率 as the 計画概要 writes them (permitRatioPercent of the areas as written) when no confirmed figures are
  // entered (form_building_ratio_*: the Word route's).
  const AreaTable areas = areaTable(document);
  std::optional<double> siteMm2;
  if (const auto& b = document.settings().siteBoundary)
    if (const auto g = document.siteBoundaryGeometry(b->outline); g && g->areaMm2 > 0) siteMm2 = g->areaMm2;
  // Lane auditfix2 (A-9): another work than a new building: the totals, the 申請部分 未入力 (「（申請部分）　（合計）49.27 ㎡　未入力の所あり」).
  const auto areaItem = [&](const std::string& label, const std::string& key, const std::string& shown, double otherMm2) {
    if (const std::string total = f.v(key); shown.empty() && !total.empty())
      f.slots(label, "（申請部分）　（合計）" + total, false, true);
    else
      three(label, shown, otherMm2);
  };
  // The rates are of every building on the site: the model's, when nothing else stands there.
  const bool newSingle = f.has("building_count") || (f.has("building_area_total") && f.v("building_other") == "0");
  const bool rates = newSingle && others.known;  // lane formcheck1: the other buildings' areas not given: no rate
  if (rates && !f.has("building_other"))  // lane codereview3: the number is 未入力 beside finished rates
    f.note("要確認：同じ敷地の他の建築物の数が未入力なので、建蔽率・容積率は他の建築物が無いとして出しました。");
  const bool ratesOnly = !f.has("building_count") && newSingle;
  std::string coverageArea = f.v("coverage_area"), coverage = f.v("coverage_percent");
  if (coverage.empty() && newSingle && siteMm2 && areas.buildingKnown) {
    coverageArea = permitArea(document, areas.buildingArea, false) + " ㎡";
    if (rates) coverage = permitRatioText(permitRatioPercent(document, areas.buildingArea + others.buildingMm2, *siteMm2));
  }
  std::string ratioArea = f.v("ratio_floor_area"), ratio = f.v("floor_percent");
  if (ratio.empty() && newSingle && siteMm2 && areas.ratioKnown) {
    const double written = permitRatioFloorArea(document, areas);
    char b[48];
    std::snprintf(b, sizeof b, "%.2f ㎡", written);
    ratioArea = rates ? sum(b, others.floorMm2) : std::string();
    if (rates) ratio = permitRatioText(permitRatioPercent(document, written * 1e6 + others.floorMm2, *siteMm2));
  }
  f.head("【10．建築面積】");
  areaItem(in(1, "【イ．建築物全体】"), "building_area_total", f.v("building_area"), others.buildingMm2);
  if (ratesOnly && !coverageArea.empty()) f.slots(in(1, "【ロ．建蔽率の算定の基礎となる建築面積】"), "（申請部分）　（合計）" + coverageArea, false, true);
  else three(in(1, "【ロ．建蔽率の算定の基礎となる建築面積】"), coverageArea, others.buildingMm2);
  f.item(in(1, "【ハ．建蔽率】"), coverage);
  f.head("【11．延べ面積】");
  areaItem(in(1, "【イ．建築物全体】"), "floor_area_total", f.v("floor_area"), others.floorMm2);
  // Lane formcheck1: ロ〜ル the parts the 室 are marked with (areaTable: the 容積率 of タ takes them off), ワ・カ the 住宅・老人ホーム等. Those
  // of the other buildings are not known: the 合計 is left open when there are any.
  const auto part = [&](const char* label, const char* key) {
    const std::string own = f.v(key);
    if (own.empty()) return f.item(in(1, label), {}, Need::IfAny);
    if (others.count > 0) return f.slots(in(1, label), "（申請部分）" + own + "　（申請以外の部分）　（合計）", false, true);
    f.item(in(1, label), "（申請部分）" + own + "　（合計）" + own);
  };
  part("【ロ．地階の住宅又は老人ホーム等の部分】", "part_basement_dwelling");
  part("【ハ．エレベーターの昇降路の部分】", "part_elevator");
  part("【ニ．共同住宅又は老人ホーム等の共用の廊下等の部分】", "part_common_hall");
  f.item(in(1, "【ホ．認定機械室等の部分】"), {}, Need::IfAny);  // needs the 特定行政庁's 認定: not in the model
  part("【ヘ．自動車車庫等の部分】", "part_garage");
  part("【ト．備蓄倉庫の部分】", "part_stockpile");
  part("【チ．蓄電池の設置部分】", "part_battery");
  part("【リ．自家発電設備の設置部分】", "part_generator");
  part("【ヌ．貯水槽の設置部分】", "part_water_tank");
  part("【ル．宅配ボックスの設置部分】", "part_delivery_box");
  f.item(in(1, "【ヲ．その他の不算入部分】"), {}, Need::IfAny);
  part("【ワ．住宅の部分】", "part_dwelling");
  part("【カ．老人ホーム等の部分】", "part_care");
  f.item(in(1, "【ヨ．延べ面積】"), ratioArea);
  f.item(in(1, "【タ．容積率】"), ratio);
  f.head("【12．建築物の数】");
  f.item(in(1, "【イ．申請に係る建築物の数】"), f.v("building_count"));
  f.item(in(1, "【ロ．同一敷地内の他の建築物の数】"), f.v("building_other"));
  f.head("【13．建築物の高さ等】");
  f.field(in(1, "【イ．最高の高さ】"), "building_height");
  // Lane formcheck1: the column 「（他の建築物）」 (様式の注意 4⑲: the largest), when there is another building.
  if (others.count > 0) f.item(in(2, "（他の建築物）最高の高さ"), f.v("other_height"));
  f.field(in(1, "【ロ．階数】地上"), "building_above");
  if (others.count > 0) f.item(in(2, "（他の建築物）地上"), f.v("other_above"));
  f.field(in(1, "【ロ．階数】地下"), "building_below");
  if (others.count > 0) f.item(in(2, "（他の建築物）地下"), f.v("other_below"));
  f.item(in(1, "【ハ．構造】"), structureText(f, "structure"));
  f.boxes(in(1, "【ニ．建築基準法第56条第7項の規定による特例の適用の有無】"), {{"slant_special_yes", "有"}, {"slant_special_no", "無"}});
  f.boxes(in(1, "【ホ．適用があるときは、特例の区分】"),
          {{"slant_kind_road", "道路高さ制限不適用"}, {"slant_kind_neighbor", "隣地高さ制限不適用"}, {"slant_kind_north", "北側高さ制限不適用"}},
          f.has("check_slant_special_yes") ? Need::Required : Need::IfAny);
  f.item("【14．許可・認定等】", f.v("permissions"), Need::IfAny);
  f.item("【15．工事着手予定年月日】", f.v("date_start_date"));
  f.item("【16．工事完了予定年月日】", f.v("date_finish_date"));
  // Lane formcheck1: 「（第 回）　年　月　日（特定工程）」; both parts are asked for once one is given.
  for (int n = 1; n <= 3; ++n) {
    const std::string key = "process_" + std::to_string(n), name = f.v(key + "_name"), date = f.v("date_" + key);
    const bool any = !name.empty() || !date.empty();
    if (n > 1 && !any) continue;
    const std::string label = n == 1 ? std::string("【17．特定工程工事終了予定年月日】") : in(1, "（第" + std::to_string(n) + "回）");
    if (f.has(key + "_dated")) f.item(label, name);  // the date is in the person's words
    else f.slots(label, "（第" + std::to_string(n) + "回）" + date + "（" + name + "）", !name.empty() && !date.empty(), any,
                 any ? Need::Required : Need::IfAny);
  }
}

}  // namespace

std::vector<PermitFormFace> permitApplicationFaces(const Document& document, const std::vector<std::string>& sheetNames,
                                                   const std::string& purpose) {
  const PermitFormTransfer t = permitFormTransfer(document, true, sheetNames, purpose);
  const auto& values = t.values;
  std::map<std::string, const PermitFormTransfer::Proposal*> proposals;  // lane forms2
  for (const auto& p : t.proposals) proposals[p.valueKey] = &p;
  const auto outline = projectOutline(document);
  const auto given = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : simplified(it->second);
  };
  std::vector<PermitFormFace> out;
  const std::string a = "確認申請書", s = "建築計画概要書";
  // 第一面
  {
    Face f(a + "（第一面）", "第一面", values, &proposals);
    f.note("建築基準法第6条第1項又は第6条の2第1項の規定による確認を申請します。この申請書及び添付図書に記載の事項は、事実に相違ありません。");
    f.item("建築主事等又は指定確認検査機関", f.v("application_to"));
    f.item("申請の年月日", f.v("date_application"));
    f.item("申請者氏名", f.v("client"));
    f.item("設計者氏名", f.v("designer_name"));
    for (const char* office : {"※手数料欄", "※受付欄", "※消防関係同意欄", "※決裁欄", "※確認番号欄"}) f.item(office, {}, Need::IfAny);
    f.note("※印のある欄は記入しないでください（様式の注意 2）。");
    out.push_back(f.done());
  }
  // 第二面
  {
    Face f(a + "（第二面）", "第二面", values, &proposals);
    f.head("建築主等の概要");
    ownersAndArchitects(f, true);
    f.boxes("【7．構造計算適合性判定の申請】", {{"struct_submitted", "申請済"}, {"struct_not_yet", "未申請"}, {"struct_not_required", "申請不要"}});
    // Lane formcheck1: the 括弧 beside the box (様式の注意 3⑨・⑩).
    for (const char* state : {"submitted", "not_yet"})
      if (f.has(std::string("check_struct_") + state)) f.item(in(1, "（申請先の名称・所在地）"), f.v(std::string("struct_") + state + "_to"));
    f.boxes("【8．建築物エネルギー消費性能確保計画の提出】",
            {{"energy_submitted", "提出済"}, {"energy_not_yet", "未提出"}, {"energy_not_required", "提出不要"}});
    for (const char* state : {"submitted", "not_yet", "not_required"})
      if (f.has(std::string("check_energy_") + state))
        f.field(in(1, std::string(state) == "not_required" ? "（提出不要の理由）" : "（提出先の名称・所在地）"), std::string("energy_") + state + "_detail",
                f.has("energy_reason_needless") ? Need::IfAny : Need::Required);
    f.item("【9．備考】", f.has("project_name") ? "建築物の名称又は工事名：" + f.v("project_name") : std::string(), Need::IfAny);
    out.push_back(f.done());
  }
  // 第三面
  {
    Face f(a + "（第三面）", "第三面", values, &proposals);
    f.head("建築物及びその敷地に関する事項");
    siteAndBuilding(document, f);
    f.item("【18．その他必要な事項】", f.v("other_matters"), Need::IfAny);
    f.item("【19．備考】", {}, Need::IfAny);
    out.push_back(f.done());
  }
  // 第四面
  {
    Face f(a + "（第四面）", "第四面", values, &proposals);
    f.head("建築物別概要");
    f.item("【1．番号】", f.v("building_count"));
    f.item("【2．用途】", f.has("detail_use_code") ? "（区分 " + f.v("detail_use_code") + "）" + f.v("detail_main_use") : std::string());
    f.boxes("【3．工事種別】", {{"detail_work_new", "新築"}, {"detail_work_extension", "増築"}, {"detail_work_rebuild", "改築"},
                               {"detail_work_relocation", "移転"}, {"detail_work_use_change", "用途変更"},
                               {"detail_work_major_repair", "大規模の修繕"}, {"detail_work_major_remodel", "大規模の模様替"}});
    f.item("【4．構造】", structureText(f, "detail_structure"));
    // 5・6 (lane formcheck1) and 7 (lane forms2): the person's choice, else the 案 of the inputs where they say it.
    f.boxes("【5．主要構造部】",
            {{"main_structure_fireproof", "耐火構造（防火上及び避難上支障がない主要構造部を有しない場合）"}, {"main_structure_fireproof_part", "耐火構造（防火上及び避難上支障がない主要構造部を有する場合）"},
             {"main_structure_r108_4", "建築基準法施行令第108条の4第1項第1号イ及びロに掲げる基準に適合する構造"}, {"main_structure_quasi", "準耐火構造"},
             {"main_structure_ro1", "準耐火構造と同等の準耐火性能を有する構造（ロ―1）"}, {"main_structure_ro2", "準耐火構造と同等の準耐火性能を有する構造（ロ―2）"}, {"main_structure_other", "その他"}});
    f.boxes("【6．建築基準法第21条及び第27条の規定の適用】",
            {{"article21_27_r109_5", "建築基準法施行令第109条の5第1号に掲げる基準に適合する構造"}, {"article21_27_proviso21", "建築基準法第21条第1項ただし書に該当する建築物"},
             {"article21_27_r109_7", "建築基準法施行令第109条の7第1項第1号に掲げる基準に適合する構造"}, {"article21_27_r110", "建築基準法施行令第110条第1号に掲げる基準に適合する構造"},
             {"article21_27_other", "その他"}, {"article21_27_not_applicable", "建築基準法第21条又は第27条の規定の適用を受けない"}});
    f.boxes("【7．建築基準法第61条の規定の適用】",
            {{"article61_fireproof", "耐火建築物"}, {"article61_fire_prevention", "延焼防止建築物"}, {"article61_quasi_fireproof", "準耐火建築物"},
             {"article61_quasi_fire_prevention", "準延焼防止建築物"}, {"article61_other", "その他"},
             {"article61_not_applicable", "建築基準法第61条の規定の適用を受けない"}});
    f.head("【8．階数】");
    f.field(in(1, "【イ．地階を除く階数】"), "building_above");
    f.field(in(1, "【ロ．地階の階数】"), "building_below");
    f.item(in(1, "【ハ．昇降機塔等の階の数】"), f.v("rooftop_storeys"), Need::IfAny);
    f.item(in(1, "【ニ．地階の倉庫等の階の数】"), f.v("cellar_storeys"), Need::IfAny);
    f.head("【9．高さ】");
    f.field(in(1, "【イ．最高の高さ】"), "building_height");
    f.field(in(1, "【ロ．最高の軒の高さ】"), "building_eaves");
    // 10: the kinds of equipment the set's sheets draw and list (lane auditfix2: buildingServices).
    f.item("【10．建築設備の種類】", f.v("services"));
    f.head("【11．確認の特例】");
    f.boxes(in(1, "【イ．建築基準法第6条の3第1項ただし書又は同法第18条第5項ただし書の規定による審査の特例の適用の有無】"),
            {{"exception_yes", "有"}, {"exception_no", "無"}});
    f.item(in(1, "【ロ．適用があるときは、特例の区分】"), {}, Need::IfAny);
    f.boxes(in(1, "【ハ．建築基準法第6条の4第1項の規定による確認の特例の適用の有無】"), {{"article6_4_yes", "有"}, {"article6_4_no", "無"}});
    // Lane formcheck1 (様式の注意 5⑬〜⑮): ニ with the 特例; ホ of 令第10条第1号・第2号; ヘ of its 第1号; ト of the 認証型式部材等.
    const auto* itemProposal = proposals.count("article6_4_item") ? proposals.at("article6_4_item") : nullptr;
    const bool special = f.has("check_article6_4_yes") || proposals.count("check_article6_4_yes") > 0;
    const std::string item10 = f.has("article6_4_item") ? f.v("article6_4_item") : itemProposal ? itemProposal->value : std::string();
    f.field(in(1, "【ニ．建築基準法施行令第10条各号に掲げる建築物の区分】第　号"), "article6_4_item", special ? Need::Required : Need::IfAny);
    f.item(in(1, "【ホ．認定型式の認定番号】"), f.v("type_approval"), item10 == "1" || item10 == "2" ? Need::Required : Need::IfAny);
    f.boxes(in(1, "【ヘ．適合する一連の規定の区分】"),
            {{"type_rules_i", "建築基準法施行令第136条の2の11第1号イ"}, {"type_rules_ro", "建築基準法施行令第136条の2の11第1号ロ"},
             {"type_rules_ha", "建築基準法施行令第136条の2の11第1号ハ"}},
            item10 == "1" ? Need::Required : Need::IfAny);
    f.item(in(1, "【ト．認証型式部材等認証番号】"), f.v("certified_parts"), Need::IfAny);
    f.head("【12．床面積】");
    for (int i = 0; i < 6; ++i) {
      const std::string key = "detail_floor_" + std::to_string(i);
      if (!f.has(key) && i > 0) continue;
      f.item(in(1, i == 0 ? "【イ．階別】" : "") + (f.has(key + "_number") ? "（" + f.v(key + "_number") + "階）" : std::string()),
             f.has(key) ? "（申請部分）" + f.v(key) + "　（合計）" + f.v(key) : std::string());
    }
    f.item(in(1, "【ロ．合計】"), f.has("detail_floor_total") ? "（申請部分）" + f.v("detail_floor_total") + "　（合計）" + f.v("detail_floor_total") : std::string());
    // 13〜15: the 屋根・外壁・軒裏 as chosen for the fire rules (構造の仕様（防火）): the construction's words (permitFormTransfer).
    f.item("【13．屋根】", f.v("roof_spec"));
    f.item("【14．外壁】", f.v("wall_spec"));
    f.item("【15．軒裏】", f.v("eave_spec"));
    f.field("【16．居室の床の高さ】", "floor_height");
    f.field("【17．便所の種類】", "toilet_kind");
    f.item("【18．その他必要な事項】", f.v("building_matters"), Need::IfAny);
    f.item("【19．備考】", f.v("building_remarks"), Need::IfAny);
    out.push_back(f.done());
  }
  // 第五面 (one per storey, lowest first: docs/294)
  if (t.storeys.empty()) {
    Face f(a + "（第五面）", "第五面", values, &proposals);
    f.head("建築物の階別概要");
    f.item("【1．番号】", {});
    f.item("【2．階】", {});
    f.note("階名・階数・面積を照合できないので、階ごとの値を出していません（計画概要の地上階数・地下階数と、面積の表の階）。");
    out.push_back(f.done());
  }
  for (const auto& storey : t.storeys) {
    const auto floor = storey.count("fifth_floor") ? storey.at("fifth_floor") : std::string();
    Face f(a + "（第五面・" + floor + "）", "第五面（" + floor + "）", storey, &proposals);
    f.head("建築物の階別概要");
    f.item("【1．番号】", f.v("fifth_number"));
    f.item("【2．階】", f.v("fifth_floor"));
    f.item("【3．柱の小径】", f.v("fifth_column"));
    f.item("【4．横架材間の垂直距離】", f.v("fifth_clear"));
    if (f.has("fifth_clear_note")) f.note("3・4 欄：" + f.v("fifth_clear_note") + "。");
    f.item("【5．階の高さ】", f.v("fifth_storey_height"));
    f.head("【6．天井】");
    f.item(in(1, "【イ．居室の天井の高さ】"), f.v("fifth_ceiling"));
    f.boxes(in(1, "【ロ．建築基準法施行令第39条第3項に規定する特定天井】"), {{"special_ceiling_yes", "有"}, {"special_ceiling_no", "無"}});
    f.head("【7．用途別床面積】（用途の区分）（具体的な用途の名称）（床面積）");
    const char* marks[] = {"【イ．】", "【ロ．】", "【ハ．】", "【ニ．】", "【ホ．】", "【ヘ．】"};
    for (int k = 0; k < 6; ++k) {
      const std::string suffix = k == 0 ? std::string() : "_" + std::to_string(k);
      if (k > 0 && !f.has("fifth_use_code" + suffix)) continue;
      f.item(in(1, marks[k]), f.has("fifth_use_code" + suffix) ? "（" + f.v("fifth_use_code" + suffix) + "）（" + f.v("fifth_use_name" + suffix) +
                                                                     "）（" + f.v("fifth_use_area" + suffix) + "）"
                                                               : std::string());
    }
    if (f.has("fifth_use_rest")) f.note("要確認：7 欄に、用途が未入力の部分 " + f.v("fifth_use_rest") + " が入っていません（計画概要の主要用途と、その区分を入れます）。");
    f.item("【8．その他必要な事項】", f.v("storey_matters"), Need::IfAny);
    f.item("【9．備考】", {}, Need::IfAny);
    out.push_back(f.done());
  }
  // 第六面
  {
    Face f(a + "（第六面）", "第六面", values, &proposals);
    f.head("建築物独立部分別概要");
    f.item(in(1, "【1．番号】"), f.v("building_count"));
    // Lane formcheck1 (様式の注意 7③・④): 2・3 欄 need not be written of one building: written when known, never 未入力.
    f.item(in(1, "【2．延べ面積】"), f.v("floor_area"), Need::IfAny);
    f.head(in(1, "【3．建築物の高さ等】"));
    f.field(in(2, "【イ．最高の高さ】"), "building_height", Need::IfAny);
    f.field(in(2, "【ロ．最高の軒の高さ】"), "building_eaves", Need::IfAny);
    f.slots(in(2, "【ハ．階数】"), "地上（" + f.v("building_above") + "）　地下（" + f.v("building_below") + "）",
            f.has("building_above") && f.has("building_below"), f.has("building_above") || f.has("building_below"), Need::IfAny);
    f.item(in(2, "【ニ．構造】"), structureText(f, "structure"), Need::IfAny);
    // 4〜7: of a building whose structure is worked out by 構造計算 (計画概要の「構造の確かめ方」). 4: the 特定構造計算基準 of 法第6条の3
    // 第1項: 法第20条第1項第2号イ's 方法 (令第81条第2項) or a 大臣認定 program (第2号イ・第3号イ).
    const Need calculation = given("structural_method") == "calculation" ? Need::Required : Need::IfAny;
    const bool ofStandard = f.has("check_calc_r81_2_1_i") || f.has("check_calc_r81_2_1_ro") || f.has("check_calc_r81_2_2_i") ||
                            f.has("check_calc_program_certified");
    f.boxes(in(1, "【4．特定構造計算基準又は特定増改築構造計算基準の別】"),
            {{"calc_standard_special", "特定構造計算基準"}, {"calc_standard_special_extension", "特定増改築構造計算基準"}}, ofStandard ? Need::Required : Need::IfAny);
    f.boxes(in(1, "【5．構造計算の区分】"),
            {{"calc_r81_1", "建築基準法施行令第81条第1項各号に掲げる基準に従つた構造計算"}, {"calc_r81_2_1_i", "建築基準法施行令第81条第2項第1号イに掲げる構造計算"},
             {"calc_r81_2_1_ro", "建築基準法施行令第81条第2項第1号ロに掲げる構造計算"}, {"calc_r81_2_2_i", "建築基準法施行令第81条第2項第2号イに掲げる構造計算"},
             {"calc_r81_3", "建築基準法施行令第81条第3項に掲げる構造計算"}},
            calculation);
    f.head(in(1, "【6．構造計算に用いたプログラム】"));
    f.item(in(2, "【イ．名称】"), f.v("calc_program"), calculation);
    const bool noProgram = saidNone(f.v("calc_program"));  // worked out by hand: no 区分 to choose
    f.boxes(in(2, "【ロ．区分】"),
            {{"calc_program_certified", "建築基準法第20条第1項第2号イ又は第3号イの認定を受けたプログラム"}, {"calc_program_other", "その他のプログラム"}},
            noProgram ? Need::IfAny : calculation);
    if (f.has("check_calc_program_certified")) f.item(in(2, "（大臣認定番号）"), f.v("calc_program_number"));
    f.item(in(1, "【7．建築基準法施行令第137条の2各号に定める基準の区分】"), {}, Need::IfAny);
    f.item(in(1, "【8．備考】"), {}, Need::IfAny);
    if (calculation == Need::IfAny) f.note("4〜6 欄は構造計算で安全性を確かめた建築物の欄です（計画概要の「構造の確かめ方」が構造計算の時に記入）。");
    out.push_back(f.done());
  }
  // 建築計画概要書 第一面・第二面
  {
    Face f(s + "（第一面）", "概要書 第一面", values, &proposals);
    f.head("建築主等の概要");
    ownersAndArchitects(f, false);
    f.item("【7．備考】", {}, Need::IfAny);
    out.push_back(f.done());
  }
  {
    Face f(s + "（第二面）", "概要書 第二面", values, &proposals);
    f.head("建築物及びその敷地に関する事項");
    siteAndBuilding(document, f);
    f.boxes("【18．建築基準法第12条第1項の規定による調査の要否】", {{"survey_required", "要"}, {"survey_not_required", "否"}});
    f.boxes("【19．建築基準法第12条第3項の規定による検査を要する防火設備の有無】", {{"fire_equipment_yes", "有"}, {"fire_equipment_no", "無"}});
    f.item("【20．その他必要な事項】", f.v("other_matters"), Need::IfAny);
    out.push_back(f.done());
  }
  return out;
}

}  // namespace sbr::doc
