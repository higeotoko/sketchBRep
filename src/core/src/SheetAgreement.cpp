// Lane energyfix (docs/lanes/energyfix.md, 3 and 4): see SheetAgreement.h.
#include "sbr/doc/SheetAgreement.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <nlohmann/json.hpp>
#include <set>

#include "sbr/RoofTypes.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Lighting.h"  // lane housefix2
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofLayers.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SmokeWindowless.h"

namespace sbr::doc {
namespace {

using nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
bool has(const std::string& s, const std::string& what) { return s.find(what) != std::string::npos; }
std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%g", std::round(v * 10.0) / 10.0);
  return text;
}
std::string joined(const std::vector<std::string>& items) {
  std::string out;
  for (const std::string& s : items) out += (out.empty() ? "" : "・") + s;
  return out;
}

bool insidePlan(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

struct PlacedRoom {
  std::string name, level;
  double z0 = 0, z1 = 0;
  std::vector<gp_Pnt> outline;
};
std::vector<PlacedRoom> placedRooms(const Document& document) {
  std::vector<PlacedRoom> out;
  const auto& levels = document.settings().levels;
  for (const RoomInfo& r : Modeler::roomsIn(document)) {
    PlacedRoom p;
    p.name = r.name;
    p.z0 = r.at.Z() - 50.0;
    p.z1 = r.at.Z() + 3000.0;
    double next = 1e300;
    for (const FloorLevel& l : levels) {
      if (l.id == r.level) p.level = l.name;
      if (l.elevation > r.at.Z() + 1.0) next = std::min(next, l.elevation);
    }
    if (next < 1e299) p.z1 = next;
    if (r.closed && r.centre.size() >= 3) p.outline = r.centre;
    out.push_back(std::move(p));
  }
  return out;
}

// The layer(s) a 充填 insulation goes in: those named as insulation (断熱, or the material given) and the build-up's core
// (垂木, 柱・間柱, 根太・大引), as the insulation's mark is drawn. Empty: the build-up does not tell.
struct Cavity {
  std::string names;
  double thickness = 0.0;
  std::vector<std::size_t> layers = {};  // lane drawpolish1
};
std::optional<Cavity> cavityOf(const Document& document, const Object& o, const std::string& kind, const std::string& material) {
  const auto usage = Modeler::layerUsage(document, o);
  if (!usage) return std::nullopt;
  std::vector<bool> core(usage->layers.size(), false);
  if (kind == "wall") {
    const json layers = json::parse(attr(o, "wall_layers"), nullptr, false);
    for (std::size_t i = 0; layers.is_array() && i < layers.size() && i < core.size(); ++i)
      core[i] = layers[i].value("role", std::string()) == "core";
  } else {
    std::set<std::string> cores;
    if (kind == "roof")
      if (const construction::RoofType* type = roofTypeOf(o))
        for (const auto& l : type->layers)
          if (l.role == "core") cores.insert(l.name);
    for (std::size_t i = 0; i < core.size(); ++i) {
      const std::string& name = usage->layers[i].name;
      if (cores.count(name)) core[i] = true;
      else if (!has(name, "通気"))
        for (const char* member : {"垂木", "たる木", "たるき", "登り梁", "根太", "大引", "床梁"}) core[i] = core[i] || (has(name, member) && !(kind == "roof" && has(name, "根太")));
    }
  }
  // The members' layer and a layer named as insulation are two places: the insulation goes in one, so the thicker counts.
  Cavity members, named;
  for (std::size_t i = 0; i < core.size(); ++i) {
    const auto& l = usage->layers[i];
    if (!core[i] && !has(l.name, "断熱") && (material.empty() || !has(l.name, material))) continue;
    Cavity& c = core[i] ? members : named;
    c.names += (c.names.empty() ? "" : "＋") + l.name;
    c.thickness += l.thickness;
    c.layers.push_back(i);
  }
  if (members.names.empty() && named.names.empty()) return std::nullopt;
  return named.thickness > members.thickness ? named : members;
}

}  // namespace

std::vector<EquipmentMismatch> equipmentMismatches(const Document& document) {
  std::vector<EquipmentMismatch> out;
  const auto items = Modeler::equipmentOf(document);
  if (items.empty()) return out;  // no table: stage 9 asks for it already
  const auto devices = Modeler::devicesIn(document);
  struct Pair {
    const char *equipment, *device, *table, *plan;
  };
  static const Pair pairs[] = {{"ventilation", "exhaust_fan", "換気の機器", "換気扇（排気）"},
                               {"hot_water", "water_heater", "給湯の機器", "給湯器"}};
  for (const Pair& p : pairs) {
    int listed = 0;
    bool ducted = false;
    std::string location;
    for (const auto& e : items) {
      if (e.kind != p.equipment) continue;
      // A hood or a supply vent listed with the ventilation is another mark on the plans.
      if (has(e.name, "レンジフード") || has(e.name, "給気口")) continue;
      ducted |= has(e.name, "ダクト式");
      listed += e.count;
      location += e.location + "\n";
    }
    std::vector<const Modeler::DeviceInfo*> placed;
    for (const auto& d : devices)
      if (d.kind == p.device) placed.push_back(&d);
    if (listed == 0 || placed.empty()) continue;  // one side not given: said where it is asked for
    if (ducted) continue;  // one ducted unit has several grilles: neither the count nor the rooms tell
    std::vector<ObjectId> ids;
    for (const auto* d : placed) ids.push_back(d->id);
    // Where the plans' devices are.
    const auto rooms = placedRooms(document);
    std::vector<std::string> at, names;
    for (const auto* d : placed)
      for (const PlacedRoom& r : rooms)
        if (!r.outline.empty() && d->position.Z() >= r.z0 && d->position.Z() < r.z1 && insidePlan(r.outline, d->position.X(), d->position.Y())) {
          at.push_back(r.name + (r.level.empty() ? "" : "（" + r.level + "）"));
          if (std::find(names.begin(), names.end(), r.name) == names.end()) names.push_back(r.name);
          break;
        }
    const std::string where = at.empty() ? std::string() : "（" + joined(at) + "）";
    if (listed != static_cast<int>(placed.size()))
      out.push_back({p.equipment, std::string(p.table) + "の台数が違います：機器表 " + std::to_string(listed) + " 台、平面図の" + p.plan + " " +
                                      std::to_string(placed.size()) + " か所" + where, ids});
    // The rooms the table's 位置 names (the longest names first: 「トイレ前室」 is not 「トイレ」), against those with a device.
    std::vector<std::string> all, inTable;
    for (const PlacedRoom& r : rooms)
      if (!r.name.empty() && std::find(all.begin(), all.end(), r.name) == all.end()) all.push_back(r.name);
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.size() != b.size() ? a.size() > b.size() : a < b; });
    for (const std::string& name : all) {
      bool found = false;
      for (std::size_t k = location.find(name); k != std::string::npos; k = location.find(name)) {
        location.replace(k, name.size(), "\n");
        found = true;
      }
      if (found) inTable.push_back(name);
    }
    if (inTable.empty() || names.empty()) continue;  // the 位置 names no room of the model (「各階」…): nothing to compare
    std::vector<std::string> onlyTable, onlyPlan;
    for (const auto& n : inTable)
      if (std::find(names.begin(), names.end(), n) == names.end()) onlyTable.push_back(n);
    for (const auto& n : names)
      if (std::find(inTable.begin(), inTable.end(), n) == inTable.end()) onlyPlan.push_back(n);
    if (!onlyTable.empty())
      out.push_back({p.equipment, std::string(p.table) + "の位置が違います：機器表の位置にある「" + joined(onlyTable) + "」に、平面図では" + p.plan + "が置かれていません", ids});
    if (!onlyPlan.empty())
      out.push_back({p.equipment, std::string(p.table) + "の位置が違います：平面図で" + p.plan + "のある「" + joined(onlyPlan) + "」が、機器表の位置にありません", ids});
  }
  return out;
}

