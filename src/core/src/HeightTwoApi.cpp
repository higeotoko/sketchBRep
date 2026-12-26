// docs/lanes/height2.md: see HeightTwoApi.h.
#include "HeightTwoApi.h"

#include <stdexcept>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RoadZones.h"
#include "sbr/doc/ShadowRegulation.h"

namespace sbr::api::height2 {
namespace {
using json = nlohmann::json;
json point(const gp_Pnt& p) { return json::array({p.X(), p.Y(), p.Z()}); }
json row(const doc::PermitCheck& c) {
  return json{{"item", c.item}, {"state", c.state}, {"details", c.details}, {"targets", c.targets}, {"attention", c.attention}};
}
}  // namespace

json roadZones(const doc::Document& document) {
  const auto study = doc::savedHeightStudy(document);
  const auto status = doc::heightStudyStatus(document);  // docs/lanes/heightstale.md
  json out{{"two_roads", doc::siteHasTwoRoads(document)}, {"study", study.has_value()},
           {"study_state", doc::heightStudyStateName(status.state)}, {"study_changes", status.changes}};
  if (status.stale()) out["issue"] = status.issue;
  if (!doc::siteHasTwoRoads(document)) {
    out["zoned"] = false;
    out["reason"] = "敷地の道路は 1 本です（令132条は 2 以上の前面道路の時）";
    return out;
  }
  std::optional<doc::CombinedHeightComparison> comparison;
  if (study) {
    std::vector<doc::ObjectId> parts;
    for (const doc::Object& o : document.objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end()) continue;
      if ((k->second == "wall" || k->second == "roof" || k->second == "balcony" || k->second == "canopy" ||
           k->second == "baywindow") &&  // lane baywindow
          !o.shape.IsNull() &&
          document.isVisible(o.id))
        parts.push_back(o.id);
    }
    if (!parts.empty())
      if (auto c = doc::compareCombinedHeight(document, *study, parts)) comparison = std::move(c.value());
  }
  out["check"] = row(doc::roadZonesPermitCheck(document, study, comparison ? &*comparison : nullptr));
  if (!study) {
    out["zoned"] = false;
    out["reason"] = status.stale() ? status.issue : "高さの検討（set_height_study の road）がありません";
    return out;
  }
  const auto zoning = doc::roadZoning(document, *study);
  if (!zoning) {
    out["zoned"] = false;
    out["reason"] = zoning.error();
    return out;
  }
  out["zoned"] = true;
  out["park_134"] = zoning->park134;
  out["slope"] = zoning->slope;
  out["application_distance_m"] = zoning->applicationMm / 1000;
  json roads = json::array();
  for (const auto& r : zoning->roads)
    roads.push_back({{"road", r.index + 1}, {"name", r.name}, {"kind", r.kind}, {"width_m", r.widthMm / 1000},
                     {"setback_m", r.setbackMm / 1000}, {"road_z", r.roadZMm}, {"road_z_given", r.roadZGiven},
                     {"park_m", r.parkMm / 1000}, {"edge", json::array({point(r.edge[0]), point(r.edge[1])})},
                     {"reference", &r == &zoning->roads[zoning->reference]}});
  out["roads"] = roads;
  json areas = json::array();
  for (const auto& a : zoning->areas) {
    json plans = json::array();
    for (const auto& p : a.plans) {
      json ring = json::array();
      for (const auto& v : p) ring.push_back(json::array({v.X(), v.Y()}));
      plans.push_back(ring);
    }
    areas.push_back({{"name", a.name}, {"article", a.article}, {"uses", a.uses}, {"area_m2", a.areaMm2 / 1e6},
                     {"label", point(a.label)}, {"plans", plans}});
  }
  out["areas"] = areas;
  json lines = json::array();
  for (const auto& l : zoning->lines) lines.push_back(json::array({point(l[0]), point(l[1])}));
  out["lines"] = lines;
  out["reviews"] = zoning->reviews;
  return out;
}

