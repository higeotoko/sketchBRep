// docs/lanes/height2.md (A4-3 の (1)): is the building under the 日影規制 (法56条の2) at all? See ShadowRegulation.h.
#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/doc/ShadowRegulation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/WallTypes.h"  // lane drawreview6
#include "sbr/LimitText.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/Zoning.h"  // lane twozones1

namespace sbr::doc {
ShadowInputWords shadowInputWords(const std::string& key) {
  if (key == "tokyu_toyoko_side")  // 川崎市建築基準条例 第7条, 施行細則 第23条: the middle of the tracks
    return {"東急東横線の軌道の中心から見て、敷地が以西か以東か", {{"west", "以西"}, {"east", "以東"}}};
  return {"地域の入力「" + key + "」", {}};
}
namespace {

using json = nlohmann::json;

std::string metres(double mm, int digits = 2) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, mm / 1000.0);
  return b;
}
std::string plain(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.2f", v);
  std::string t = b;
  t.erase(t.find_last_not_of('0') + 1);
  if (!t.empty() && t.back() == '.') t.pop_back();
  return t;
}
const char* itemName(int item) {
  static const char* names[] = {"", "（一）", "（二）", "（三）"};
  return item >= 1 && item <= 3 ? names[item] : "（号未定）";
}
std::string zoneLabel(const std::string& zone) {
  for (const auto& [code, name] : heightZoneChoices())
    if (code == zone) return name;
  return zone;
}

// 別表第四 (い): the 項 of a zone (1: 低層・田園住居, 2: 中高層住居専用, 3: 住居・近商・準工, 4: 指定なし, 0: none).
int itemRowOf(const std::string& zone) {
  if (zone == "low_1" || zone == "low_2" || zone == "rural_residential") return 1;
  if (zone == "mid_high_1" || zone == "mid_high_2") return 2;
  if (zone == "residential_1" || zone == "residential_2" || zone == "quasi_residential" ||
      zone == "neighborhood_commercial" || zone == "quasi_industrial")
    return 3;
  if (zone == "none") return 4;
  return 0;  // commercial, industrial, exclusive_industrial: not in 別表第四
}

const Object* siteOutline(const Document& document) {
  const auto& site = document.settings().siteBoundary;
  return site ? document.find(site->outline) : nullptr;
}

bool containsText(const std::vector<std::string>& list, const std::string& v) {
  return list.empty() || std::find(list.begin(), list.end(), v) != list.end();
}
bool containsInt(const std::vector<int>& list, int v) {
  return list.empty() || std::find(list.begin(), list.end(), v) != list.end();
}
// lawsafe1: what the 「対象区域から除く」 answer was given for (the region and the zone): another site's or zone's is not kept.
std::string excludedKey(const Document& document) {
  const Region* region = regionOf(document);
  return (region ? region->id : std::string()) + "/" + siteHeightConditions(document).zone;
}
// 「道の区域」 (法第56条の2第1項・別表第四（に）): 北海道's own data and its municipalities' (their ids: jp-01, jp-01xxx).
bool inHokkaido(const Region& region) { return region.id == "jp-01" || region.id.rfind("jp-01", 0) == 0; }

}  // namespace

std::string shadowHoursText(const std::string& zone, int item, bool hokkaido) {
  const int row = itemRowOf(zone);
  if (row == 0 || item < 1 || item > 3) return {};
  // 別表第四 (に): (一)(二)(三) for 一・二・四の項, (一)(二) for 三の項; hours 5 m 超 10 m 以内 / 10 m 超.
  static const double common[3][2] = {{3, 2}, {4, 2.5}, {5, 3}};
  static const double third[2][2] = {{4, 2.5}, {5, 3}};
  // Lane lawaudit1: 「道の区域内にあつては」 the hours of the row above, measured from 9 to 15 o'clock (法第56条の2第1項).
  static const double northCommon[3][2] = {{2, 1.5}, {3, 2}, {4, 2.5}};
  static const double northThird[2][2] = {{3, 2}, {4, 2.5}};
  if (row == 3 && item == 3) return {};
  const double* h = hokkaido ? (row == 3 ? northThird[item - 1] : northCommon[item - 1]) : (row == 3 ? third[item - 1] : common[item - 1]);
  return "敷地境界線から 5 m 超 10 m 以内 " + plain(h[0]) + " 時間、10 m 超 " + plain(h[1]) + " 時間（冬至日の真太陽時 " + (hokkaido ? "9〜15" : "8〜16") + " 時" + (hokkaido ? "、道の区域" : "") + "）";
}

