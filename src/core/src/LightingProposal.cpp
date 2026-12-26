// Lane light1 (docs/lanes/light1.md §3): the usual devices of a room (Lighting.h: proposeRoomDevices), by its kind and
// size: a start the person ticks, changes or leaves. The numbers here are habits, not rules: every row says 目安 and why.
#include <algorithm>
#include <cmath>
#include <map>

#include <gp_Vec.hxx>

#include "LightingWalls.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetParts.h"

namespace sbr::doc {
namespace {
using namespace lighting;

// The application's own counts, where no source gives one: said so in the row.
constexpr double kOutletEveryM2 = 4.0;      // an outlet's place for every 4 m2 of a room people live in
constexpr double kLightEveryM2 = 20.0;      // a ceiling light for every 20 m2
constexpr double kDownlightEveryM2 = 4.0;   // a downlight for every 4 m2 of a hall
// A ceiling light and a detector: nearer than the first their symbols meet (at 1:100: 3.7 mm and the words' air) and the
// light is moved, as far as the second. A vent, a fan, a hood (a small symbol without a word) or a wall's detector: less.
constexpr double kMeetsDetector = 500.0, kApartDetector = 700.0;
constexpr double kMeetsOther = 250.0, kApartOther = 450.0;
const char* const kOwnCount = "目安：アプリの仮の数";

const LightRoom* roomById(const LightModel& m, const ObjectId& id) {
  for (const LightRoom& r : m.rooms)
    if (r.id == id) return &r;
  return nullptr;
}

struct Door {
  Wall wall;
  const LightModel::Opening* opening = nullptr;
  double t = 0;                   // its middle along the wall
  const LightRoom* beyond = nullptr;  // the room on its other side; null: outside
};
std::vector<Door> doorsOf(const LightModel& m, const LightRoom& room) {
  std::vector<Door> out;
  for (const Wall& w : wallsOf(room.outline))
    for (const LightModel::Opening& o : m.openings) {
      if (!o.door || std::abs(o.bottom - room.floorZ) > 500.0 || !openingOn(w, o)) continue;
      Door d{w, &o, w.at(o.middle), nullptr};
      const gp_Pnt p = w.point(std::clamp(d.t, 0.0, w.length), room.floorZ + 500.0).Translated(gp_Vec(w.inward) * -(o.depth + 200.0));
      d.beyond = m.roomAt(p);
      if (d.beyond != &room) out.push_back(d);
    }
  return out;
}

// Beside the door on its handle's side, on this wall.
std::optional<double> besideDoor(const LightModel& m, const Wall& wall, const LightModel::Opening& o, double floorZ, double z, double extra = 0) {
  const auto free = freeOn(m, wall, floorZ, z, halfWidth("switch"));
  const double t = wall.at(o.middle), reach = o.width / 2 + 160.0 + extra;
  const double across = -o.normal.Y() * wall.along.X() + o.normal.X() * wall.along.Y();  // Z × normal, along the wall
  int side = o.latch * (across >= 0 ? 1 : -1);
  if (side == 0) side = wall.length - t > t ? 1 : -1;
  for (const int s : {side, -side}) {
    const auto spot = nearestFree(free, t + s * reach);
    if (spot && (*spot - t) * s > 0 && std::abs(*spot - (t + s * reach)) < 500.0) return spot;
  }
  return std::nullopt;
}

// No wall beside the door (it fills its bay, or the corner is right there): the nearest free place round the corner, on
// the handle's side first.
std::optional<std::pair<Wall, double>> nearDoor(const LightModel& m, const LightRoom& room, const Door& d, double z) {
  const LightModel::Opening& o = *d.opening;
  const gp_Vec across(-o.normal.Y(), o.normal.X(), 0);
  std::optional<std::pair<Wall, double>> best;
  double least = 2500.0;
  for (const Wall& w : wallsOf(room.outline)) {
    const auto free = freeOn(m, w, room.floorZ, room.floorZ + z, halfWidth("switch"));
    for (const int side : {1, -1}) {
      const gp_Pnt jamb = o.middle.Translated(across * (side * (o.width / 2)));
      const auto t = nearestFree(free, w.at(jamb));
      if (!t) continue;
      const gp_Pnt at = w.point(*t, 0);
      const double cost = std::hypot(at.X() - jamb.X(), at.Y() - jamb.Y()) + (o.latch != 0 && side != o.latch ? 900.0 : 0.0);
      if (cost < least) least = cost, best = {w, *t};
    }
  }
  return best;
}

// n places down the middle of the room, along its longer way.
std::vector<gp_Pnt> middlePlaces(const LightRoom& room, int n) {
  double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
  for (const gp_Pnt& p : room.outline) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
  const bool wide = x1 - x0 >= y1 - y0;
  std::vector<gp_Pnt> out;
  for (int i = 0; i < n; ++i) {
    const double at = (wide ? x0 : y0) + (wide ? x1 - x0 : y1 - y0) * (i + 0.5) / n;
    // The longest stretch of the room across there (an L-shaped room: in its wider arm).
    std::vector<double> cuts;
    for (std::size_t k = 0, j = room.outline.size() - 1; k < room.outline.size(); j = k++) {
      const gp_Pnt &a = room.outline[j], &b = room.outline[k];
      const double a0 = wide ? a.X() : a.Y(), b0 = wide ? b.X() : b.Y(), a1 = wide ? a.Y() : a.X(), b1 = wide ? b.Y() : b.X();
      if ((a0 > at) != (b0 > at)) cuts.push_back(a1 + (b1 - a1) * (at - a0) / (b0 - a0));
    }
    std::sort(cuts.begin(), cuts.end());
    double best = -1, middle = 0;
    for (std::size_t k = 0; k + 1 < cuts.size(); k += 2)
      if (cuts[k + 1] - cuts[k] > best) best = cuts[k + 1] - cuts[k], middle = (cuts[k] + cuts[k + 1]) / 2;
    if (best > 0) out.push_back(wide ? gp_Pnt(at, middle, room.ceilingZ) : gp_Pnt(middle, at, room.ceilingZ));
  }
  return out;
}

// Lane workfix2 (例題N): the lights' places clear of what the ceiling has already (a detector is often in the very middle):
// the whole row together, so that it stays a row, the least way that does; else each by itself; else as they were.
struct ClearPlaces {
  std::vector<gp_Pnt> at;
  std::vector<double> moved;  // how far each went
  bool left = false;          // one found no clear place
};
ClearPlaces clearPlaces(const Document& document, const LightModel& model, const LightRoom& room, const std::vector<gp_Pnt>& row) {
  const std::vector<Wall> walls = wallsOf(room.outline);
  const auto apart = [](const gp_Pnt& a, const gp_Pnt& b) { return std::hypot(a.X() - b.X(), a.Y() - b.Y()); };
  const auto fromWalls = [&](const gp_Pnt& p) {
    double least = 1e18;
    for (const Wall& w : walls) least = std::min(least, apart(p, w.point(std::clamp(w.at(p), 0.0, w.length), 0)));
    return least;
  };
  std::vector<std::pair<gp_Pnt, bool>> there;  // and whether it is a detector on the ceiling
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    if (isLightDeviceKind(d.kind)) continue;
    const gp_Pnt& v = d.position;
    if (v.Z() < room.floorZ + 1500.0) continue;  // a floor's hatch, an undercut
    // Another storey's: over the floor of a room above (a sloped ceiling's own is higher than the room is said to be).
    if (std::none_of(model.rooms.begin(), model.rooms.end(), [&](const LightRoom& r) { return r.floorZ > room.floorZ + 1500.0 && v.Z() > r.floorZ; }))
      there.push_back({v, Modeler::deviceTakesMount(d.kind) && fromWalls(v) >= 250.0});
  }
  const auto clear = [&](const gp_Pnt& p, double detector, double other) {
    return std::none_of(there.begin(), there.end(), [&](const auto& v) { return apart(p, v.first) < (v.second ? detector : other) - 1.0; });
  };
  const auto stays = [&](const gp_Pnt& p) { return clear(p, kMeetsDetector, kMeetsOther); };
  const auto fits = [&](const gp_Pnt& p) { return clear(p, kApartDetector, kApartOther) && inside(room.outline, p.X(), p.Y()) && fromWalls(p) >= 300.0; };
  ClearPlaces out{row, std::vector<double>(row.size(), 0.0), false};
  if (std::all_of(row.begin(), row.end(), stays)) return out;
  std::vector<gp_Vec> ways;  // the nearest first; straight before slantwise
  for (double d = 100.0; d <= 3000.0; d += 100.0)
    for (const auto& [x, y] : {std::pair{0, 1}, std::pair{0, -1}, std::pair{1, 0}, std::pair{-1, 0}}) ways.push_back(gp_Vec(x * d, y * d, 0));
  for (double d = 100.0; d <= 3000.0; d += 100.0)
    for (const auto& [x, y] : {std::pair{1, 1}, std::pair{-1, 1}, std::pair{1, -1}, std::pair{-1, -1}}) ways.push_back(gp_Vec(x * d, y * d, 0));
  for (const gp_Vec& way : ways)
    if (std::all_of(row.begin(), row.end(), [&](const gp_Pnt& p) { return fits(p.Translated(way)); })) {
      for (std::size_t i = 0; i < row.size(); ++i) out.at[i] = row[i].Translated(way), out.moved[i] = way.Magnitude();
      return out;
    }
  for (std::size_t i = 0; i < row.size(); ++i) {
    if (stays(row[i])) continue;
    const auto way = std::find_if(ways.begin(), ways.end(), [&](const gp_Vec& w) {
      const gp_Pnt p = row[i].Translated(w);
      for (std::size_t j = 0; j < row.size(); ++j)
        if (j != i && apart(p, out.at[j]) < kApartDetector) return false;
      return fits(p);
    });
    if (way == ways.end()) out.left = true;
    else out.at[i] = row[i].Translated(*way), out.moved[i] = way->Magnitude();
  }
  return out;
}

struct Maker {
  const LightModel& model;
  const LightRoom& room;
  RoomDeviceProposal& out;
  std::map<std::string, int> there;  // the groups the room already has
  const std::vector<LightDevice>& placed;  // lane refcompare4: every one of the house

