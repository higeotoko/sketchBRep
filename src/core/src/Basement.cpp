// A4-4 (docs/lanes/basement.md): basements against the ground or its parts, and 法52条3項's limit from the uses.
#include "sbr/doc/Basement.h"

#include "sbr/doc/CeilingHeight.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"  // docs/lanes/rules-fire.md
#include "sbr/doc/Schedules.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sbr::doc {
namespace {

constexpr double kEps = 1e-6;

std::string mm(double v) {
  const long long r = std::llround(v);
  return std::to_string(r);
}
std::string signedMm(double v) {
  const long long r = std::llround(v);
  return (r > 0 ? "+" : r < 0 ? "−" : "±") + std::to_string(r < 0 ? -r : r);
}
std::string m2(double areaMm2) {
  char buffer[32];
  std::snprintf(buffer, sizeof buffer, "%.2f", areaMm2 / 1e6);
  return buffer;
}
bool has(const std::string& text, const char* word) { return text.find(word) != std::string::npos; }

BasementAgainst against(const BasementGround& g, const FloorLevel& level, double ceiling, std::optional<double> top) {
  BasementAgainst a;
  a.ground = g.name;
  a.groundZ = g.z;
  a.depth = g.z - level.elevation;
  a.ceilingAbove = level.elevation + ceiling - g.z;
  a.basement = ceiling > 0.0 && level.elevation < g.z - kEps && a.depth >= ceiling / 3.0 - kEps;
  a.lowCeiling = a.basement && a.ceilingAbove <= 1000.0 + kEps;
  if (top) a.topAbove = *top - g.z;
  return a;
}

}  // namespace

BasementGrounds basementGrounds(const Document& document) {
  BasementGrounds out;
  const GroundLevelStudy study = groundLevelStudy(document);
  if (study.zoned()) {
    const bool allZ = std::all_of(study.zones.begin(), study.zones.end(), [](const GroundZoneResult& z) { return z.levelZ.has_value(); });
    if (study.state == "区分ごとに算出" && allZ) {
      for (const GroundZoneResult& z : study.zones) out.grounds.push_back({z.name, *z.levelZ});
      out.zoned = true;
      out.source = "地盤面算出表の区分ごとの地盤面（法52条4項・令2条2項。基準点のモデル高さ Z から）";
      return out;
    }
    out.problem = study.state == "区分ごとに算出"
                      ? "区分ごとの地盤面はあるが、基準点のモデル高さ Z が未入力なので、階の高さと比べられない（接地外周・高さの画面で入れる）"
                      : "地盤面の区分が「" + study.state + "」なので使っていない";
  } else if (study.state == "区分を確認" || study.state == "区分が必要") {
    out.problem = "地盤面算出表が「" + study.state + "」" + (study.problem.empty() ? std::string() : "（" + study.problem + "）");
  }
  // Lane tablefix 6: one 地盤面 calculated (the difference within 3 m), in the model's heights: that one, the same the
  // 平均地盤面 of the sections and the 地盤面算出表 are; the GL's level only without it.
  if (study.state == "算出") {
    if (study.levelZ) {
      out.grounds = {{"地盤面", *study.levelZ}};
      out.calculated = true;
      out.source = "地盤面算出表の地盤面（基準点のモデル高さ Z から）";
      return out;
    }
    out.problem = "地盤面算出表の地盤面はあるが、基準点のモデル高さ Z が未入力なので、階の高さと比べられない（接地外周・高さの画面で入れる。"
                  "レベル「GL」の高さで見た）";
  }
  for (const FloorLevel& l : document.settings().levels)
    if (isGroundLevelName(l.name)) {
      out.grounds = {{"GL", l.elevation}};
      out.source = "レベル「GL」の高さ";
    }
  return out;
}