ShadowConditions shadowConditions(const Document& document) {
  ShadowConditions c;
  const Object* outline = siteOutline(document);
  if (!outline) return c;
  const auto it = outline->attributes.find("shadow_conditions");
  if (it == outline->attributes.end()) return c;
  const json j = json::parse(it->second, nullptr, false);
  if (!j.is_object()) return c;
  c.farPercent = j.value("far", 0);
  c.excluded = j.value("excluded", std::string());
  if (j.contains("excluded_for") && j.value("excluded_for", std::string()) != excludedKey(document)) c.excluded.clear();  // lawsafe1
  c.source = j.value("source", std::string());
  const Region* region = ordinanceRegionOf(document);  // lane mcpaudit2: as setShadowConditions (a prefecture's too)
  for (const char* key : {"areas", "inputs"}) {
    const bool areas = std::string(key) == "areas";
    // lawsafe1: an answer the site's region (now) does not ask for is dropped: it is another's, and setShadowConditions refused it.
    const auto asked = [&](const std::string& k) {
      if (!region) return false;
      if (!areas) return std::find(region->shadow.inputs.begin(), region->shadow.inputs.end(), k) != region->shadow.inputs.end();
      return std::any_of(region->shadow.exceptions.begin(), region->shadow.exceptions.end(),
                         [&](const RegionShadowException& e) { return e.article == k; });
    };
    const json m = j.value(key, json::object());  // kept: items() of a temporary dangles
    for (const auto& [k, v] : m.items())
      if (v.is_string() && asked(k)) (areas ? c.areas : c.inputs)[k] = v.get<std::string>();
  }
  return c;
}

Status setShadowConditions(Modeler& modeler, const ShadowConditions& c) {
  const Document& document = modeler.document();
  const Object* outline = siteOutline(document);
  if (!outline) return Status::failure("先に敷地境界を登録します");
  if (outline->locked) return Status::failure("The object is locked");
  if (c.farPercent < 0 || c.farPercent > 2000) return Status::failure("容積率は 0（未入力）〜2000 % で入れます");
  const auto answer = [](const std::string& a) { return a.empty() || a == "yes" || a == "no"; };
  if (!answer(c.excluded)) return Status::failure("excluded は \"\"・\"yes\"・\"no\" です");
  const Region* region = ordinanceRegionOf(document);
  for (const auto& [article, a] : c.areas) {
    if (!answer(a)) return Status::failure("areas の答えは \"\"・\"yes\"・\"no\" です（" + article + "）");
    const bool known = region && std::any_of(region->shadow.exceptions.begin(), region->shadow.exceptions.end(),
                                             [&](const RegionShadowException& e) { return e.article == article; });
    if (!known) return Status::failure("敷地の地域の日影規制の例外に「" + article + "」がありません（shadow_regulation の candidates）");
  }
  for (const auto& [key, v] : c.inputs) {
    const bool known = region && std::find(region->shadow.inputs.begin(), region->shadow.inputs.end(), key) != region->shadow.inputs.end();
    if (!known) return Status::failure("敷地の地域の日影規制に入力「" + key + "」はありません");
    (void)v;
  }
  if (c.source.size() > 300 || c.source.find('\n') != std::string::npos) return Status::failure("確認資料は 1 行、100 字までです");
  if (shadowConditions(document) == c) return Status::success();
  json j = json::object();
  if (c.farPercent > 0) j["far"] = c.farPercent;
  if (!c.excluded.empty()) j["excluded"] = c.excluded, j["excluded_for"] = excludedKey(document);
  json areas = json::object(), inputs = json::object();
  for (const auto& [k, v] : c.areas)
    if (!v.empty()) areas[k] = v;
  for (const auto& [k, v] : c.inputs)
    if (!v.empty()) inputs[k] = v;
  if (!areas.empty()) j["areas"] = areas;
  if (!inputs.empty()) j["inputs"] = inputs;
  if (!c.source.empty()) j["source"] = c.source;
  return modeler.setAttribute({outline->id}, "shadow_conditions", j.empty() ? std::string() : j.dump());
}