std::vector<std::size_t> insulatedLayers(const Document& document, const Object& object) {
  const json given = json::parse(attr(object, "insulation"), nullptr, false);
  if (!given.is_object() || given.value("material", std::string()).empty()) return {};
  const auto usage = Modeler::layerUsage(document, object);
  if (!usage) return {};
  const std::string material = given.value("material", std::string());
  std::vector<std::size_t> out;
  for (std::size_t i = 0; i < usage->layers.size(); ++i)
    if (has(usage->layers[i].name, "断熱") || has(usage->layers[i].name, material)) out.push_back(i);
  if (!out.empty() || given.value("placement", std::string()) != "fill") return out;
  const auto cavity = cavityOf(document, object, attr(object, "kind"), material);
  return cavity ? cavity->layers : out;
}

// Lane housefix2: what the plans have placed that the 機器表 takes from them.
PlacedEquipment placedEquipment(const Document& document) {
  PlacedEquipment out;
  const auto rooms = placedRooms(document);
  std::vector<std::string> places;
  for (const auto& d : Modeler::devicesIn(document)) {
    if (const LightDeviceKind* light = lightDeviceKind(d.kind); light && light->group == "light") ++out.lights;
    if (d.kind != "range_hood") continue;
    ++out.hoods;
    if (d.flowM3h) out.hoodM3h.push_back(*d.flowM3h);
    for (const PlacedRoom& r : rooms)
      if (!r.outline.empty() && d.position.Z() >= r.z0 && d.position.Z() < r.z1 && insidePlan(r.outline, d.position.X(), d.position.Y())) {
        const std::string place = r.name + (r.level.empty() ? "" : "（" + r.level + "）");
        if (std::find(places.begin(), places.end(), place) == places.end()) places.push_back(place);
        break;
      }
  }
  out.hoodPlaces = joined(places);
  return out;
}