BasementJudgement judgeBasement(const BasementGrounds& grounds, const FloorLevel& level, double ceiling, std::optional<double> top) {
  BasementJudgement j;
  j.designation = level.basement;
  j.zone = level.groundZone;
  bool attention = false;
  std::vector<const BasementGround*> chosen;
  if (!level.groundZone.empty() && grounds.zoned) {
    for (const BasementGround& g : grounds.grounds)
      if (g.name == level.groundZone) chosen.push_back(&g);
    if (chosen.empty()) {
      j.reasons.push_back("指定した区分「" + level.groundZone + "」が地盤面の区分に無い（全部の区分で見た）");
      attention = true;
    }
  }
  if (chosen.empty())
    for (const BasementGround& g : grounds.grounds) chosen.push_back(&g);
  for (const BasementGround* g : chosen) j.against.push_back(against(*g, level, ceiling, top));
  if (level.basement == "no") {
    j.state = "地階でない";
    if (!j.against.empty()) j.used = j.against.front();
    for (const BasementAgainst& a : j.against)
      if (a.basement) {
        j.reasons.push_back("数字では地階だが、設計者の指定で地階としない（延べ面積・建築面積・階数は大きい側）");
        break;
      }
    return j;
  }
  if (grounds.grounds.empty()) {
    j.reasons.push_back("地盤面が分からない（「GL」という名前のレベルも、区分ごとの地盤面も無い）");
    if (level.basement == "yes") j.state = "要確認";
    return j;
  }
  if (ceiling <= 0.0) {
    j.reasons.push_back("天井の高さが分からない（室の天井高も、上のレベルも無い）");
    if (level.basement == "yes") j.state = "要確認";
    return j;
  }
  // The lowest ground: the side less likely to be a basement (docs/166: never toward a smaller area).
  const auto lowest = std::min_element(j.against.begin(), j.against.end(),
                                        [](const BasementAgainst& a, const BasementAgainst& b) { return a.groundZ < b.groundZ; });
  j.used = *lowest;
  j.basement = lowest->basement;
  j.lowCeiling = lowest->lowCeiling;
  j.lowTop = lowest->basement && lowest->topAbove && *lowest->topAbove <= 1000.0 + kEps;
  if (j.against.size() > 1) {
    bool differ = false;
    for (const BasementAgainst& a : j.against) {
      const bool lowTop = a.basement && a.topAbove && *a.topAbove <= 1000.0 + kEps;
      differ |= a.basement != j.basement || a.lowCeiling != j.lowCeiling || lowTop != j.lowTop;
    }
    if (differ) {
      j.reasons.push_back("区分によって判定が違うので、いちばん低い地盤面（" + lowest->ground +
                          "）で判定した。この階を測る区分を「地階の判定」で選びます");
      attention = true;
    }
  }
  if (level.basement == "yes" && !j.basement) {
    j.reasons.push_back("地階と指定したが、数字では地階でない（地階として扱っていない）");
    attention = true;
  }
  j.state = attention ? "要確認" : j.basement ? "地階" : "地階でない";
  return j;
}

std::string basementNumbers(const std::string& level, double ceiling, const BasementJudgement& j) {
  std::string out = level + "：";
  if (!j.used) {
    out += j.state;
    for (const std::string& r : j.reasons) out += "（" + r + "）";
    return out + "。";
  }
  const BasementAgainst& a = *j.used;
  out += "天井高 " + mm(ceiling) + "、地盤面（" + a.ground + " Z " + mm(a.groundZ) + "）";
  if (a.depth > kEps)
    out += "から床まで " + mm(a.depth) + "（天井高の 1/3 = " + mm(ceiling / 3.0) + (a.basement ? " 以上 → 地階" : " 未満 → 地階でない") + "）";
  else
    out += "より床が " + signedMm(-a.depth) + "（地盤面下でない → 地階でない）";
  if (a.basement) {
    out += "、天井は地盤面から " + signedMm(a.ceilingAbove) + (a.lowCeiling ? "（1 m 以下 → 法52条3項の対象）" : "（1 m を超える → 法52条3項の対象外）");
    if (a.topAbove) out += "、上の端は地盤面から " + signedMm(*a.topAbove);
  }
  if (j.against.size() > 1) {
    out += "。区分ごと：";
    bool first = true;
    for (const BasementAgainst& b : j.against) {
      out += (first ? "" : "・") + b.ground + " 床まで " + mm(b.depth) + (b.basement ? " 地階" : " 地階でない");
      first = false;
    }
  }
  out += "。判定：" + j.state;
  if (j.designation == "yes") out += "（地階と指定）";
  if (j.designation == "no") out += "（地階でないと指定）";
  for (const std::string& r : j.reasons) out += "。" + r;
  return out + "。";
}