static ShadowMeasure shadowMeasureMade(const Document& document);
ShadowMeasure shadowMeasure(const Document& document) {  // lane blankwalk2: asked for several times in a stage
  return document.keptButDevices<ShadowMeasure>("shadow_measure", [&] { return shadowMeasureMade(document); });
}
static ShadowMeasure shadowMeasureMade(const Document& document) {
  ShadowMeasure m;
  // The 地盤面 (令2条2項): the study's when worked out; with parts over 3 m, the lowest part's (the heights come out
  // largest: on the safe side, said); else the level named GL.
  const GroundLevelStudy ground = groundLevelStudy(document);
  std::optional<double> groundZ;
  if (ground.state == "算出" && ground.levelZ) {
    groundZ = *ground.levelZ;
    m.groundName = "地盤面（算出）";
  } else if (ground.zoned()) {
    bool lowest = false;  // lawsafe1: a part over 3 m has no 地盤面 of its own: from its lowest point, not left out
    for (const auto& z : ground.zones) {
      std::optional<double> at = z.levelZ;
      if (!at && ground.levelZ) at = *ground.levelZ - ground.levelMm + z.lowMm;
      if (at && (!groundZ || *at < *groundZ)) groundZ = at, lowest = !z.levelZ;
    }
    if (groundZ && lowest) {
      m.groundName = "接地のいちばん低い点";
      m.notes.push_back("高低差が 3 m を超える区分には地盤面が無いので、いちばん低い点から測りました（高い方に出ます）。区分を見直します。");
    } else if (groundZ) {
      m.groundName = "いちばん低い区分の地盤面";
      m.notes.push_back("地盤面の区分（高低差 3 m 超）があるので、いちばん低い区分の地盤面から測りました（高い方に出ます）。区分ごとの測り方は確かめます。");
    }
  }
  if (!groundZ)
    for (const FloorLevel& l : document.settings().levels)
      if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) {
        groundZ = l.elevation;
        m.groundName = "GL（" + l.name + "）";
      }
  if (!groundZ) {
    groundZ = 0.0;
    m.groundName = "z = 0（GL が無い）";
    m.notes.push_back("地盤面（接地外周の測点）も GL のレベルも無いので、z = 0 から測りました。");
  }
  m.groundZ = *groundZ;
  // lawsafe1: how low the 地盤面 may really be, when it is not settled (only a 対象外 is held against it).
  if (m.groundName.rfind("z = 0", 0) == 0) m.groundUnknown = true;
  std::optional<double> low;
  if (ground.levelZ && ground.state != "算出" && ground.state != "区分ごとに算出") low = *ground.levelZ - ground.levelMm + ground.lowMm;
  if (m.groundName.rfind("GL", 0) == 0)  // two levels named GL (the model's and a frame's own): the last was taken
    for (const FloorLevel& l : document.settings().levels)
      if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos && (!low || l.elevation < *low)) low = l.elevation;
  if (low && *low < m.groundZ - 1e-6) m.groundLowZ = low;
  double top = -1e300, eave = -1e300, beamEave = -1e300;
  double roofEave = -1e300, hiddenTop = -1e300, wallTop = -1e300, cover = -1e300;  // lawsafe1
  ObjectId topId, eaveId, beamId;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull()) continue;
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end()) continue;
    const std::string& k = kind->second;
    if (!document.isVisible(o.id)) {  // lawsafe1: hidden, not measured, but not forgotten either
      if (k == "wall" || k == "roof" || k == "slab" || k == "balcony" || k == "canopy")
        if (const Bnd_Box b = document.worldBounds(o); !b.IsVoid()) hiddenTop = std::max(hiddenTop, b.CornerMax().Z());
      continue;
    }
    const bool part = k == "wall" || k == "roof" || k == "slab" || k == "balcony" || k == "canopy";
    if (!part && k != "eave_beam") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const double z1 = b.CornerMax().Z();
    if (k == "eave_beam") continue;  // 令2条1項7号: the 敷桁's top (eaveBeamTopZ, below)
    if (z1 > top) top = z1, topId = o.id;
    if (k == "wall") wallTop = std::max(wallTop, z1);
    if (k == "roof" || k == "slab") cover = std::max(cover, z1);
    // lawsafe1: where each roof bears, and a 片流れ's high side (令2条1項7号 does not say which side is taken).
    if (k == "roof")
      if (const auto spec = Modeler::roofSpecIn(document, o.id)) {
        double high = spec->height;
        const double fall = std::hypot(spec->fallX, spec->fallY);
        if (spec->kind == "shed" && fall > 1e-9 && !spec->outline.empty()) {
          double lo = 1e300, hi = -1e300;
          for (const gp_Pnt& p : spec->outline) {
            const double d = -(p.X() * spec->fallX + p.Y() * spec->fallY) / fall;
            lo = std::min(lo, d), hi = std::max(hi, d);
          }
          high += (hi - lo) * spec->pitch / 10.0;
        }
        roofEave = std::max(roofEave, std::min(high, z1));
      }
    // docs/345 (as the elevations' 軒の高さ): a wall fitted up to a roof has its eaves where the roof bears on it.
    if (k == "wall") {
      double wallEave = z1;
      if (const auto r = o.attributes.find("top_roof"); r != o.attributes.end())
        if (const auto bearing = Modeler::roofBearingZ(document, r->second)) wallEave = std::min(z1, *bearing);
      if (wallEave > eave) eave = wallEave, eaveId = o.id;
    }
  }
  if (top > -1e299) {
    m.heightMm = top - m.groundZ;
    m.heightPart = topId;
  }
  if (const auto beam = eaveBeamTopZ(document, &beamId)) beamEave = *beam;
  if (beamEave > -1e299) {
    m.eaveMm = beamEave - m.groundZ;
    m.eavePart = beamId;
    ObjectId highId;
    if (const auto high = highWallTopZ(document, beamEave, &highId)) {
      m.highWallMm = *high - m.groundZ;
      const Object* wall = document.find(highId);
      m.notes.push_back("要確認：片流れの高い側の壁" + (wall && !wall->name.empty() ? "（" + wall->name + "）" : std::string()) + "の上端は " +
                        metres(*m.highWallMm) + " m で、軒桁の上端 " + metres(*m.eaveMm) +
                        " m より高い所にあります。軒の高さ（令2条1項7号）をどちらで測るかは、審査側に確かめます。");
    }
  } else if (eave > -1e299) {
    m.eaveMm = eave - m.groundZ;
    m.eavePart = eaveId;
    m.notes.push_back("軒の高さは、屋根を支える壁の上端（屋根が載る所）のいちばん高い所で測りました（令2条1項7号の敷桁・柱の上端と違う時は確かめます）。");
  }
  if (m.eaveMm && roofEave - m.groundZ > *m.eaveMm + 1e-6) m.eaveHighMm = roofEave - m.groundZ;
  if (hiddenTop > std::max(top, -1e299) + 1e-6) m.hiddenTopMm = hiddenTop - m.groundZ;
  m.noRoof = wallTop > -1e299 && cover < wallTop - 1500.0;  // walls with nothing over them (a parapet stands less over its slab)
  // 地階を除く階数: the floor levels (…FL, not the roof's R…), the ones marked 地階 left out, one per height.
  std::set<long long> heights;
  for (const FloorLevel& l : buildingStoreys(document)) {  // lane lawaudit1: one per storey, not RFL nor a loft's floor
    if (levelIsBasement(document, l)) continue;
    if (l.elevation < m.groundZ - 1000.0 && l.basement != "no") continue;  // well under the ground: a basement
    heights.insert(std::llround(l.elevation));
  }
  m.storeys = static_cast<int>(heights.size());
  m.known = m.heightMm.has_value() && m.eaveMm.has_value();
  return m;
}

