// Lane houses5: see PlanPlaces.h.
#include "sbr/doc/PlanPlaces.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3

#include <Bnd_Box.hxx>
#include <gp_Vec.hxx>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <variant>

#include "sbr/doc/Schedules.h"

namespace sbr::doc {
using nlohmann::json;

const char* const kRoomColumnsItem = "室の中に立つ柱";
const char* const kStrayDevicesItem = "建物から離れた機器";

namespace {
bool insideOutline(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt& a = outline[i];
    const gp_Pnt& b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

std::string attributeText(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::string grouped(double mm) {
  const long long n = std::llround(mm);
  std::string digits = std::to_string(n < 0 ? -n : n);
  for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3) digits.insert(static_cast<std::size_t>(at), ",");
  return (n < 0 ? "-" : "") + digits;
}

std::string metres(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, mm < 10000 ? "%.1f m" : "%.0f m", mm / 1000);
  return b;
}

// Whether the columns' grid point (i, j) is asked for by hand in that storey (the frame's inputs: columns).
bool askedColumn(const json& inputs, int i, int j, int storey) {
  if (!inputs.is_object() || !inputs.contains("columns") || !inputs.at("columns").is_array()) return false;
  for (const json& node : inputs.at("columns")) {
    const bool object = node.is_object() && node.contains("at");
    const json& pair = object ? node.at("at") : node;
    if (!pair.is_array() || pair.size() != 2 || !pair[0].is_number_integer() || !pair[1].is_number_integer()) continue;
    if (pair[0].get<int>() != i || pair[1].get<int>() != j) continue;
    if (!object || !node.contains("storey") || !node.at("storey").is_number_integer() || node.at("storey").get<int>() == storey) return true;
  }
  return false;
}
}  // namespace

std::size_t letterCount(const std::string& text) {
  return static_cast<std::size_t>(
      std::count_if(text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

StoreyRooms::StoreyRooms(const Document& document) {
  std::vector<double> floors;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) floors.push_back(l.elevation);
  if (floors.empty())
    for (const FloorLevel& l : document.settings().levels) floors.push_back(l.elevation);
  std::sort(floors.begin(), floors.end());
  for (RoomInfo& r : Modeler::roomsIn(document)) {
    if (!r.closed || r.centre.size() < 3) continue;
    Room room;
    room.z0 = r.at.Z() - 1.0;
    room.z1 = r.at.Z() + 3000.0;
    for (const double f : floors)
      if (f > r.at.Z() + 1.0) {
        room.z1 = f;
        break;
      }
    room.info = std::move(r);
    rooms_.push_back(std::move(room));
  }
}

const RoomInfo* StoreyRooms::at(const gp_Pnt& p) const {
  for (const Room& r : rooms_)
    if (p.Z() >= r.z0 && p.Z() < r.z1 && insideOutline(r.info.centre, p.X(), p.Y())) return &r.info;
  return nullptr;
}

const RoomInfo* StoreyRooms::of(const Modeler::DeviceInfo& d) const {
  if (const RoomInfo* room = at(d.position)) return room;
  if (!d.airflow || (d.kind != "supply_vent" && d.kind != "exhaust_fan" && d.kind != "range_hood")) return nullptr;
  return at(d.position.Translated(gp_Vec(*d.airflow) * (d.kind == "supply_vent" ? 400.0 : -400.0)));
}

std::string RoomColumn::words() const {
  return (level.empty() ? std::string() : level + " ") + roomName + " の中（X " + grouped(x) + "・Y " + grouped(y) + "）：" +
         (joint ? "長い梁を継ぐために足した柱" : "架構が通り芯の交点に立てた柱");
}

std::vector<RoomColumn> columnsInRooms(const Document& document) {
  struct Post {
    const Object* object;
    ObjectId frame;
    Bnd_Box box;
  };
  std::vector<Post> posts;
  std::map<ObjectId, json> inputs;  // of each frame
  for (const Object& o : document.objects()) {
    const std::string kind = attributeText(o, "kind");
    if ((kind != "column" && kind != "through_column") || o.shape.IsNull()) continue;
    const std::string key = attributeText(o, "frame_key");
    int i = 0, j = 0, storey = 0;
    if (std::sscanf(key.c_str(), "column/%d/%d/%d", &i, &j, &storey) != 3) continue;  // drawn by hand: the person's own
    const Object* root = nullptr;
    for (const Object* up = &o; up && !root; up = up->parent.empty() ? nullptr : document.find(up->parent))
      if (const auto* g = std::get_if<GroupNode>(&up->recipe.base); g && !g->constructionFrame.empty()) root = up;
    if (!root) continue;
    if (!inputs.count(root->id)) {
      const json manifest = json::parse(std::get<GroupNode>(root->recipe.base).constructionFrame, nullptr, false);
      inputs[root->id] = manifest.is_object() ? manifest.value("inputs", json::object()) : json::object();
    }
    if (askedColumn(inputs.at(root->id), i, j, storey)) continue;
    const Bnd_Box box = construction::lineBounds(document, o);
    if (!box.IsVoid()) posts.push_back({&o, root->id, box});
  }
  std::vector<RoomColumn> out;
  if (posts.empty()) return out;
  const StoreyRooms rooms(document);
  if (rooms.empty()) return out;
  for (const Post& p : posts) {
    const gp_Pnt lo = p.box.CornerMin(), hi = p.box.CornerMax();
    const double x = (lo.X() + hi.X()) / 2, y = (lo.Y() + hi.Y()) / 2, middle = (lo.Z() + hi.Z()) / 2;
    const RoomInfo* room = rooms.at(gp_Pnt(x, y, middle));
    if (!room) continue;
    // In a wall, or standing against one: no post in the middle of the room. Looked at low (a wall of half height) and at the middle.
    const std::array<gp_Pnt, 5> plan{gp_Pnt(x, y, 0), gp_Pnt(lo.X(), lo.Y(), 0), gp_Pnt(hi.X(), lo.Y(), 0), gp_Pnt(hi.X(), hi.Y(), 0),
                                     gp_Pnt(lo.X(), hi.Y(), 0)};
    bool atWall = false;
    for (const double z : {room->at.Z() + 100.0, middle})
      for (const gp_Pnt& q : plan) {
        if (atWall) break;
        const auto walls = Modeler::wallsAtPoint(document, gp_Pnt(q.X(), q.Y(), z));
        atWall = std::any_of(walls.begin(), walls.end(), [](const auto& w) { return w.inside; });
      }
    if (atWall) continue;
    RoomColumn c;
    c.id = p.object->id;
    c.frame = p.frame;
    c.room = room->id;
    c.roomName = room->name;
    for (const FloorLevel& l : document.settings().levels)
      if (l.id == room->level) c.level = levelLabel(document, l.name);
    c.x = x;
    c.y = y;
    c.joint = !attributeText(*p.object, "beam_support").empty();
    out.push_back(std::move(c));
  }
  return out;
}

std::string roomColumnsWords(const std::vector<RoomColumn>& columns) {
  if (columns.empty()) return {};
  std::string text = "壁の無い所に、アプリが立てた柱が " + std::to_string(columns.size()) + " 本あります（頼まれた柱ではありません）：";
  const std::size_t shown = std::min<std::size_t>(columns.size(), 12);
  for (std::size_t i = 0; i < shown; ++i) text += "\n・" + columns[i].words();
  if (columns.size() > shown) text += "\n・ほか " + std::to_string(columns.size() - shown) + " 本";
  const bool joint = std::any_of(columns.begin(), columns.end(), [](const RoomColumn& c) { return c.joint; });
  const bool other = std::any_of(columns.begin(), columns.end(), [](const RoomColumn& c) { return !c.joint; });
  text += "\n直し方：";
  if (joint)
    text += "梁を継ぐ柱は、「定尺」を梁より長くするか、「継ぐ所が無い梁の下に柱を足す」を外すと無くなります（外すと、継手が支えの無い所に残ると警告します）。"
            "柱の下に壁を立ててもよいです。";
  if (other) text += "通り芯の交点の柱は、2 階の外周の下に壁を立てるか、「壁から架構を作る」で作り直すと、室の中には立ちません。";
  text += "この位置でよければ、架構の「柱を追加」でその点を指定すると、頼んだ柱になってこの行から消えます"
          "（AI は generate_frame の stock_length・beam_supports・columns）。";
  return text;
}

std::optional<double> deviceOffHouse(const Document& document, const Modeler::DeviceInfo& device) {
  static const std::set<std::string> outdoors{"service_point", "power_meter", "water_meter", "stop_valve", "outdoor_tap", "gas_meter",
                                              "cleanout",      "trap",        "water_heater", "ac_outdoor", "drain_stack", "vent_pipe",
                                              "intercom_door", "gate_light", "garden_light", "site_outlet", "nameplate", "mailbox", "ground_tap"};  // lane exterior3
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  const auto add = [&](const gp_Pnt& a, const gp_Pnt& b) {
    x0 = std::min({x0, a.X(), b.X()}), y0 = std::min({y0, a.Y(), b.Y()});
    x1 = std::max({x1, a.X(), b.X()}), y1 = std::max({y1, a.Y(), b.Y()});
  };
  for (const Object& o : document.objects()) {
    if (attributeText(o, "kind") != "wall" || o.shape.IsNull()) continue;
    const Bnd_Box b = construction::lineBounds(document, o);
    if (!b.IsVoid()) add(b.CornerMin(), b.CornerMax());
  }
  if (x0 > x1) return std::nullopt;  // no house to be off
  double slack = 1000.0;  // a hood's end or a lamp under the eaves
  if (outdoors.count(device.kind) || standFaceAt(standFaces(document), device.position, 100.0)) {  // (lane exterior3: or on a 門柱, a 塀)
    slack = 20000.0;
    if (const auto& site = document.settings().siteBoundary)
      if (const auto line = document.siteBoundaryGeometry(site->outline))
        for (const gp_Pnt& p : line->vertices) add(p, p);
  }
  const double dx = std::max({x0 - device.position.X(), device.position.X() - x1, 0.0});
  const double dy = std::max({y0 - device.position.Y(), device.position.Y() - y1, 0.0});
  const double off = std::hypot(dx, dy);
  return off > slack ? std::optional<double>(off) : std::nullopt;
}

void addPlanPlaceChecks(const Document& document, std::vector<PermitCheck>& out) {
  if (const auto columns = columnsInRooms(document); !columns.empty()) {
    std::vector<ObjectId> ids;
    for (const RoomColumn& c : columns) ids.push_back(c.id);
    out.push_back({kRoomColumnsItem, "要確認", roomColumnsWords(columns), ids, true});
  }
  std::string list;
  std::vector<ObjectId> ids;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    const auto off = deviceOffHouse(document, d);
    if (!off) continue;
    std::string label = d.kind;
    for (const auto& [key, text] : Modeler::deviceKinds())
      if (key == d.kind) label = text;
    ids.push_back(d.id);
    if (ids.size() <= 12)
      list += "\n・" + label + "（X " + grouped(d.position.X()) + "・Y " + grouped(d.position.Y()) + "）：建物から " + metres(*off);
  }
  if (!ids.empty())
    out.push_back({kStrayDevicesItem, "要確認",
                   "建物から離れた所に置いた機器が " + std::to_string(ids.size()) + " 個あります。位置の数の打ち間違いかもしれません：" + list +
                       (ids.size() > 12 ? "\n・ほか " + std::to_string(ids.size() - 12) + " 個" : std::string()) +
                       "\n直し方：選んで動かすか、消して置き直します（AI は change_device の position）。",
                   ids, true});
}
}  // namespace sbr::doc