  // Lane codereview4: one there already is of the same place (the room it faces, or outside): the outlet on the other side of the
  // wall, 130 mm away, is another room's. A switch: one of this room's lights (of the lamp outside for the lamp's).
  bool alreadyThere(const std::string& kind, const std::string& purpose, const gp_Pnt& at, const std::optional<gp_Dir>& front) const {
    LightDevice here;
    here.kind = kind;
    here.position = at;
    here.front = front;
    const LightRoom* place = model.roomOf(here);
    const bool isSwitch = kind.rfind("switch", 0) == 0;
    for (const LightDevice& d : placed) {
      if (d.kind != kind || d.position.Distance(at) >= 600.0 || model.roomOf(d) != place) continue;
      if (!isSwitch) return true;
      bool works = false;
      for (const LightDevice& l : placed) {
        if (std::find(l.switches.begin(), l.switches.end(), d.id) == l.switches.end()) continue;
        works = true;
        if (model.roomOf(l) == (purpose == "外灯のスイッチ" ? nullptr : &room)) return true;
      }
      if (!works) return true;
    }
    return false;
  }
  RoomDeviceRow& add(const std::string& kind, const std::string& purpose, const gp_Pnt& at, const std::optional<gp_Dir>& front,
                     double height, const std::string& basis) {
    RoomDeviceRow r;
    r.key = std::to_string(out.rows.size() + 1);
    r.kind = kind;
    r.purpose = purpose;
    r.position = at;
    r.front = front;
    r.height = height;
    r.basis = basis;
    if (const auto it = there.find(kind); it != there.end()) {
      r.on = false;
      r.basis = "この室にすでに " + std::to_string(it->second) + " 個あります。" + r.basis;
    } else if ((kind == "ac_outdoor" && there.count("ac_indoor")) ||
               (lightDeviceKind(kind)->group == "signal" && std::any_of(placed.begin(), placed.end(), [&](const LightDevice& d) { return d.kind == kind; })) ||
               alreadyThere(kind, purpose, at, front)) {
      // Lane refcompare4: what a room has outside itself (the outdoor unit, the lamp over the entrance and its switch): once.
      r.on = false;
      r.basis = "すでに置いてあります。" + r.basis;
    }
    out.rows.push_back(std::move(r));
    return out.rows.back();
  }
  // On the wall, at the height from the room's floor.
  RoomDeviceRow& onWall(const std::string& kind, const std::string& purpose, const Wall& w, double t, double height, const std::string& basis,
                        const LightRoom* of = nullptr) {
    return add(kind, purpose, w.point(t, (of ? *of : room).floorZ + height), w.inward, height, basis);
  }
  std::string heightBasis(const std::string& kind) const { return lightDeviceKind(kind)->basis; }