std::string dwellingUseKind(const std::string& use) {
  if (use.empty()) return "";
  if (has(use, "老人ホーム") || has(use, "福祉ホーム")) return "老人ホーム等";
  // 「その他これらに類するもの」: the text names none; a use that may be one is asked about, taken as not.
  for (const char* w : {"寄宿舎", "下宿", "グループホーム", "高齢者", "障害", "福祉", "児童"})
    if (has(use, w)) return "類する";
  if (has(use, "住宅") || has(use, "長屋")) return "住宅";
  return "以外";
}

DwellingShare dwellingShare(const Document& document, const std::vector<RoomRow>& rooms, double legalTotal) {
  DwellingShare out;
  const auto outline = projectOutline(document);
  if (const auto it = outline.find("main_use"); it != outline.end()) out.mainUse = it->second;
  out.mainKind = dwellingUseKind(out.mainUse);
  const bool mainDwelling = out.mainKind == "住宅" || out.mainKind == "老人ホーム等";
  double sixth = 0.0, other = 0.0, ownDwelling = 0.0;
  int otherRooms = 0;
  bool anyNamed = false;
  for (const RoomRow& r : rooms) {
    if (!r.counted) continue;
    // 法52条6項各号 (the lift's shaft, the shared halls and stairs): out of 住宅等 (「第六項各号に掲げる建築物の部分を除く」).
    if (r.ratioPart == "elevator" || r.ratioPart == "common_hall") {
      sixth += r.centreArea;
      continue;
    }
    const std::string kind = dwellingUseKind(r.useName.empty() ? out.mainUse : r.useName);
    if (!r.useName.empty()) anyNamed = true;
    if (kind == "住宅" || kind == "老人ホーム等") {
      if (!r.useName.empty()) ownDwelling += r.centreArea;
      continue;
    }
    if (kind == "類する") out.similar.push_back(r.name + "（" + (r.useName.empty() ? out.mainUse : r.useName) + "）");
    if (!kind.empty()) other += r.centreArea, ++otherRooms;
  }
  if (out.mainUse.empty() && !anyNamed) {
    out.notes.push_back("主要用途が未入力なので、住宅等の部分の床面積は未評価（計画概要の主要用途を入れます）。");
    return out;
  }
  out.state = "算出";
  if (mainDwelling) {
    out.area = std::max(0.0, legalTotal - other - sixth);
    out.notes.push_back("住宅等の部分の床面積：延べ面積 " + m2(legalTotal) + " ㎡ から" + (otherRooms > 0 ? "住宅等でない用途の室 " + std::to_string(otherRooms) + " 室" : std::string()) +
                        (otherRooms > 0 && sixth > 0 ? "と" : "") + (sixth > 0 ? "第6項各号の部分" : "") +
                        (otherRooms > 0 || sixth > 0 ? "（壁芯）を引いた" : "そのまま（主要用途「" + out.mainUse + "」）") + "。");
  } else {
    out.area = ownDwelling;
    out.notes.push_back("住宅等の部分の床面積：主要用途「" + out.mainUse + "」は住宅等でないので、室の用途が住宅等の室（壁芯）の合計。");
  }
  out.limit = out.area / 3.0;
  if (!out.similar.empty()) {
    std::string names;
    for (const std::string& n : out.similar) names += (names.empty() ? "" : "・") + n;
    out.notes.push_back("要確認：" + names + " は「老人ホーム、福祉ホームその他これらに類するもの」に当たるかを本文から決められないので、住宅等に入れていない（限度は小さい側）。");
  }
  return out;
}

namespace {
std::vector<ObjectId> unmarkedIn(const AreaTable& areas, const std::vector<RoomRow>& rooms) {
  std::vector<ObjectId> out;
  for (const AreaRow& storey : areas.rows) {
    if (!storey.enclosedKnown || !storey.basement || !storey.judgement.used) continue;
    for (const RoomRow& r : rooms) {
      if (!r.counted || r.level != storey.level || !r.ratioPart.empty()) continue;
      const std::string kind = dwellingUseKind(r.useName.empty() ? areas.dwelling.mainUse : r.useName);
      if (kind != "住宅" && kind != "老人ホーム等") continue;
      const double ceiling = r.ceilingHeight > 0.0 ? ceilingUndersideZ(0.0, r.floorOffset, r.ceilingHeight) : storey.ceiling;
      if (ceiling > 0.0 && storey.elevation + ceiling <= storey.judgement.used->groundZ + 1000.0 + kEps) out.push_back(r.id);
    }
  }
  return out;
}
}  // namespace