std::optional<double> eaveBeamTopZ(const Document& document, ObjectId* part) {
  std::optional<double> best;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull() || !counted(document, o)) continue;
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "eave_beam") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const double z1 = b.CornerMax().Z();
    if (!best || z1 > *best) {
      best = z1;
      if (part) *part = o.id;
    }
  }
  return best;
}

std::optional<double> highWallTopZ(const Document& document, double eaveZ, ObjectId* part) {
  std::optional<double> best;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (o.shape.IsNull() || kind == o.attributes.end() || kind->second != "wall" || !document.isVisible(o.id)) continue;
    if (!o.attributes.count("top_roof")) continue;
    // Lane drawreview6 (例題N, a 切妻: the partition under its ridge told as 「片流れの高い側の壁」): a high side is an outer wall's.
    // Lane shapes3: or the wall between two stepped roofs, a partition below and an outer wall over the lower one (top_roof_step).
    if (const auto type = o.attributes.find("wall_type"); type != o.attributes.end() && !o.attributes.count("top_roof_step"))
      if (const auto preset = construction::wallType(type->second); preset && !preset->exterior) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid() || b.CornerMax().Z() <= eaveZ + 300.0 || (best && b.CornerMax().Z() <= *best)) continue;
    const TopoDS_Shape shape = document.worldShape(o);
    double top = -1e300;
    std::vector<gp_Pnt> points;
    for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) {
      points.push_back(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())));
      top = std::max(top, points.back().Z());
    }
    points.erase(std::remove_if(points.begin(), points.end(), [&](const gp_Pnt& p) { return p.Z() < top - 5.0; }), points.end());
    double run = 0;
    for (const gp_Pnt& p : points)
      for (const gp_Pnt& q : points) run = std::max(run, p.Distance(q));
    if (run < 900.0 || top <= eaveZ + 300.0 || (best && top <= *best)) continue;
    best = top;
    if (part) *part = o.id;
  }
  return best;
}