std::vector<InsulationDepthIssue> insulationDepthIssues(const Document& document, const std::vector<ObjectId>& only) {
  std::vector<InsulationDepthIssue> out;
  std::map<std::string, std::size_t> seen;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (kind != "roof" && kind != "wall" && kind != "slab") continue;  // a ceiling's 充填 lies on the board, no layer bounds it
    if (!only.empty() && std::find(only.begin(), only.end(), o.id) == only.end()) continue;
    const json given = json::parse(attr(o, "insulation"), nullptr, false);
    if (!given.is_object() || given.value("placement", std::string()) != "fill") continue;
    const std::string material = given.value("material", std::string());
    const double thickness = given.value("thickness_mm", 0.0);
    if (material.empty() || thickness <= 0) continue;
    const auto cavity = cavityOf(document, o, kind, material);
    if (cavity && thickness <= cavity->thickness + 0.5) continue;
    InsulationDepthIssue issue;
    issue.part = kind == "roof" ? "屋根" : kind == "wall" ? "壁" : "床";
    issue.insulation = Modeler::insulationText(o);
    issue.thickness = thickness;
    if (cavity) issue.layer = cavity->names, issue.room = cavity->thickness;
    const auto [it, fresh] = seen.try_emplace(issue.part + "|" + issue.insulation + "|" + issue.layer + "|" + mm(issue.room), out.size());
    if (fresh) out.push_back(std::move(issue));
    out[it->second].ids.push_back(o.id);
  }
  for (InsulationDepthIssue& i : out) {
    const std::string head = i.part + " " + std::to_string(i.ids.size()) + " 個の充填断熱「" + i.insulation + "」";
    i.text = i.layer.empty()
                 ? head + "：入る層（垂木・柱・根太など）が仕様（層）から分からないので、入るかは見ていません"
                 : head + "は、入る層「" + i.layer + "」" + mm(i.room) + " mm より " + mm(i.thickness - i.room) + " mm 厚く、納まりません";
  }
  return out;
}

std::string insulationDepthWarning(const Document& document, const std::vector<ObjectId>& only) {
  std::string out;
  for (const InsulationDepthIssue& i : insulationDepthIssues(document, only))
    if (!i.layer.empty()) out += (out.empty() ? "" : "\n") + i.text;
  return out;
}

std::vector<SheetAgreementFinding> sheetAgreementFindings(const Document& document) {
  std::vector<SheetAgreementFinding> out;
  for (const EquipmentMismatch& d : equipmentMismatches(document)) out.push_back({"equipment_differs", d.text, d.devices});
  for (const InsulationDepthIssue& i : insulationDepthIssues(document))
    if (!i.layer.empty()) out.push_back({"insulation_over_layer", i.text, i.ids});
  const SmokeReview smoke = smokeWindowlessReview(document);
  for (const SmokeRoom& r : smoke.rooms)
    if (r.state != "無窓でない" && r.decision.empty())
      out.push_back({"smoke_handling_missing",
                     "室「" + r.name + "」" + (r.level.empty() ? "" : "（" + r.level + "）") + "は排煙の照合で" + r.state +
                         "ですが、扱い（排煙設備を設けるか、どの除外によるか）が未入力です。設計者が決めて、室のプロパティの「排煙（無窓の扱い）」に出どころと入れます"
                         "（AI は set_room_smoke）。採光・換気計算表に「扱い 未入力」と出ています。",
                     {r.id}});
  return out;
}

std::vector<PermitCheck> sheetAgreementChecks(const Document& document) {
  std::vector<PermitCheck> out;
  if (const auto differs = equipmentMismatches(document); !differs.empty()) {
    std::string text;
    std::vector<ObjectId> targets;
    for (const EquipmentMismatch& d : differs) {
      text += (text.empty() ? "" : "\n") + d.text;
      for (const ObjectId& id : d.devices)
        if (std::find(targets.begin(), targets.end(), id) == targets.end()) targets.push_back(id);
    }
    out.push_back({"機器表と平面図の機器", "要確認",
                   text + "\nすること：機器表の台数・位置（省エネ › 設備の機器...。AI は set_equipment）か、平面図の機器（機器ツール。AI は place_device）の、"
                          "違う方を直します。どちらが正しいかはアプリでは決めません。",
                   targets, true});
  }
  std::string over, unknown;
  std::vector<ObjectId> overIds, unknownIds;
  for (const InsulationDepthIssue& i : insulationDepthIssues(document)) {
    std::string& text = i.layer.empty() ? unknown : over;
    std::vector<ObjectId>& ids = i.layer.empty() ? unknownIds : overIds;
    text += (text.empty() ? "" : "\n") + i.text;
    ids.insert(ids.end(), i.ids.begin(), i.ids.end());
  }
  if (!over.empty())
    out.push_back({"充填断熱の厚さと層", "要確認",
                   over + (unknown.empty() ? std::string() : "\n" + unknown) +
                       "\nすること：断熱材の厚さ・入れ方（充填のほかに外張りなど）か、層の厚さ（屋根は「垂木の層を架構に合わせる」、壁は柱の寸法）を直します。"
                       "厚さが変わると熱抵抗 R も変わります。",
                   overIds, true});
  else if (!unknown.empty())
    out.push_back({"充填断熱の厚さと層", "未評価", unknown + "。壁・屋根・床の種類で層を決めると照らします。", unknownIds, false});
  return out;
}

}  // namespace sbr::doc