  // Places for outlets: the ends of the free stretches of the walls (and the middle of a long one), as far from one
  // another and from `away` as they can be.
  std::vector<std::pair<Wall, double>> spread(int n, double height, std::vector<gp_Pnt> away) const {
    struct Spot {
      Wall wall;
      double t;
      gp_Pnt at;
    };
    std::vector<Spot> spots;
    for (const Wall& w : wallsOf(room.outline))
      for (const auto& [a, b] : freeOn(model, w, room.floorZ, room.floorZ + height, 60.0)) {
        if (b - a < 100.0) continue;
        const double in = std::min(200.0, (b - a) / 2);
        for (const double t : {a + in, b - in}) spots.push_back({w, t, w.point(t, 0)});
        if (b - a > 2700.0) spots.push_back({w, (a + b) / 2, w.point((a + b) / 2, 0)});
      }
    std::vector<std::pair<Wall, double>> chosen;
    for (gp_Pnt& p : away) p.SetZ(0);
    while (static_cast<int>(chosen.size()) < n) {
      const Spot* best = nullptr;
      double bestFar = 500.0;  // two outlets nearer than this are one place
      for (const Spot& s : spots) {
        double far = 1e9;
        for (const gp_Pnt& p : away) far = std::min(far, p.Distance(s.at));
        if (far > bestFar + 1.0) bestFar = far, best = &s;
      }
      if (!best) break;
      chosen.push_back({best->wall, best->t});
      away.push_back(best->at);
    }
    return chosen;
  }
};
}  // namespace

void setRowHeight(RoomDeviceRow& row, double height) {
  row.position.SetZ(row.position.Z() + height - row.height);
  row.height = height;
}