namespace {
// For one 用途地域 (lane twozones1: of the two the site may be in): its zone and 高度地区, its 容積率 (given.farPercent; `designated`: the
// 計画概要's).
ShadowRegulationResult shadowCheckFor(const Document& document, const SiteHeightConditions& site, const ShadowConditions& given, double designated) {
  ShadowRegulationResult r;
  r.measure = shadowMeasure(document);
  const ShadowMeasure& m = r.measure;
  r.zone = site.zone;
  r.zoneName = zoneLabel(site.zone);
  const Region* region = ordinanceRegionOf(document);
  if (region) {
    r.regionName = region->fullName.empty() ? region->name : region->fullName;
    if (region->shadow.known())
      r.ordinance = region->shadow.source.citation.empty() ? region->shadow.source.title : region->shadow.source.citation;
  }
  if (!m.eavePart.empty()) r.targets.push_back(m.eavePart);
  if (!m.heightPart.empty() && m.heightPart != m.eavePart) r.targets.push_back(m.heightPart);

  const auto measured = [&]() {
    std::string t = "軒の高さ " + (m.eaveMm ? metres(*m.eaveMm) + " m" : std::string("未測定")) + "・高さ " +
                    (m.heightMm ? metres(*m.heightMm) + " m" : std::string("未測定")) + "・地階を除く階数 " + std::to_string(m.storeys);
    return t + "（" + m.groundName + "から）";
  };
  if (!m.known) {
    r.result = "要確認";
    r.state = "要確認";
    r.summary = "壁・屋根が無いので、軒の高さ・高さを測れません";
    r.missing.push_back("建物（壁・屋根）");
    r.lines.push_back(r.summary + "。");
    return r;
  }
  const bool eaveOver = *m.eaveMm > 7000.0 + 1e-6, storeysOver = m.storeys >= 3, heightOver = *m.heightMm > 10000.0 + 1e-6;
  const bool iOver = eaveOver || storeysOver;  // 別表第四(ろ) 一の項・四の項イ
  const bool roOver = heightOver;            // 二・三の項・四の項ロ, and 法56条の2第4項
  const std::string iText = std::string("軒の高さ ") + besideLimit(*m.eaveMm / 1000.0, 7.0, 2, eaveOver) + " m " + (eaveOver ? "＞" : "≦") + " 7 m、階数 " +
                            std::to_string(m.storeys) + (storeysOver ? " ≧ 3" : " ＜ 3");
  const std::string roText = std::string("高さ ") + besideLimit(*m.heightMm / 1000.0, 10.0, 2, heightOver) + " m " + (heightOver ? "＞" : "≦") + " 10 m";

  // The ordinance's row for the site (when the data and the inputs let us), whatever the measures: shown to the person.
  const int lawRow = itemRowOf(site.zone);
  std::optional<bool> inArea;  // empty: not known
  const RegionShadowRow* row = nullptr;
  if (!site.zone.empty() && lawRow == 0) {
    inArea = false;  // 商業・工業・工業専用: not in 別表第四
  } else if (!site.zone.empty() && region && region->shadow.known()) {
    const RegionShadowRegulation& s = region->shadow;
    // The district's class as the ordinance names it (東京都: first / second / third / none).
    std::string districtClass;
    bool needsDistrict = false, needsFar = false;
    for (const auto& candidate : s.rows) {
      if (!containsText(candidate.zones, site.zone)) continue;
      needsDistrict |= !candidate.heightDistrict.empty();
      needsFar |= !candidate.ratios.empty();
    }
    if (needsDistrict) {
      const auto it = s.districtClass.find(site.district);
      if (it != s.districtClass.end()) districtClass = it->second;
      else if (site.district == "none") districtClass = "none";
    }
    std::vector<std::string> missingHere;
    if (needsFar && given.farPercent <= 0) missingHere.push_back("容積率（都市計画で定めた値）");
    if (needsFar && given.farPercent > 0) {  // lawsafe1: the 計画概要's 指定容積率 says another value: which is right is not guessed
      if (designated > 0 && std::abs(designated - given.farPercent) > 0.5)
        missingHere.push_back("容積率がどちらか（日影規制の条件 " + std::to_string(given.farPercent) + " %、計画概要の指定容積率 " + plain(designated) + " %）");
    }
    if (needsDistrict && site.district.empty()) missingHere.push_back("高度地区（高さ制限の条件）");
    else if (needsDistrict && districtClass.empty())
      missingHere.push_back("高度地区が条例の第一種〜第三種のどれに当たるか（この地域のデータに「" + site.district + "」の区分が無い）");
    for (const std::string& key : s.inputs)
      if (!given.inputs.count(key)) missingHere.push_back(shadowInputWords(key).ask);
    if (missingHere.empty()) {
      for (const auto& candidate : s.rows) {
        if (!containsText(candidate.zones, site.zone) || !containsInt(candidate.ratios, given.farPercent) ||
            !containsText(candidate.heightDistrict, districtClass))
          continue;
        bool inputsMatch = true;
        for (const auto& [key, v] : candidate.inputs) inputsMatch &= given.inputs.count(key) && given.inputs.at(key) == v;
        if (!inputsMatch) continue;
        row = &candidate;
        break;
      }
      r.item = row ? row->item : 0;
      r.planeM = row ? (row->planeM > 0 ? row->planeM : (lawRow == 1 || row->building == "i") ? 1.5 : s.defaultPlaneM) : 0;
      r.building = row ? row->building : "";
      bool unanswered = false;
      // The municipality's exceptions that fit the zone, 容積率 and district: the person says whether the site is in
      // the area; an unanswered one that would put the site in (add) or out (exclude) leaves 対象区域 unknown.
      bool added = false, excluded = false;
      for (const RegionShadowException& e : s.exceptions) {
        if (!containsText(e.zones, site.zone) || !containsInt(e.ratios, given.farPercent) ||
            !containsText(e.heightDistrict, districtClass))
          continue;
        const auto a = given.areas.find(e.article);
        const std::string answer = a == given.areas.end() ? std::string() : a->second;
        r.candidates.push_back({e.kind, e.article, e.area, answer, e.item, e.planeM});
        const bool whole = e.area.find("の全域") != std::string::npos;
        const bool yes = answer == "yes" || (answer.empty() && whole);
        if (e.kind == "add" && !row) {
          if (yes) {
            added = true;
            r.item = e.item;
            r.planeM = e.planeM > 0 ? e.planeM : s.defaultPlaneM;
          } else if (answer.empty()) {
            unanswered = true;
          }
        } else if (e.kind == "exclude") {
          if (yes) excluded = true;
          else if (answer.empty()) unanswered = true;
        } else if (yes && (row || added)) {
          if (e.kind == "item" && e.item > 0) r.item = e.item;
          if (e.kind == "plane" && e.planeM > 0) r.planeM = e.planeM;
        }
      }
      if (given.excluded == "yes" || excluded) inArea = false;
      else if (row || added) inArea = true;
      else if (!unanswered) inArea = false;
      if (row) {
        std::string text = r.zoneName;
        if (!row->ratios.empty()) text += "・容積率 " + std::to_string(given.farPercent) + " %";
        if (!row->heightDistrict.empty()) text += "・高度地区 " + (site.district == "none" ? std::string("指定なし") : site.district);
        if (row->building == "i") text += "・四の項イ";
        if (row->building == "ro") text += "・四の項ロ";
        r.rowText = text;
      }
    } else {
      r.missing.insert(r.missing.end(), missingHere.begin(), missingHere.end());
    }
  }
  if (inArea) {
    r.inAreaKnown = true;
    r.inArea = *inArea;
  }
  // Which buildings 別表第四(ろ) names for the zone: 一の項 イ, 二・三の項 ロ, 四の項 by the ordinance (イ / ロ).
  if (lawRow == 1) r.building = "i";
  else if (lawRow == 2 || lawRow == 3) r.building = "ro";
  const bool hokkaido = region && inHokkaido(*region);
  if (r.item > 0) r.hours = shadowHoursText(site.zone, r.item, hokkaido);

  // The result. A building with 軒の高さ ≦ 7 m, 2 storeys or less and 高さ ≦ 10 m is under none of 別表第四(ろ) nor
  // 法56条の2第4項, wherever it is: 対象外 without the ordinance.
  std::string because;
  if (!iOver && !roOver) {
    r.result = "対象外";
    because = iText + "、" + roText + "：別表第四(ろ)のどの建築物にも、法56条の2第4項にも当たりません（地域・条例によらず）";
    r.missing.clear();  // the ordinance's inputs do not matter then
  } else if (inArea && *inArea) {
    const bool over = r.building == "i" ? iOver : r.building == "ro" ? roOver : (iOver || roOver);
    if (r.building.empty() && iOver != roOver) {
      r.result = "要確認";
      because = "四の項のイかロか（条例）が決まりません：" + iText + "、" + roText;
    } else if (over) {
      r.result = "対象";
      because = (r.building == "i" ? iText + "（別表第四(ろ) 軒の高さ 7 m 超又は階数 3 以上）" : roText + "（別表第四(ろ) 高さ 10 m 超）") +
                "で、対象区域（" + (r.rowText.empty() ? r.zoneName : r.rowText) + "）にあります";
    } else if (roOver) {  // lawsafe1: 令135条の13's 対象建築物 by its height alone, whatever its own zone asks
      r.result = "要確認";
      because = roText + "：この区域の別表第四(ろ)の建築物には当たりませんが、冬至日にほかの対象区域の土地に日影を落とすなら、そこにあるものとして"
                         "掛かります（法56条の2第5項・令135条の13）：日影図が要ります（未評価）";
    } else {
      r.result = "対象外";
      because = (r.building == "i" ? iText : roText) + "：対象区域ですが、別表第四(ろ)の建築物に当たりません";
    }
  } else if (inArea && !*inArea) {
    if (roOver) {
      r.result = "要確認";
      because = roText + "で対象区域の外です。冬至日に対象区域の土地に日影を落とすなら対象（法56条の2第4項）：日影図が要ります（未評価）";
    } else {
      r.result = "対象外";
      because = roText + "で、敷地は対象区域の外です（" + (lawRow == 0 && !site.zone.empty() ? r.zoneName + "は別表第四に無い" : given.excluded == "yes" ? std::string("対象区域から除く区域に当たる、と入力") : std::string("条例の表に当たる行が無い")) + "）";
    }
  } else {
    r.result = "要確認";
    because = iText + "、" + roText + "：対象区域かどうか決まりません";
    if (site.zone.empty()) r.missing.insert(r.missing.begin(), "用途地域（高さ制限の条件）");
    else if (!region) r.missing.push_back("地域のデータ（計画概要の「地域のデータ」）");
    else if (!region->shadow.known()) r.missing.push_back("この地域の日影規制の条例の表（地域のデータにまだ無い）");
    for (const auto& c : r.candidates)
      if (c.answer.empty() && (c.kind == "add" || c.kind == "exclude")) r.missing.push_back(c.article + "の区域に当たるか（" + c.area + "）");
  }
  // lawsafe1: a 対象外 stands only when what it was measured with is settled (or cannot change it).
  const bool settledOut = r.result == "対象外";
  if (settledOut) {
    const bool eaveCounts = !(inArea && !*inArea) && r.building != "ro";  // 軒の高さ・階数: 一の項・四の項イ, or not known
    const double down = m.groundLowZ ? m.groundZ - *m.groundLowZ : 0.0;
    std::string doubt;
    const auto say = [&](const std::string& t) { doubt += (doubt.empty() ? "" : "。") + t; };
    if (m.groundUnknown) say("地盤面が決まりません（GL のレベルか、建物の接地外周・高さを入れます）");
    if (m.groundLowZ && ((eaveCounts && *m.eaveMm + down > 7000.0 + 1e-6) || *m.heightMm + down > 10000.0 + 1e-6))
      say("地盤面が決まりません：いちばん低い地面・GL から測ると、軒の高さ " + metres(*m.eaveMm + down) + " m・高さ " + metres(*m.heightMm + down) + " m です");
    if (eaveCounts && m.storeys == 0) say("階のレベル（1FL など）が無いので、階数が分かりません");
    if (eaveCounts && m.eaveHighMm && *m.eaveHighMm + down > 7000.0 + 1e-6)
      say("軒の高さが、屋根が載るいちばん高い所（片流れは高い側）では " + metres(*m.eaveHighMm + down) + " m ＞ 7 m です（令2条1項7号のどこで測るかを確かめます）");
    if (m.hiddenTopMm) say("隠している壁・屋根など（上端 " + metres(*m.hiddenTopMm) + " m）を測っていません。表示して確かめます");
    if (m.noRoof) say("壁の上に屋根がまだ無いので、高さが決まりません");
    if (!doubt.empty()) {
      r.result = "要確認";
      because = doubt + "。今の値では " + because;
    }
  }
  // docs/lanes/ordinance2.md §7: the prefecture's table for a town whose own ordinance is not checked: 対象外 stands only
  // where no ordinance could change it (the measures, or a zone 別表第四 does not name).
  const PrefectureOrdinance prefecture = prefectureOrdinanceOf(document);
  if (prefecture.region && settledOut && lawRow != 0 && (lawRow == 1 ? iOver : lawRow == 4 ? (iOver || roOver) : roOver)) {
    r.result = "要確認";
    because += "。都道府県の条例の表によるもので、市町村の条例を確かめるまで対象外とは言いません";
  }
  // Lane houses3 (家 A-4): under 7 m by the 軒桁, over it by the 片流れ's high side: not told 対象外 where 軒の高さ decides.
  // (Lane lawsafe1's look above tells it by the roof's own high side: once.)
  if (settledOut && !eaveOver && !(m.eaveHighMm && *m.eaveHighMm > 7000.0 + 1e-6) && m.highWallMm && *m.highWallMm > 7000.0 + 1e-6 && r.building != "ro" && lawRow != 0 &&
      !(inArea && !*inArea)) {
    r.result = "要確認";
    because += "。ただし片流れの高い側の壁の上端は " + metres(*m.highWallMm) + " m ＞ 7 m で、軒の高さをその側で測るなら当たります";
  }
  r.state = r.result == "対象" ? "対象（日影図は未評価）" : r.result;
  r.summary = because;
  if (!r.missing.empty()) {
    const bool heightConditions = std::any_of(r.missing.begin(), r.missing.end(), [](const std::string& s) {
      return s.find("高さ制限の条件") != std::string::npos;
    });
    r.fix = heightConditions ? "height_conditions" : "shadow_conditions";
  } else if (r.result == "要確認" || (r.result == "対象" && given.excluded.empty())) {
    r.fix = "shadow_conditions";
  }

  // The lines, as the stage 10 row shows them.
  r.lines.push_back((r.result == "対象" ? "対象です：" : r.result == "対象外" ? "対象外です：" : "要確認：") + because + "。");
  r.lines.push_back("測った値　" + measured());
  if (r.result == "対象")
    r.lines.push_back("等時間日影図（冬至日 " + std::string(hokkaido ? "9〜15" : "8〜16") + " 時、測定面 " + (r.planeM > 0 ? plain(r.planeM) + " m" : std::string("未定")) +
                      "）はまだ作れません（未評価）。日影図で確かめます。");
  if (!r.ordinance.empty()) {
    std::string t = "条例　" + r.regionName + "：" + r.ordinance;
    if (!r.rowText.empty()) t += "\n当たる行　" + r.rowText + "：" + itemName(r.item) + "号・測定面 " + (r.planeM > 0 ? plain(r.planeM) + " m" : std::string("未定（条例に書かれていない）"));
    if (!r.hours.empty()) t += "\n規制の時間　" + r.hours;
    r.lines.push_back(t);
  } else if (region) {
    r.lines.push_back("条例　" + r.regionName + "の日影規制の表は、地域のデータにまだありません（未確認）。");
  }
  if (prefecture.region && region->shadow.known()) r.lines.push_back(prefecture.caution);
  for (const auto& c : r.candidates) {
    std::string t = "例外 " + c.article + "　" + c.area + "：";
    t += c.answer == "yes" ? "当たる" : c.answer == "no" ? "当たらない" : (c.area.find("の全域") != std::string::npos ? "全域なので当たる" : "未回答（当たるか確かめます）");
    if (c.kind == "item") t += "（当たれば" + std::string(itemName(c.item)) + "号）";
    if (c.kind == "plane") t += "（当たれば測定面 " + plain(c.planeM) + " m）";
    if (c.kind == "add") t += "（当たれば対象区域）";
    r.lines.push_back(t);
  }
  if (r.result == "対象" && given.excluded.empty() && region && !region->shadow.excludedNote.empty())
    r.lines.push_back("対象区域から除く区域に当たらないとして見ています（確かめます）：" + region->shadow.excludedNote);
  for (const auto& w : r.missing) r.lines.push_back("足りない入力　" + w);
  for (const auto& n : m.notes) r.lines.push_back(n);
  r.lines.push_back("根拠　建築基準法 第56条の2・別表第四、施行令 第2条第1項第6号・第7号（e-Gov、" + std::string(kShadowLawCheckedOn) +
                    " 確認）。階段室等の高さの不算入（令2条1項6号ロ）は見ていません（高い方に出ます）。");
  return r;
}
}  // namespace