std::vector<ObjectId> unmarkedBasementDwellings(const Document& document) {
  return unmarkedIn(areaTable(document), roomSchedule(document).rows);
}

void addPermitBasementCheck(const Document& document, std::vector<PermitCheck>& out) {
  const AreaTable areas = areaTable(document);
  const auto rooms = roomSchedule(document).rows;
  bool marked = false;
  for (const RoomRow& r : rooms) marked |= r.ratioPart == "basement_dwelling";
  std::vector<const AreaRow*> shown;
  bool attention = false;
  for (const AreaRow& r : areas.rows) {
    if (!r.enclosedKnown) continue;
    bool under = !r.judgement.designation.empty();
    for (const BasementAgainst& a : r.judgement.against) under |= a.depth > kEps;
    if (!under) continue;
    shown.push_back(&r);
    attention |= r.judgement.attention();
  }
  if (shown.empty() && !marked) return;
  std::string details;
  if (areas.grounds.grounds.empty())
    details += "地盤面：分からない（「GL」という名前のレベルも、区分ごとの地盤面も無い）。地階の判定は未評価。";
  else
    details += "地盤面：" + areas.grounds.source + "。";
  if (!areas.grounds.problem.empty()) details += "\n地盤面の区分：" + areas.grounds.problem + "。";
  for (const AreaRow* r : shown) details += "\n" + basementNumbers(r->level, r->ceiling, r->judgement);
  const std::vector<ObjectId> unmarked = unmarkedIn(areas, rooms);
  if (!unmarked.empty()) {
    details += "\n地階で天井が地盤面から 1 m 以下の住宅等の室 " + std::to_string(unmarked.size()) +
               " 室に「地階の住宅等」が付いていないので、容積率の算定の延べ面積に入れている（法52条3項は算入しないとする。付けると限度まで引きます）。";
    attention = true;
  }
  if (marked || !unmarked.empty()) {
    if (areas.dwelling.state == "算出") {
      details += "\n住宅等の部分の床面積 " + m2(areas.dwelling.area) + " ㎡、限度（1/3） " + m2(areas.dwelling.limit) + " ㎡（主要用途「" +
                 areas.dwelling.mainUse + "」と室の用途から）。";
      if (!areas.dwelling.similar.empty()) attention = true;
    } else {
      details += "\n地階の住宅等の限度は未評価：計画概要の主要用途が未入力。";
      attention = true;
    }
    for (const std::string& n : areas.dwelling.notes) details += "\n" + n;
  }
  // docs/lanes/rules-fire.md (A4-4): the region's 法52条5項 ordinance, whether it applies.
  const BasementOrdinance ordinance = basementOrdinance(document);
  details += "\n" + ordinance.text;
  attention |= ordinance.attention;
  details += "\n入力：ツール › 地階の判定…（階ごとに、地階の指定と測る地盤面の区分）。AI は set_level_basement。根拠：" + std::string(kBasementLaw) + "。";
  std::string state = attention ? "要確認" : areas.grounds.grounds.empty() ? "未評価" : "参考値";
  out.push_back({kBasementCheckItem, state, details, unmarked, attention});
}

Status setLevelBasement(Modeler& modeler, const std::string& level, const std::string& basement, const std::string& groundZone) {
  std::vector<FloorLevel> levels = modeler.levels();
  const auto it = std::find_if(levels.begin(), levels.end(), [&](const FloorLevel& l) { return l.id == level || l.name == level; });
  if (it == levels.end()) return Status::failure("No level '" + level + "'");
  if (basement != "" && basement != "yes" && basement != "no") return Status::failure("basement is \"\", \"yes\" or \"no\"");
  if (!groundZone.empty()) {
    const auto& site = modeler.document().settings().siteBoundary;
    bool found = false;
    if (site && site->ground)
      for (const SiteGroundZone& z : site->ground->zones) found |= z.name == groundZone;
    if (!found) return Status::failure("No part of the ground named '" + groundZone + "' (set_ground_zones)");
  }
  it->basement = basement;
  it->groundZone = groundZone;
  return modeler.setLevels(levels);
}

}  // namespace sbr::doc
