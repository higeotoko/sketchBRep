// Lane auditfix2 (docs/lanes/auditfix2.md): see VentilationUnits.h.
#include "sbr/doc/VentilationUnits.h"

#include <algorithm>
#include <map>
#include <set>

#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/VentilationBasis.h"

namespace sbr::doc {

std::string VentilationUnitNeed::label() const {
  if (!name.empty()) return "換気設備「" + name + "」";
  return (roomNames.empty() ? std::string("この室") : roomNames.front()) + " の換気設備";
}

std::string VentilationUnitNeed::served(const std::string& except) const {
  std::string out;
  bool left = false;
  for (const auto* list : {&roomNames, &otherNames})
    for (const std::string& n : *list) {
      if (!left && !except.empty() && n == except) {
        left = true;  // one room of that name only
        continue;
      }
      out += (out.empty() ? "" : "・") + n;
    }
  return out;
}

std::string VentilationUnitNeed::cutOffWords() const {
  std::string names;
  for (const std::string& n : cutOffNames) names += (names.empty() ? "" : "・") + n;
  return names.empty() ? names : names + " は、平面図の経路が 24 時間換気の排気まで届いていません（換気経路の表）";
}

std::vector<VentilationUnitNeed> ventilationUnits(const Document& document, bool placed) {
  std::vector<VentilationUnitNeed> units;
  const RoomSchedule schedule = roomSchedule(document);
  std::map<ObjectId, const RoomRow*> rowOf;
  for (const RoomRow& r : schedule.rows) rowOf[r.id] = &r;
  // The room each 居室's way ends in, and the 換気扇 placed there.
  std::map<ObjectId, std::pair<ObjectId, double>> endOf;
  if (placed) {
    const auto paths = ventilationPaths(document);
    std::map<ObjectId, double> fans;
    for (const auto& p : paths) fans[p.room] = p.exhaustM3h;
    for (const auto& p : paths)
      if (!p.pathRooms.empty()) endOf[p.room] = {p.pathRooms.back(), fans.count(p.pathRooms.back()) ? fans.at(p.pathRooms.back()) : 0.0};
  }
  std::map<std::string, std::size_t> byKey;
  std::map<ObjectId, std::size_t> unitOf;
  for (const RoomRow& r : schedule.rows) {
    if (r.daylightKind.empty() || r.daylightKind == "none" || !hchoRouteResult(r).mechanical) continue;
    std::string key = r.fanUnit.empty() ? "#" + r.id : "u:" + r.fanUnit, name = r.fanUnit;
    double flow = r.fanUnit.empty() ? r.fanM3h : 0.0;
    if (placed && r.fanM3h <= 0)
      if (const auto end = endOf.find(r.id); end != endOf.end()) {
        key = "d:" + end->second.first;
        const auto row = rowOf.find(end->second.first);
        name = (row == rowOf.end() ? std::string() : row->second->name) + "の換気扇（平面図）";
        flow = end->second.second;
      }
    const auto [it, added] = byKey.insert({key, units.size()});
    if (added) {
      units.emplace_back();
      units.back().name = name;
      units.back().airflow = flow;
      if (key.rfind("u:", 0) == 0) {
        std::set<double> given;
        for (const RoomRow& o : schedule.rows)
          if (o.fanUnit == r.fanUnit && o.fanM3h > 0) given.insert(o.fanM3h);
        units.back().airflow = given.empty() ? 0.0 : given.size() > 1 ? -1.0 : *given.begin();
      }
    }
    VentilationUnitNeed& u = units[it->second];
    unitOf[r.id] = it->second;
    u.rooms.push_back(r.id);
    u.roomNames.push_back(r.name);
    if (const auto vr = requiredAirflow(r)) {
      u.required += *vr;
      u.volume += roomAirVolume(r);  // lane housefix2
    } else if (u.problem.empty()) {
      u.problem = r.name + " の必要有効換気量を出せません（居室の区分・天井高・室の範囲" + (openVoidOf(r).empty() ? "" : "・上の吹抜けの天井高") + "）";
    }
  }
  // Lane review10: the ways as drawn, once a 換気扇 is on the plans.
  const auto drawn = ventilationPaths(document);
  if (std::any_of(drawn.begin(), drawn.end(), [](const VentilationPathRow& p) { return p.exhaustM3h > 0; }))
    for (const auto& p : drawn)
      if (const auto unit = unitOf.find(p.room); unit != unitOf.end() && !p.reaches) {
        units[unit->second].cutOff.push_back(p.room);
        units[unit->second].cutOffNames.push_back(p.name);
      }
  // Lane codereview2: a room on the way with no ceiling height has no volume and was left out unsaid: the sum is not whole.
  for (const auto& p : drawn) {
    const auto unit = unitOf.find(p.room);
    if (unit == unitOf.end()) continue;
    for (std::size_t k = 1; k < p.pathRooms.size(); ++k) {
      const auto row = rowOf.find(p.pathRooms[k]);
      if (row == rowOf.end() || unitOf.count(p.pathRooms[k])) continue;
      const RoomRow& r = *row->second;
      if (r.wholeHouse == "exclude" || !r.counted || r.centreArea <= 0 || !r.voidOver.empty()) continue;
      const std::string above = openVoidOf(r);  // lane housefix2
      if (r.ceilingHeight > 0 && above.empty()) continue;
      if (std::string& problem = units[unit->second].problem; problem.empty())
        problem = r.name + "（経路）" + (r.ceilingHeight > 0 ? "の上の" + above : std::string()) + "の天井高が未入力で、必要有効換気量の合計を出せません";
    }
  }
  // The rooms counted with the 居室, each on the unit (or the units together) of the 居室 whose way it is.
  std::vector<std::size_t> group(units.size());
  for (std::size_t k = 0; k < group.size(); ++k) group[k] = k;
  const auto root = [&](std::size_t k) {
    while (group[k] != k) k = group[k];
    return k;
  };
  struct Shared {
    std::string name;
    double need;
    std::set<std::size_t> units;
  };
  std::vector<Shared> shared;
  const auto routes = ventilationRoutes(document);
  for (const RoomRow& r : schedule.rows) {
    const auto route = routes.find(r.id);
    if (route == routes.end() || unitOf.count(r.id)) continue;
    std::set<std::size_t> owners;
    if (const auto own = byKey.find("u:" + r.fanUnit); !r.fanUnit.empty() && own != byKey.end()) owners.insert(own->second);
    if (owners.empty())
      for (const ObjectId& from : route->second.from)
        if (const auto of = unitOf.find(from); of != unitOf.end()) owners.insert(of->second);
    // Put in by the person, on no way: the units of its storey, else of the house.
    if (owners.empty())
      for (const auto& [id, k] : unitOf)
        if (rowOf.at(id)->level == r.level) owners.insert(k);
    if (owners.empty())
      for (std::size_t k = 0; k < units.size(); ++k) owners.insert(k);
    if (owners.empty()) continue;
    const double volume = roomAirVolume(r), need = route->second.rate * volume;
    const std::string name = r.name + route->second.mark();
    if (owners.size() == 1) {
      VentilationUnitNeed& u = units[*owners.begin()];
      u.others.push_back(r.id);
      u.otherNames.push_back(name);
      u.required += need;
      u.volume += volume;
      continue;
    }
    for (const std::size_t k : owners) {
      units[k].sharedNames.push_back(name);
      group[root(k)] = root(*owners.begin());
    }
    shared.push_back({name, need, owners});
  }
  for (std::size_t k = 0; k < units.size(); ++k) {
    if (units[k].sharedNames.empty()) continue;
    double flow = 0, need = 0;
    bool known = true;
    for (std::size_t j = 0; j < units.size(); ++j) {
      if (root(j) != root(k)) continue;
      if (j != k) units[k].sharedWith.push_back(units[j].label());
      known = known && units[j].comparable();
      flow += units[j].airflow;
      need += units[j].required;
    }
    for (const Shared& s : shared)
      if (root(*s.units.begin()) == root(k)) need += s.need;
    if (known) units[k].groupAirflow = flow, units[k].groupRequired = need;
  }
  return units;
}

bool ventilationFromPlacedFans(const Document& document) {
  const auto routes = ventilationRoutes(document);
  for (const RoomRow& r : roomSchedule(document).rows)
    if (r.fanM3h > 0 && ((requiredAirflow(r) && r.ceilingHeight > 0 && r.centreArea > 0) || routes.count(r.id))) return false;
  return true;
}

const VentilationUnitNeed* ventilationUnitOf(const std::vector<VentilationUnitNeed>& units, const ObjectId& room) {
  for (const auto& u : units)
    if (std::find(u.rooms.begin(), u.rooms.end(), room) != u.rooms.end() ||
        std::find(u.others.begin(), u.others.end(), room) != u.others.end())
      return &u;
  return nullptr;
}

}  // namespace sbr::doc
