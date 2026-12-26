// docs/lanes/drawpolish1.md: the ventilation's openings to the outside (VentOutlets.h).
#include "sbr/doc/VentOutlets.h"

#include <algorithm>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
bool insidePlan(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
}  // namespace

bool opensOutside(const std::string& kind) { return kind == "supply_vent" || kind == "exhaust_fan" || kind == "range_hood"; }

Status setDeviceOutsideGuard(Modeler& modeler, const ObjectId& id, const std::string& words) {
  const Object* o = modeler.document().find(id);
  if (!o || attr(*o, "kind") != "device") return Status::failure("Not a device");
  if (!opensOutside(attr(*o, "device"))) return Status::failure("外の口の設備は、給気口・換気扇・レンジフードに入れます");
  if (words.find_first_of("\r\n") != std::string::npos) return Status::failure("外の口の設備は1行です");
  if (attr(*o, "device_outside_guard") == words) return Status::success();
  return modeler.setAttribute({id}, "device_outside_guard", words);
}

Status setDeviceAirwork(Modeler& modeler, const ObjectId& id, const std::optional<std::string>& product, const std::optional<std::string>& duct) {
  const Object* o = modeler.document().find(id);
  if (!o || attr(*o, "kind") != "device") return Status::failure("Not a device");
  if (!opensOutside(attr(*o, "device"))) return Status::failure("品番と口径は、給気口・換気扇・レンジフードに入れます");
  const std::pair<const char*, const std::optional<std::string>*> given[] = {{"device_product", &product}, {"device_duct", &duct}};
  for (const auto& [key, words] : given)
    if (*words && ((*words)->size() > 300 || (*words)->find_first_of("\r\n") != std::string::npos)) return Status::failure("品番と口径は1行、100 字までです");
  modeler.history().beginGroup("Edit device");
  for (const auto& [key, words] : given) {
    const Object* now = modeler.document().find(id);
    if (!*words || attr(*now, key) == **words) continue;
    if (const Status done = modeler.setAttribute({id}, key, **words); !done) {
      modeler.history().abortGroup();
      return done;
    }
  }
  modeler.history().endGroup();
  return Status::success();
}

std::vector<VentOutlet> ventOutlets(const Document& document) {
  std::vector<VentOutlet> out;
  const auto rooms = Modeler::roomsIn(document);
  const auto& levels = document.settings().levels;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    if (!opensOutside(d.kind)) continue;
    VentOutlet v;
    v.id = d.id;
    v.kind = v.label = d.kind;
    for (const auto& [key, label] : Modeler::deviceKinds())
      if (key == d.kind) v.label = label;
    if (const Object* o = document.find(d.id)) v.guard = attr(*o, "device_outside_guard"), v.product = attr(*o, "device_product"), v.duct = attr(*o, "device_duct");
    const RoomInfo* best = nullptr;  // the highest floor under it
    for (const RoomInfo& r : rooms)
      if (r.closed && r.centre.size() >= 3 && r.at.Z() < d.position.Z() + 50.0 && insidePlan(r.centre, d.position.X(), d.position.Y()) &&
          (!best || r.at.Z() > best->at.Z()))
        best = &r;
    if (best) {
      v.room = best->name;
      for (const FloorLevel& l : levels)
        if (l.id == best->level) v.level = l.name;
    }
    out.push_back(std::move(v));
  }
  return out;
}

std::vector<std::vector<std::string>> ventOutletRows(const Document& document) {
  struct Row {
    std::string label, guard;
    std::vector<std::pair<std::string, std::vector<std::string>>> places;  // a level and its rooms
    int count = 0;
  };
  std::vector<Row> rows;
  for (const VentOutlet& v : ventOutlets(document)) {
    auto it = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return r.label == v.label && r.guard == v.guard; });
    if (it == rows.end()) it = rows.insert(rows.end(), {v.label, v.guard, {}, 0});
    ++it->count;
    if (v.room.empty()) continue;
    auto at = std::find_if(it->places.begin(), it->places.end(), [&](const auto& p) { return p.first == v.level; });
    if (at == it->places.end()) at = it->places.insert(it->places.end(), {v.level, {}});
    if (std::find(at->second.begin(), at->second.end(), v.room) == at->second.end()) at->second.push_back(v.room);
  }
  std::vector<std::vector<std::string>> out;
  for (const Row& r : rows) {
    std::string where;
    for (const auto& [level, names] : r.places) {
      where += where.empty() ? "" : "、";
      if (!level.empty()) where += level + " ";
      for (std::size_t i = 0; i < names.size(); ++i) where += (i ? "・" : "") + names[i];
    }
    out.push_back({"換気の外の口", r.label + "：雨水の浸入と、ねずみ・虫・ほこり等を防ぐ設備　" + (r.guard.empty() ? "未入力" : r.guard), "―",
                   where.empty() ? "―" : where, "―", std::to_string(r.count), "令第129条の2の5第2項第三号"});
  }
  return out;
}
}  // namespace sbr::doc