void readStudyRoads(const doc::Document& document, const json& args, doc::HeightLimitStudy& study) {
  // docs/lanes/heightstale.md: after a road changed, the figures per road typed before are kept (study to reopen).
  const auto saved = doc::heightStudyToReopen(document);
  if (!args.contains("roads")) {
    if (saved) study.roads = saved->roads;
  } else {
    if (!args.at("roads").is_array()) throw std::runtime_error("'roads' は道路ごとの配列です");
    const auto& site = document.settings().siteBoundary;
    const std::size_t count = site ? (site->road ? 1 : 0) + site->otherRoads.size() : 0;
    for (const auto& r : args.at("roads")) {
      if (!r.is_object() || !r.contains("road") || !r.at("road").is_number_integer())
        throw std::runtime_error("roads の各項目は {road: 道路の番号 1.., road_z, setback_m, park_m}");
      const int number = r.at("road").get<int>();
      if (number < 1 || static_cast<std::size_t>(number) > count)
        throw std::runtime_error("道路 " + std::to_string(number) + " はありません（道路は 1〜" + std::to_string(count) + "）");
      doc::HeightStudyRoad road;
      road.road = static_cast<std::size_t>(number - 1);
      if (r.contains("road_z") && !r.at("road_z").is_null()) {
        if (number == 1) throw std::runtime_error("道路1 の路面の高さは road の edge_z から決まります（road_z は道路2 から）");
        road.roadZMm = r.at("road_z").get<double>();
      }
      road.setbackMm = r.value("setback_m", 0.0) * 1000;
      road.parkMm = r.value("park_m", 0.0) * 1000;
      if (number == 1 && r.contains("setback_m"))
        throw std::runtime_error("道路1 の後退距離は road の setback_m で入れます");
      if (road.setbackMm < 0 || road.parkMm < 0 || road.parkMm > 200000)
        throw std::runtime_error("setback_m・park_m は 0 以上の値です");
      for (const auto& other : study.roads)
        if (other.road == road.road) throw std::runtime_error("道路 " + std::to_string(number) + " が 2 回あります");
      study.roads.push_back(road);
    }
  }
  study.park134 = args.contains("park_134") ? args.at("park_134").get<bool>() : (saved && saved->park134);
}

json shadowRegulation(const doc::Document& document) {
  const auto r = doc::shadowRegulationCheck(document);
  const auto c = doc::shadowConditions(document);
  json candidates = json::array();
  for (const auto& k : r.candidates)
    candidates.push_back({{"kind", k.kind}, {"article", k.article}, {"area", k.area}, {"answer", k.answer},
                          {"item", k.item}, {"plane_m", k.planeM}});
  const auto& m = r.measure;
  json conditions{{"far", c.farPercent}, {"excluded", c.excluded}, {"areas", c.areas}, {"inputs", c.inputs}, {"source", c.source}};
  json inputs = json::array();
  if (const doc::Region* region = doc::ordinanceRegionOf(document)) inputs = region->shadow.inputs;
  return json{{"result", r.result}, {"state", r.state}, {"summary", r.summary}, {"region", r.regionName},
              {"ordinance", r.ordinance}, {"zone", r.zone}, {"zone_name", r.zoneName},
              {"in_area", r.inAreaKnown ? json(r.inArea) : json(nullptr)}, {"row", r.rowText}, {"building", r.building},
              {"item", r.item}, {"plane_m", r.planeM}, {"hours", r.hours},
              {"measure", {{"ground", m.groundName}, {"ground_z", m.groundZ},
                           {"eave_mm", m.eaveMm ? json(*m.eaveMm) : json(nullptr)},
                           {"height_mm", m.heightMm ? json(*m.heightMm) : json(nullptr)}, {"storeys", m.storeys},
                           {"eave_part", m.eavePart}, {"height_part", m.heightPart}, {"notes", m.notes}}},
              {"candidates", candidates}, {"missing", r.missing}, {"fix", r.fix}, {"lines", r.lines},
              {"targets", r.targets}, {"conditions", conditions}, {"region_inputs", inputs},
              {"law", doc::kShadowLawSource}, {"checked_on", doc::kShadowLawCheckedOn}};
}

void setShadowConditions(doc::Modeler& modeler, const json& a) {
  doc::ShadowConditions c = doc::shadowConditions(modeler.document());
  if (a.contains("far")) {
    if (!a.at("far").is_number_integer()) throw std::runtime_error("far は容積率の %（整数、0 で消す）です");
    c.farPercent = a.at("far").get<int>();
  }
  if (a.contains("excluded")) c.excluded = a.at("excluded").get<std::string>();
  if (a.contains("source")) c.source = a.at("source").get<std::string>();
  for (const char* key : {"areas", "inputs"}) {
    if (!a.contains(key)) continue;
    if (!a.at(key).is_object()) throw std::runtime_error(std::string(key) + " は {名前: 値} です");
    auto& target = std::string(key) == "areas" ? c.areas : c.inputs;
    for (const auto& [k, v] : a.at(key).items()) {
      const std::string value = v.is_null() ? std::string() : v.get<std::string>();
      if (value.empty()) target.erase(k);
      else target[k] = value;
    }
  }
  if (const auto done = doc::setShadowConditions(modeler, c); !done) throw std::runtime_error(done.message());
}

}  // namespace sbr::api::height2