namespace {
double outlinePercent(const Document& document, const char* key) {
  const auto outline = projectOutline(document);
  const auto it = outline.find(key);
  return it == outline.end() ? 0.0 : std::strtod(it->second.c_str(), nullptr);
}
}  // namespace

ShadowRegulationResult shadowRegulationCheckIn(const Document& document, int part) {
  SiteHeightConditions site = siteHeightConditions(document);
  ShadowConditions given = shadowConditions(document);
  if (part == 0) return shadowCheckFor(document, site, given, outlinePercent(document, "designated_far"));
  const double far = outlinePercent(document, "zone2_far");
  site.zone = straddledZones(document).zone[1];
  site.district = otherHeightDistrict(document);
  given.farPercent = static_cast<int>(std::lround(far));
  given.excluded.clear();  // the answer was given for the site's own zone
  ShadowRegulationResult r = shadowCheckFor(document, site, given, far);
  for (std::string& w : r.missing) {  // where it is entered
    if (w == "用途地域（高さ制限の条件）") w = "もう一つの用途地域（計画概要の項目）";
    else if (w == "容積率（都市計画で定めた値）") w = "もう一つの用途地域の指定容積率（計画概要の項目）";
    else if (w == "高度地区（高さ制限の条件）") w = "もう一つの用途地域の部分の高度地区（計画概要の項目）";
  }
  return r;
}

