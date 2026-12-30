// Values given by a person against the model's own dimensions (Schedules.h, inputDiffers; docs/467).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <nlohmann/json.hpp>
#include <set>

#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::doc {
std::string roadClearancePart(const Document& document, const std::string& shown) {
  static const std::set<std::string> kParts{"wall", "roof", "balcony", "baywindow", "canopy", "porch", "stair"};
  std::vector<ObjectId> parts;
  for (const Object& o : document.objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && kParts.count(k->second) && !o.shape.IsNull() && document.isVisible(o.id)) parts.push_back(o.id);
  if (parts.empty()) return {};
  const auto measured = measureRoadBuildingSetback(document, parts);
  if (!measured || measured->name.empty() || std::abs(measured->distanceMm - std::strtod(shown.c_str(), nullptr) * 1000.0) > 1.5) return {};
  std::string text = "（" + measured->name + " まで";
  if (const auto study = savedHeightStudy(document); study && study->road && std::abs(study->road->range.buildingSetbackMm - measured->distanceMm) > 1.0) {
    char b[32];
    std::snprintf(b, sizeof b, "%.3f", study->road->range.buildingSetbackMm / 1000.0);
    text += std::string("。道路斜線の後退 ") + b + " m は高さの検討に入力した値で、測る部分が違う";
  }
  return text + "）";
}
namespace {
std::string fixed(double v, int decimals) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", decimals, v);
  return b;
}
}  // namespace

// Lane ruleedge1: to the half mm (both are written to the mm): 5 mm more raises the slant by 12 without a word.
std::string roadSetbackOver(const Document& document, const HeightLimitStudy& study) {
  if (!study.road || !(study.road->range.buildingSetbackMm > 0)) return {};
  std::vector<ObjectId> parts;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end()) continue;
    if (k->second == "wall" || k->second == "roof" || k->second == "balcony" || k->second == "baywindow" || k->second == "canopy") parts.push_back(o.id);
  }
  if (parts.empty()) return {};
  const auto measured = measureRoadBuildingSetback(document, parts);
  if (!measured || study.road->range.buildingSetbackMm <= measured->distanceMm + 0.5) return {};
  return "道路斜線の建物の後退 " + fixed(study.road->range.buildingSetbackMm / 1000, 3) + " m（入力）は、モデルの建物から道路の境界線まで " +
         fixed(measured->distanceMm / 1000, 3) + " m（" + measured->name +
         "）より大きい。後退距離を入れ直すか、その部分が除ける物か（令第130条の12）を確かめる";
}