Result<RoomDeviceProposal> proposeRoomDevices(const Document& document, const ObjectId& id) {
  using R = Result<RoomDeviceProposal>;
  const LightModel model = lightModel(document);
  const LightRoom* found = roomById(model, id);
  if (!found) return R::failure("壁で囲まれた室ではありません（室を置いてから、その室を選びます）");
  const LightRoom& room = *found;
  RoomDeviceProposal out;
  out.room = room.id;
  out.name = room.name;
  out.kind = room.kind;
  out.areaM2 = room.areaM2;
  const auto placedNow = lightDevicesIn(document);
  Maker make{model, room, out, {}, placedNow};
  for (const LightDevice& d : placedNow) {
    if (model.roomOf(d) != &room) continue;
    // A switch here for the toilet or the bath next door is not this room's.
    bool elsewhere = false, own = false;
    for (const LightDevice& l : placedNow)
      if (std::find(l.switches.begin(), l.switches.end(), d.id) != l.switches.end()) (model.roomOf(l) == &room ? own : elsewhere) = true;
    if (!elsewhere || own) ++make.there[d.kind];
  }

  const auto has = [&](const char* word) { return room.name.find(word) != std::string::npos; };
  const std::string& kind = room.kind;
  if (has("床の間") || has("仏間")) {  // lane refcompare5: whatever its kind: lit and used from the room it opens to
    out.notes.push_back(room.name + "：つづきの室の照明・コンセントを使うことが多いので案はありません（要る時は種類を選んで置きます）");
    return out;
  }
  if (kind == "storage" && (room.areaM2 < 2.0 || has("押入"))) {
    out.notes.push_back(room.name + "：小さい収納なので案はありません（要る時は種類を選んで置きます）");
    return out;
  }
  const bool wet = kind == "bath";
  const bool ld = kind == "living" || (kind == "kitchen" && (has("LD") || has("ＬＤ")));
  const bool lived = ld || kind == "bedroom" || kind == "other_habitable";
  const bool kitchen = kind == "kitchen";
  const bool hall = kind == "hall" || kind == "entrance";

  // ---- the doors: the one people come in by first
  std::vector<Door> doors = doorsOf(model, room);
  const auto rank = [&](const Door& d) {
    if (!d.beyond) return kind == "entrance" ? 0 : 5;
    const std::string& k = d.beyond->kind;
    return k == "hall" || k == "entrance" ? 1 : k == "living" || k == "kitchen" ? 2 : k == "washroom" ? (kind == "bath" ? 0 : 3) : k == "storage" || k == "toilet" || k == "bath" ? 6 : 3;
  };
  std::stable_sort(doors.begin(), doors.end(), [&](const Door& a, const Door& b) { return rank(a) < rank(b); });

  // ---- the switches
  const double switchHeight = lightDeviceKind("switch")->height;
  std::vector<std::string> switches;
  std::vector<gp_Pnt> away;
  if (!doors.empty()) {
    const Door& first = doors.front();
    // A second way in, far off: both switches work the lights (3路).
    const Door* second = nullptr;
    if (ld || hall)
      for (const Door& d : doors)
        if (&d != &first && rank(d) < 5 && d.opening->middle.Distance(first.opening->middle) > 3000.0 && !second) second = &d;
    const std::string type = second ? "switch_3way" : "switch";
    const std::string why = make.heightBasis("switch") + "。位置は出入口の取っ手の側";
    // A bath's and a toilet's: outside, by the door.
    bool placed = false;
    if ((wet || kind == "toilet") && first.beyond)
      for (const Wall& w : wallsOf(first.beyond->outline)) {
        if (placed || !openingOn(w, *first.opening)) continue;
        if (const auto t = besideDoor(model, w, *first.opening, first.beyond->floorZ, first.beyond->floorZ + switchHeight)) {
          switches.push_back(make.onWall(type, "出入口の脇（" + first.beyond->name + " の側）", w, *t, switchHeight,
                                         why + "。浴室・便所は室の外に付けることが多い", first.beyond).key);
          placed = true;
        }
      }
    if ((wet || kind == "toilet") && first.beyond && !placed)
      if (const auto near = nearDoor(model, *first.beyond, first, switchHeight)) {
        switches.push_back(make.onWall(type, "出入口の近く（" + first.beyond->name + " の側）", near->first, near->second, switchHeight,
                                       why + "。浴室・便所は室の外に付けることが多い", first.beyond).key);
        placed = true;
      }
    for (const Door* d : {&first, second}) {
      if (!d || (d == &first && placed)) continue;
      if (const auto t = besideDoor(model, d->wall, *d->opening, room.floorZ, room.floorZ + switchHeight))
        switches.push_back(make.onWall(type, second ? "出入口の脇（2 か所で点滅）" : "出入口の脇", d->wall, *t, switchHeight, why).key);
      else if (const auto near = nearDoor(model, room, *d, switchHeight))
        switches.push_back(make.onWall(type, second ? "出入口の近く（2 か所で点滅）" : "出入口の近く", near->first, near->second, switchHeight, why).key);
      away.push_back(d->wall.point(d->t, 0));
    }
    if (second && switches.size() < 2)
      for (RoomDeviceRow& r : out.rows) r.kind = "switch";
  }
  if (switches.empty()) {
    const auto spot = make.spread(1, switchHeight, {});
    if (!spot.empty())
      switches.push_back(make.onWall("switch", "壁（出入口が読めない）", spot.front().first, spot.front().second, switchHeight, make.heightBasis("switch")).key);
    out.notes.push_back("出入口（建具）が見つからないので、スイッチの位置は動かしてください");
  }

  // ---- the lights
  {
    const bool down = hall || kind == "toilet" || kind == "washroom" || kind == "storage";
    const double every = down ? kDownlightEveryM2 : kLightEveryM2;
    const int n = std::clamp(static_cast<int>(std::ceil(room.areaM2 / every - 0.15)), 1, down ? 6 : 4);
    // No ceiling under the hole of the floor above (the stair's, a 吹抜): none proposed there.
    std::vector<FloorHole> holes;
    if (room.storey >= 0 && floorLevelStorey(model.storeys[static_cast<std::size_t>(room.storey)].first) == 1 && kind != "storage")
      for (const FloorHole& hole : floorHoles(document, "second_floor"))
        for (const auto& part : holeWithoutCeiling(document, hole, room.ceilingZ)) holes.push_back({part, hole.stair, hole.given});  // lane housefix1
    bool underHole = false;
    std::vector<gp_Pnt> middles;
    for (const gp_Pnt& p : middlePlaces(room, n)) {
      if (std::any_of(holes.begin(), holes.end(), [&](const FloorHole& h) {
            return p.X() > h.at[0] - 100 && p.X() < h.at[2] + 100 && p.Y() > h.at[1] - 100 && p.Y() < h.at[3] + 100;
          })) {
        underHole = true;
        continue;
      }
      middles.push_back(p);
    }
    const ClearPlaces places = clearPlaces(document, model, room, middles);
    for (std::size_t i = 0; i < places.at.size(); ++i) {
      const gp_Pnt& p = places.at[i];
      RoomDeviceRow& r = make.add(down ? "downlight" : "ceiling_light", wet ? "浴室の照明（防湿・防雨形）" : "室の照明", p, std::nullopt,
                                  room.ceilingZ - room.floorZ,
                                  std::string(kOwnCount) + "（" + std::to_string(std::lround(every)) + " ㎡ に 1 台）。明るさは器具の光束で決める" +
                                      (places.moved[i] > 0 ? "。感知器・換気口をよけて、中央から " + std::to_string(std::lround(places.moved[i])) + " mm ずらした位置" : ""));
      r.switches = switches;
    }
    if (places.left) out.notes.push_back("感知器・換気口と照明が近すぎます（よける場所がありません）。照明の位置を動かしてください");
    if (underHole) out.notes.push_back("階段・吹抜の下には天井が無いので、照明を置いていません。壁付けか上の階の天井の照明を足します");
    if (wet) out.notes.push_back("ユニットバスは照明が付く製品が多いので、製品の仕様を見て、二重なら外します");
    if (!room.ceilingGiven) out.notes.push_back("天井高さが未入力なので、照明は床から 2,400 に置く案です");
  }
  if (kind == "entrance" && !doors.empty() && !doors.front().beyond) {
    const Door& d = doors.front();
    for (const OuterWall& o : outerWalls(model, room.storey)) {
      if (!openingOn(o.wall, *d.opening)) continue;
      const double height = lightDeviceKind("wall_light")->height;
      const auto free = freeOn(model, o.wall, room.floorZ, room.floorZ + height, halfWidth("wall_light"));
      const double t = o.wall.at(d.opening->middle);
      auto spot = nearestFree(free, t + d.opening->width / 2 + 250.0);
      if (!spot) continue;
      RoomDeviceRow& lamp = make.onWall("wall_light", "玄関の外灯", o.wall, *spot, height, make.heightBasis("wall_light"));
      const std::string lampKey = lamp.key;
      if (const auto s = besideDoor(model, d.wall, *d.opening, room.floorZ, room.floorZ + switchHeight, 150.0)) {
        const std::string sw = make.onWall("switch", "外灯のスイッチ", d.wall, *s, switchHeight, make.heightBasis("switch")).key;
        for (RoomDeviceRow& r : out.rows)
          if (r.key == lampKey) r.switches = {sw};
      }
      break;
    }
  }

  // Lane refcompare5: the intercom at the entrance's door, its main unit where people are, the water heater's remote.
  if (kind == "entrance" && !doors.empty() && !doors.front().beyond)
    for (const OuterWall& o : outerWalls(model, room.storey)) {
      const LightModel::Opening& door = *doors.front().opening;
      if (!openingOn(o.wall, door)) continue;
      const double height = lightDeviceKind("intercom_door")->height, t = o.wall.at(door.middle);
      const auto free = freeOn(model, o.wall, room.floorZ, room.floorZ + height, halfWidth("intercom_door"));
      const double side = door.latch * (-door.normal.Y() * o.wall.along.X() + door.normal.X() * o.wall.along.Y() >= 0 ? 1 : -1) < 0 ? -1.0 : 1.0;
      if (const auto spot = nearestFree(free, t + side * (door.width / 2 + 200.0)); spot && std::abs(*spot - t) < 1500.0)
        make.onWall("intercom_door", "玄関の外", o.wall, *spot, height, make.heightBasis("intercom_door"));
      break;
    }
  if (ld || kitchen) {
    const auto by = [&](const std::string& what, const std::string& purpose, double along) {
      const double height = lightDeviceKind(what)->height;
      std::optional<std::pair<Wall, double>> spot;
      for (const Door& d : doors) {
        if (spot) break;
        if (const auto t = besideDoor(model, d.wall, *d.opening, room.floorZ, room.floorZ + height, along)) spot = {d.wall, *t};
      }
      if (!spot)
        if (const auto any = make.spread(1, height, away); !any.empty()) spot = any.front();
      if (!spot) return;
      make.onWall(what, purpose, spot->first, spot->second, height, make.heightBasis(what));
    };
    // One of each in the house: in the living room when there is one, the remote in the kitchen.
    const bool living = std::any_of(model.rooms.begin(), model.rooms.end(), [](const LightRoom& r) { return r.kind == "living"; });
    const auto isKitchen = [](const LightRoom& r) { return r.kind == "kitchen" || r.name.find("キッチン") != std::string::npos || r.name.find("台所") != std::string::npos || r.name.find("LDK") != std::string::npos || r.name.find("ＬＤＫ") != std::string::npos; };
    if (ld || !living) by("intercom_main", "スイッチの並び", 200.0);
    if (isKitchen(room)) by("heater_remote", "台所のリモコン（浴室の物は給湯器・ユニットバスの製品による）", 400.0);
  }

  // ---- the outlets
  const std::string low = make.heightBasis("outlet");
  const double lowHeight = lightDeviceKind("outlet")->height;
  if (lived) {
    const int n = std::clamp(static_cast<int>(std::ceil(room.areaM2 / kOutletEveryM2)), 2, 8);
    bool first = true;
    for (const auto& [w, t] : make.spread(n, lowHeight, away)) {
      RoomDeviceRow& r = make.onWall("outlet", first ? "一般（テレビのまわりなど）" : "一般", w, t, lowHeight,
                                     std::string(kOwnCount) + "（4 ㎡ に 1 か所、最低 2 か所）。" + low);
      r.count = 2;
      away.push_back(w.point(t, 0));
      if (first && (ld || kind == "bedroom")) {
        // The television and the network beside the first one.
        const auto free = freeOn(model, w, room.floorZ, room.floorZ + lowHeight, 60.0);
        for (const auto& [port, step] : std::vector<std::pair<std::string, double>>{{"tv_outlet", 150.0}, {"data_outlet", 300.0}}) {
          const double side = w.length - t > t ? 1.0 : -1.0;
          if (const auto s = nearestFree(free, t + side * step); s && std::abs(*s - (t + side * step)) < 1.0) {
            RoomDeviceRow& p = make.onWall(port, "コンセントの横", w, *s, lowHeight, "目安：テレビ・机の位置に合わせる。" + low);
            p.on = p.on && ld;
          }
        }
        first = false;
      }
      first = false;
    }
  }
  if (kitchen) {
    const auto fridge = make.spread(1, 1900.0, away);
    for (const auto& [w, t] : fridge) {
      RoomDeviceRow& r = make.onWall("outlet", "冷蔵庫", w, t, 1900.0, "目安：冷蔵庫の上に出る高さ。位置は冷蔵庫の置き場所に合わせる");
      r.earth = true;
      away.push_back(w.point(t, 0));
    }
    for (const auto& [w, t] : make.spread(2, 1100.0, away)) {
      RoomDeviceRow& r = make.onWall("outlet", "調理家電", w, t, 1100.0, "目安：作業台の上に出る高さ。" + std::string(kOwnCount) + "（2 か所）");
      r.count = 2;
      r.earth = true;
      away.push_back(w.point(t, 0));
    }
  }
  // Beside a fixture of the room: on the wall behind it, or the nearest.
  const auto nearFixture = [&](const std::string& fixture, const std::string& purpose, double height, int count, const std::string& basis) {
    for (const LightModel::Fixture& f : model.fixtures) {
      if (f.kind != fixture || f.outline.empty() || std::abs(f.outline.front().Z() - room.floorZ) > 700.0) continue;
      gp_Pnt c(0, 0, 0);
      for (const gp_Pnt& p : f.outline) c.Translate(gp_Vec(p.X(), p.Y(), 0) / static_cast<double>(f.outline.size()));
      if (!inside(room.centre, c.X(), c.Y())) continue;
      const auto fit = fitLightDevice(model, "outlet", gp_Pnt(c.X(), c.Y(), model.storeys[static_cast<std::size_t>(room.storey)].second), height);
      if (!fit) continue;
      RoomDeviceRow& r = make.add("outlet", purpose, fit->position, fit->front, height, basis);
      r.earth = true;
      r.count = count;
      away.push_back(gp_Pnt(fit->position.X(), fit->position.Y(), 0));
      return true;
    }
    return false;
  };
  const auto anywhere = [&](const std::string& purpose, double height, int count, bool earth, const std::string& basis) {
    for (const auto& [w, t] : make.spread(1, height, away)) {
      RoomDeviceRow& r = make.onWall("outlet", purpose, w, t, height, basis);
      r.earth = earth;
      r.count = count;
      away.push_back(w.point(t, 0));
    }
  };
  if (kind == "washroom") {
    const std::string basin = "目安：洗面台の上に出る高さ（洗面化粧台にコンセントが付く製品もある）", wash = "目安：洗濯機の上に出る高さ";
    if (!nearFixture("washbasin", "洗面台の横", 1100.0, 2, basin)) anywhere("洗面台の横", 1100.0, 2, true, basin);
    if (!nearFixture("laundry_pan", "洗濯機", 1100.0, 1, wash)) anywhere("洗濯機", 1100.0, 1, true, wash);
  } else if (kind == "toilet") {
    const std::string seat = "目安：温水洗浄便座の電源（便器の製品の指定の位置に合わせる）";
    if (!nearFixture("toilet", "温水洗浄便座", 300.0, 1, seat)) anywhere("温水洗浄便座", 300.0, 1, true, seat);
  } else if (hall) {
    anywhere("掃除機など", lowHeight, 2, false, std::string(kOwnCount) + "（1 か所）。" + low);
  } else if (!lived && !kitchen && !wet) {
    anywhere("一般", lowHeight, 2, false, std::string(kOwnCount) + "（1 か所）。" + low);
  }

  // ---- the air conditioner: on an outer wall, its outlet beside it, the outdoor unit under it on the ground
  if (lived && room.areaM2 >= 6.0) {
    const double height = std::min(lightDeviceKind("ac_indoor")->height, room.ceilingZ - room.floorZ - 250.0);
    struct Spot {
      Wall wall;
      double t = 0, far = -1;
    } best;
    for (const Wall& w : wallsOf(room.outline))
      for (const auto& [a, b] : freeOn(model, w, room.floorZ, room.floorZ + height, halfWidth("ac_indoor") + 60.0))
        for (const double t : {std::min(a + 100.0, b), std::max(b - 100.0, a)}) {
          const gp_Pnt beyond = w.point(t, room.floorZ + 500.0).Translated(gp_Vec(w.inward) * -450.0);
          if (model.roomAt(beyond)) continue;
          double far = 1e6;
          if (!doors.empty()) far = w.point(t, 0).Distance(gp_Pnt(doors.front().opening->middle.X(), doors.front().opening->middle.Y(), 0));
          if (far > best.far) best = {w, t, far};
        }
    if (best.far < 0) {
      out.notes.push_back("エアコンを付けられる外壁の空きがありません（配管が外へ出る壁を選んで置きます）");
    } else {
      make.onWall("ac_indoor", "室のエアコン", best.wall, best.t, height, make.heightBasis("ac_indoor") + "。能力は室の広さと断熱で決める");
      const auto free = freeOn(model, best.wall, room.floorZ, room.floorZ + height, 60.0);
      for (const double side : {1.0, -1.0})
        if (const auto t = nearestFree(free, best.t + side * 540.0); t && std::abs(*t - (best.t + side * 540.0)) < 1.0) {
          RoomDeviceRow& r = make.onWall("outlet", "エアコン専用", best.wall, *t, height, "目安：室内機の横。電圧・形はエアコンの製品で決める");
          r.earth = true;
          break;
        }
      const gp_Pnt at = best.wall.point(best.t, 0);
      bool stood = false;
      std::vector<gp_Pnt> units;  // the ones there already (another room's, another storey's)
      for (const LightDevice& u : lightDevicesIn(document))
        if (u.kind == "ac_outdoor") units.push_back(u.position);
      for (int k = 0; k < 7 * 7 && !stood; ++k) {
        const double d = 700.0 + 600.0 * (k % 7), side = (k / 7 % 2 ? 1 : -1) * ((k / 7 + 1) / 2) * 1000.0;  // beside it in turn
        const gp_Pnt pick(at.X() - best.wall.inward.X() * d + best.wall.along.X() * side,
                          at.Y() - best.wall.inward.Y() * d + best.wall.along.Y() * side, model.storeys.front().second);
        if (const auto fit = fitLightDevice(model, "ac_outdoor", pick); fit && fit->position.Distance(gp_Pnt(at.X(), at.Y(), fit->position.Z())) < 4500.0 &&
            std::none_of(units.begin(), units.end(), [&](const gp_Pnt& u) { return u.Distance(fit->position) < 950.0; })) {
          make.add("ac_outdoor", "室外機", fit->position, fit->front, 0, "目安：室内機の真下の地面。壁との空き・風の向きは製品の据付説明書で確かめる");
          stood = true;
        }
      }
      if (!stood) out.notes.push_back("室外機の置き場所が見つからないので、別に置いてください");
    }
  }
  out.notes.push_back("数と高さは目安です（決まりではありません）。使い方に合わせて直してください");
  return out;
}