// 法第56条の2第5項・令第135条の13: a 対象建築物 over two areas of other hours (or casting its shadow into another) is looked at as
// standing in each; 別表第四's low-rise test is of the part inside (軒の高さ 7 m 超・階数 3 以上).
ShadowRegulationResult shadowRegulationCheck(const Document& document) {
  ShadowRegulationResult own = shadowRegulationCheckIn(document, 0);
  const StraddledZones zones = straddledZones(document);
  if (!zones.two || !own.measure.known) return own;
  ShadowRegulationResult other = shadowRegulationCheckIn(document, 1);
  // By the eaves or the storeys alone it is the part inside that is asked.
  const ZoneBorder border = zoneBorder(document);
  const auto byPart = [&](ShadowRegulationResult& r, int part) {
    if (r.result != "対象" || r.building != "i" || (r.measure.heightMm && *r.measure.heightMm > 10000.0 + 1e-6)) return;
    if (border.open.empty()) {
      const auto here = highestInZone(document, border, part, false), hereHidden = highestInZone(document, border, part, true);
      const auto there = highestInZone(document, border, 1 - part, false), thereHidden = highestInZone(document, border, 1 - part, true);
      if (here && hereHidden && there && thereHidden) {
        const bool inside = here.value() || hereHidden.value(), outside = there.value() || thereHidden.value();
        if (inside && !outside) return;
        if (!inside) {
          r.result = r.state = "対象外";
          r.summary = "建物はこの地域の部分に掛からず、高さ 10 m 以下です";
          return;
        }
      }
    }
    r.result = r.state = "要確認";
    r.summary = "この地域の中にある部分の軒の高さ・階数で決まります（建物の全部では当たります：" + r.summary + "）" + (border.open.empty() ? std::string() : "。" + border.open);
    r.fix = "shadow_conditions";
  };
  byPart(own, 0);
  byPart(other, 1);
  const auto rank = [](const ShadowRegulationResult& r) { return r.result == "対象" ? 2 : r.result == "対象外" ? 0 : 1; };
  const auto name = [&](int part) { return zones.zone[part].empty() ? std::string(part == 0 ? "用途地域（未入力）" : "もう一つの用途地域（未入力）") : useZoneName(zones.zone[part]); };
  const bool second = rank(other) > rank(own);
  ShadowRegulationResult out = second ? other : own;
  const ShadowRegulationResult& rest = second ? own : other;
  if (out.lines.empty()) return out;
  out.lines.front() = (out.result == "対象" ? "対象です：" : out.result == "対象外" ? "対象外です：" : "要確認：") + name(second ? 1 : 0) + "の部分：" + out.summary + "。";
  out.lines.insert(out.lines.begin() + 1, name(second ? 0 : 1) + "の部分　" + rest.result + "：" + rest.summary + "。");
  out.lines.insert(out.lines.begin() + 2, "敷地が 2 つの用途地域にまたがるので、それぞれの地域にある物として見ました（法第56条の2第5項・令第135条の13）。");
  for (const auto& w : rest.missing)
    if (rest.result == "要確認" && std::find(out.missing.begin(), out.missing.end(), w) == out.missing.end()) {
      out.missing.push_back(w);
      out.lines.push_back("足りない入力　" + w);
    }
  return out;
}

PermitCheck shadowRegulationPermitCheck(const Document& document) {
  const ShadowRegulationResult r = shadowRegulationCheck(document);
  std::string details;
  for (const auto& l : r.lines) details += (details.empty() ? "" : "\n") + l;
  return {kShadowCheckItem, r.state, details, r.targets, r.result != "対象外"};
}

}  // namespace sbr::doc