std::vector<InputDiffer> inputDiffers(const Document& document) {
  std::vector<InputDiffer> out;
  // 採光補正係数: over the model's by more than its written second decimal.
  {
    bool given = false;
    const OpeningSchedule schedule = openingSchedule(document);
    for (const OpeningRow& o : schedule.rows) given = given || o.daylightFactor >= 0;
    if (given) {
      std::map<std::string, const OpeningRow*> rows;
      for (const OpeningRow& o : schedule.rows)
        if (o.daylightFactor >= 0 && o.noDaylight.empty()) rows[o.openingId] = &o;
      std::set<std::string> said;
      for (const DaylightFactorEstimate& e : daylightFactorEstimates(document)) {
        const auto it = rows.find(e.openingId);
        if (it == rows.end()) continue;
        // Lane sheeteyes2 (例題I: three windows of one mark, the note not saying which): with the place.
        const std::string place = gridPlace(document, it->second->center);
        const std::string which = it->second->mark + (place.empty() ? std::string() : "（" + place + "）");
        // Lane lawsafe1: a factor put in from the model (its basis says so) that the model gives no more; one typed by a person
        // (a courtyard's) is theirs.
        if (!e.problem.empty() && it->second->daylightBasis.rfind("令 20 条 2 項 ", 0) == 0) {
          const std::string text = which + " の採光補正係数 " + fixed(it->second->daylightFactor, 2) +
                                   "（前にモデルから入れた値）は、今のモデルからは出せない：" + e.problem + "。係数を確かめて入れ直す。";
          if (said.insert(text).second) out.push_back({"daylight_factor_differs", text});
        }
        if (!e.problem.empty() || e.factor < 0 || it->second->daylightFactor <= e.factor + 0.01) continue;
        const std::string text = which + " の採光補正係数 " + fixed(it->second->daylightFactor, 2) + "（入力）は、モデルの寸法から出した " +
                                 fixed(e.factor, 2) + "（水平距離 " + fixed(e.horizontal, 0) + " ÷ 垂直距離 " + fixed(e.vertical, 0) +
                                 "）より大きい。係数を入れ直すか、測り方の根拠を確かめる。";
        if (said.insert(text).second) out.push_back({"daylight_factor_differs", text});
      }
    }
  }
  // 道路斜線の建物の後退 (法56条2項: the least distance from the building to the road boundary). The parts 令130条の12 may leave
  // out (a porch, a fence, a small shed) are not measured.
  if (const auto study = savedHeightStudy(document))
    if (const std::string over = roadSetbackOver(document, *study); !over.empty()) out.push_back({"road_setback_differs", over + "。"});
  // Lane reviewfix1 (review10 §2 の 5; 令2条1項6号・2項): 隣地斜線・北側斜線・高度地区 are measured from the 地盤面. The study's
  // ground is a value given by a person: said when the 平均地盤面 worked out from the 接地外周 lies elsewhere.
  if (const auto study = savedHeightStudy(document); study && (study->neighbor || study->northRiseMm || study->district)) {
    const GroundLevelStudy ground = groundLevelStudy(document);
    std::vector<double> levels;
    if (ground.state == "算出" && ground.levelZ) levels.push_back(*ground.levelZ);
    else if (ground.zoned())
      for (const auto& z : ground.zones)
        if (z.levelZ) levels.push_back(*z.levelZ);
    constexpr double kSame = 5.0;  // written to the cm
    if (!levels.empty() && std::none_of(levels.begin(), levels.end(), [&](double z) { return std::abs(z - study->groundZMm) <= kSame; })) {
      std::string worked;
      for (const double z : levels) worked += (worked.empty() ? "" : "・") + fixed(z / 1000, 3);
      out.push_back({"height_ground_differs", "高さの検討の地盤面 z " + fixed(study->groundZMm / 1000, 3) + " m（入力）が、地盤面算出表の平均地盤面 z " + worked +
                                                  " m と違う。隣地斜線・北側斜線・高度地区の高さはこの地盤面から測るので、高さの検討の地盤面を入れ直すか、違える理由を確かめる。"});
    }
  }
  // 準耐力壁等の横架材間内法寸法 (告示1100号 別表第十) against the storey's columns between their beams.
  if (document.settings().wallCalculation != "{}") {
    const auto input = nlohmann::json::parse(document.settings().wallCalculation, nullptr, false);
    const auto floors = input.is_object() ? input.value("floors", nlohmann::json::array()) : nlohmann::json::array();
    const auto columns = columnRows(document);
    for (std::size_t i = 0; i < floors.size(); ++i) {
      if (!floors[i].is_object() || !floors[i].contains("id")) continue;
      std::set<double> lengths;
      double longest = 0;
      for (const ColumnRow& r : columns)
        if (r.storey == static_cast<int>(i) + 1 && r.distanceMm > 0) lengths.insert(r.distanceMm), longest = std::max(longest, r.distanceMm);
      if (lengths.empty()) continue;
      std::set<double> said;
      for (const auto& w : input.value("walls", nlohmann::json::array())) {
        if (!w.is_object() || !w.contains("semi") || !w.at("semi").is_object() || !w.contains("floor") || w.at("floor") != floors[i].at("id")) continue;
        const auto& s = w.at("semi");
        if (!s.contains("clear_height_mm") || !s.at("clear_height_mm").is_number()) continue;
        const double given = s.at("clear_height_mm").get<double>();
        if (std::any_of(lengths.begin(), lengths.end(), [&](double l) { return std::abs(l - given) <= 30.0; }) || !said.insert(given).second) continue;
        out.push_back({"clear_height_differs", floors[i].value("name", std::to_string(i + 1) + "階") + " の準耐力壁等の横架材間内法寸法 " + fixed(given, 0) +
                                                   " mm（入力）が、架構の柱の横架材間 " + fixed(longest, 0) + " mm と違う。"});
      }
    }
  }
  return out;
}

}  // namespace sbr::doc