Result<std::vector<ObjectId>> applyRoomDevices(Modeler& modeler, const RoomDeviceProposal& proposal, const std::set<std::string>& edited,
                                               bool proposed) {
  using R = Result<std::vector<ObjectId>>;
  std::map<std::string, ObjectId> made;
  std::vector<ObjectId> out;
  modeler.history().beginGroup("Place room devices");
  const auto fail = [&](const std::string& why) {
    modeler.history().abortGroup();
    return R::failure(why);
  };
  for (const RoomDeviceRow& r : proposal.rows) {
    if (!r.on) continue;
    LightDeviceInput in;
    in.kind = r.kind;
    in.position = r.position;
    in.front = r.front;
    in.count = r.count;
    in.earth = r.earth;
    in.weatherproof = r.weatherproof;
    if (r.kind == "outlet" && r.purpose.rfind("一般", 0) != 0) in.use = r.purpose;  // lane refcompare5
    const LightDeviceKind* kind = lightDeviceKind(r.kind);
    in.guide = kind && kind->place == "wall" && !edited.count(r.key);
    if (proposed) in.proposed = true;
    const auto id = placeLightDevice(modeler, in);
    if (!id) return fail(r.purpose + "：" + id.error());
    made[r.key] = id.value();
    out.push_back(id.value());
  }
  if (out.empty()) return fail("置く物が選ばれていません");
  for (const RoomDeviceRow& r : proposal.rows) {
    if (!r.on || r.switches.empty()) continue;
    std::vector<ObjectId> by;
    for (const std::string& key : r.switches)
      if (const auto it = made.find(key); it != made.end()) by.push_back(it->second);
    if (by.empty()) continue;
    if (const Status ok = setLightSwitches(modeler, {made.at(r.key)}, by); !ok) return fail(ok.message());
  }
  modeler.history().endGroup();
  return out;
}

namespace {
bool anyOn(const RoomDeviceProposal& p) {
  return std::any_of(p.rows.begin(), p.rows.end(), [](const RoomDeviceRow& r) { return r.on; });
}
}  // namespace

std::vector<RoomDeviceProposal> proposeHouseDevices(const Document& document) {
  std::vector<RoomDeviceProposal> out;
  LightModel model = lightModel(document);
  std::stable_sort(model.rooms.begin(), model.rooms.end(), [](const LightRoom& a, const LightRoom& b) { return a.storey < b.storey; });
  for (const LightRoom& r : model.rooms)
    if (auto p = proposeRoomDevices(document, r.id); p && anyOn(*p)) out.push_back(std::move(*p));
  return out;
}

Result<std::vector<ObjectId>> applyHouseDevices(Modeler& modeler, const std::vector<ObjectId>& rooms) {
  using R = Result<std::vector<ObjectId>>;
  std::vector<ObjectId> out;
  modeler.history().beginGroup("Place house devices");
  for (const ObjectId& id : rooms) {
    const auto p = proposeRoomDevices(modeler.document(), id);
    if (!p) {
      modeler.history().abortGroup();
      return R::failure(p.error());
    }
    if (!anyOn(*p)) continue;
    const auto made = applyRoomDevices(modeler, *p, {}, true);
    if (!made) {
      modeler.history().abortGroup();
      return R::failure(p->name + "：" + made.error());
    }
    out.insert(out.end(), made->begin(), made->end());
  }
  if (out.empty()) {
    modeler.history().abortGroup();
    return R::failure("案のある室がありません（室が無いか、もう器具が置いてあります）");
  }
  modeler.history().endGroup();
  return out;
}

Result<int> confirmLightDevices(Modeler& modeler, const std::vector<ObjectId>& ids) {
  std::vector<ObjectId> still;
  for (const LightDevice& d : lightDevicesIn(modeler.document()))
    if (d.proposed && std::find(ids.begin(), ids.end(), d.id) != ids.end()) still.push_back(d.id);
  if (still.empty()) return Result<int>::failure("案の印の付いた器具がありません");
  if (const Status ok = modeler.setAttribute(still, "device_proposed", ""); !ok) return Result<int>::failure(ok.message());
  return static_cast<int>(still.size());
}

int proposedLightDevices(const Document& document) {
  const auto all = lightDevicesIn(document);
  return static_cast<int>(std::count_if(all.begin(), all.end(), [](const LightDevice& d) { return d.proposed; }));
}

std::string proposedDevicesNote(int count) {
  if (count <= 0) return {};
  return "【案】" + std::to_string(count) + " 個は、室の種類と広さから出した案のままで、人がまだ確かめていない（位置・数・高さとも決定ではない）。";
}

}  // namespace sbr::doc
