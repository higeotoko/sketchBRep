// Lane wallsfirst2 (see DeviceFit.h).
#include "sbr/DeviceFit.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::construction {
namespace {
using nlohmann::json;
using doc::ObjectId;
using Device = doc::Modeler::DeviceInfo;

const std::map<std::string, std::string> kNames{{"supply_vent", "給気口"}, {"exhaust_fan", "換気扇"}, {"smoke_detector", "煙式の感知器"}, {"heat_detector", "熱式の感知器"}};

json xyz(const gp_Pnt& p) { return {std::round(p.X()), std::round(p.Y()), std::round(p.Z())}; }

bool inside(const std::vector<gp_Pnt>& poly, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
    if ((poly[i].Y() > y) != (poly[j].Y() > y) && x < (poly[j].X() - poly[i].X()) * (y - poly[i].Y()) / (poly[j].Y() - poly[i].Y()) + poly[i].X()) in = !in;
  return in;
}

double toEdges(const std::vector<gp_Pnt>& poly, double x, double y) {
  double best = 1e300;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const double ax = poly[j].X(), ay = poly[j].Y(), dx = poly[i].X() - ax, dy = poly[i].Y() - ay, l2 = dx * dx + dy * dy;
    const double t = l2 > 0 ? std::clamp(((x - ax) * dx + (y - ay) * dy) / l2, 0.0, 1.0) : 0.0;
    best = std::min(best, std::hypot(ax + t * dx - x, ay + t * dy - y));
  }
  return best;
}

const std::vector<gp_Pnt>& outlineOf(const doc::RoomInfo& r) { return r.innerKnown && r.inner.size() >= 3 ? r.inner : r.centre; }

std::optional<Device> deviceOf(const doc::Document& d, const ObjectId& id) {
  for (const Device& one : doc::Modeler::devicesIn(d))
    if (one.id == id) return one;
  return std::nullopt;
}

struct Spot {
  gp_Pnt at;
  std::string mount;
};

// Where a detector may hang in a room, the best first: on the ceiling, the nearest to `from` of a 150 mm raster well inside; then
// (a narrow corridor has no point 0.6 m from both walls) on a wall, `drop` under the ceiling.
std::vector<Spot> spotsIn(const doc::RoomInfo& room, double ceilingZ, const gp_Pnt& from) {
  constexpr double kStep = 150, kDrop = 300;  // (0.15 to 0.5 m under the ceiling: 省令第138号 第7条第2号; the check has the last word)
  const auto& poly = outlineOf(room);
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const gp_Pnt& p : poly) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
  std::vector<std::pair<double, Spot>> ceiling, wall;
  for (double x = x0 + kStep / 2; x < x1; x += kStep)
    for (double y = y0 + kStep / 2; y < y1; y += kStep) {
      if (!inside(poly, x, y)) continue;
      const double away = toEdges(poly, x, y), far = std::hypot(x - from.X(), y - from.Y());
      if (away >= 600) ceiling.push_back({far, {gp_Pnt(std::round(x), std::round(y), ceilingZ), "ceiling"}});
    }
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const gp_Vec along(poly[j], poly[i]);
    const double length = along.Magnitude();
    if (length < 300) continue;
    const gp_Vec u = along / length;
    gp_Vec in(-u.Y(), u.X(), 0);
    const gp_Pnt mid = poly[j].Translated(along * 0.5);
    if (!inside(poly, mid.X() + in.X() * 5, mid.Y() + in.Y() * 5)) in.Reverse();
    for (double t = 150; t < length - 100; t += 2 * kStep) {
      const gp_Pnt p = poly[j].Translated(u * t + in * 25);
      wall.push_back({std::hypot(p.X() - from.X(), p.Y() - from.Y()), {gp_Pnt(std::round(p.X()), std::round(p.Y()), ceilingZ - kDrop), "wall"}});
    }
  }
  const auto nearer = [](const auto& a, const auto& b) { return a.first < b.first; };
  std::stable_sort(ceiling.begin(), ceiling.end(), nearer);
  std::stable_sort(wall.begin(), wall.end(), nearer);
  // Thinned out: each try reads the whole model.
  std::vector<Spot> out;
  const auto take = [&](const auto& from_, std::size_t most) {
    std::vector<gp_Pnt> had;
    for (const auto& [far, spot] : from_) {
      if (had.size() >= most) break;
      if (std::any_of(had.begin(), had.end(), [&](const gp_Pnt& p) { return p.Distance(spot.at) < 290; })) continue;
      had.push_back(spot.at), out.push_back(spot);
    }
  };
  take(ceiling, 24), take(wall, 16);
  return out;
}

std::size_t wanting(const doc::HomeFireAlarms& h) {
  return static_cast<std::size_t>(std::count_if(h.places.begin(), h.places.end(), [](const auto& p) { return p.state == "要確認"; }));
}
bool misplaced(const doc::HomeFireAlarms& h, const ObjectId& id) { return std::find(h.misplaced.begin(), h.misplaced.end(), id) != h.misplaced.end(); }

void put(doc::Modeler& m, const ObjectId& id, const Device& was, const Spot& to) {
  if (const auto done = m.setDevice(id, to.at, was.airflow, was.note); !done) throw std::runtime_error(done.message());
  if (!to.mount.empty())
    if (const auto done = m.setDeviceMount(id, to.mount); !done) throw std::runtime_error(done.message());
}
}  // namespace

json fitDevices(doc::Modeler& m, const json& a) {
  const bool preview = a.value("preview", true);
  if (a.contains("expected_revision") && a.at("expected_revision") != m.history().revision()) throw std::runtime_error("モデルが変わりました。もう一度 preview で見ます");
  if (!preview && !a.contains("expected_revision") && m.history().groupDepth() == 0)
    throw std::runtime_error("先に preview で動かす先を見て、答えの apply（preview: false と expected_revision）を足して呼びます");
  std::set<ObjectId> only;
  if (a.contains("ids"))
    for (const json& id : a.at("ids")) only.insert(id.get<std::string>());
  const auto wanted = [&](const ObjectId& id) { return only.empty() || only.count(id) > 0; };

  doc::Modeler scratch;
  scratch.copyFrom(m);
  json moves = json::array(), adds = json::array(), left = json::array();
  const auto rooms = doc::Modeler::roomsIn(m.document());
  const auto ceilings = doc::roomCeilings(m.document());
  const auto roomAt = [&](const gp_Pnt& p) -> const doc::RoomInfo* {  // on the storey right under the point
    const doc::RoomInfo* best = nullptr;
    for (const doc::RoomInfo& r : rooms)
      if (r.closed && outlineOf(r).size() >= 3 && r.at.Z() <= p.Z() + 1 && p.Z() - r.at.Z() < 4500 && inside(outlineOf(r), p.X(), p.Y()) && (!best || r.at.Z() > best->at.Z())) best = &r;
    return best;
  };
  const auto ceilingIn = [&](const doc::RoomInfo& r, const gp_Pnt& near) {
    const auto z = doc::ceilingOver(ceilings, gp_Pnt(near.X(), near.Y(), r.at.Z() + 1000));
    return z.value_or(r.at.Z() + 2400);
  };
  // The room a device on a wall serves: 200 mm to each side of it across its airflow.
  const auto served = [&](const Device& d, const gp_Pnt& at) -> const doc::RoomInfo* {
    for (const double s : {200.0, -200.0})
      if (const doc::RoomInfo* r = roomAt(at.Translated(gp_Vec(*d.airflow) * s))) return r;
    return roomAt(at);
  };

  // The holes: every one in the way tried at the same step along its wall, all of them in one reading.
  std::map<ObjectId, std::string> why;
  for (const auto& i : doc::deviceHoleIssues(m.document()))
    if (wanted(i.device)) why.emplace(i.device, i.text);
  std::map<ObjectId, Device> open;
  for (const auto& [id, text] : why) {
    const auto d = deviceOf(m.document(), id);
    if (!d) continue;
    if (d->kind != "supply_vent" && d->kind != "exhaust_fan") {
      left.push_back({{"id", id}, {"what", text}, {"why", "こんろ・フードなどと一緒の位置なので、動かす先は人が決めます"}});
      continue;
    }
    if (!d->airflow || (std::abs(d->airflow->X()) < 0.99 && std::abs(d->airflow->Y()) < 0.99)) {
      left.push_back({{"id", id}, {"what", text}, {"why", "空気の向き（airflow）が壁に直角に入っていないので、壁に沿う向きが読めません"}});
      continue;
    }
    open.emplace(id, *d);
  }
  // Lane codereview16: the check reads each hole against the members, not one hole against another: two in one bay were slid to the
  // same free place. Not nearer another than this (nor, nearer than that already, any nearer), as the others stand after all.
  constexpr double kApart = 300;
  const auto crowds = [&](const Device& d, const gp_Pnt& to) {
    for (const Device& o : doc::Modeler::devicesIn(scratch.document())) {
      if (o.id == d.id || (o.kind != "supply_vent" && o.kind != "exhaust_fan" && o.kind != "range_hood") || o.mount == "ceiling") continue;
      const auto waiting = open.find(o.id);  // (one still looked for may stay where it was)
      const gp_Pnt at = waiting == open.end() ? o.position : waiting->second.position;
      if (at.Distance(to) < std::min(kApart, at.Distance(d.position)) - 1e-6) return true;
    }
    return false;
  };
  const auto hangs = [&](const Device& d) { return kNames.count(d.kind) ? kNames.at(d.kind) : d.kind; };
  for (int k = 1; k <= 60 && !open.empty(); ++k) {
    const double by = (k % 2 ? 1 : -1) * 30.0 * ((k + 1) / 2);
    std::map<ObjectId, gp_Pnt> tried;
    for (const auto& [id, d] : open) {
      const gp_Pnt to = d.position.Translated(gp_Vec(-d.airflow->Y(), d.airflow->X(), 0) * by);
      const doc::RoomInfo *now = served(d, d.position), *then = served(d, to);
      if (now && (!then || then->id != now->id)) continue;
      put(scratch, id, d, {to, {}});
      tried.emplace(id, to);
    }
    if (tried.empty()) continue;
    std::set<ObjectId> still;
    for (const auto& i : doc::deviceHoleIssues(scratch.document())) still.insert(i.device);
    for (const auto& [id, to] : tried) {
      const Device d = open.at(id);
      if (still.count(id) || crowds(d, to)) continue;
      moves.push_back({{"id", id}, {"device", hangs(d)}, {"why", why.at(id)}, {"from", xyz(d.position)}, {"to", xyz(to)}, {"shift_mm", std::abs(by)}});
      open.erase(id);
    }
  }
  for (const auto& [id, d] : open) {
    put(scratch, id, d, {d.position, {}});
    left.push_back({{"id", id}, {"what", why.at(id)}, {"why", "同じ室の壁に沿って 900 mm まで動かしても、空いた所がありません。別の壁か、柱・筋かいの位置を人が決めます"}});
  }

  // The detectors that hang too near something.
  doc::HomeFireAlarms alarms = doc::homeFireAlarms(scratch.document());
  std::vector<ObjectId> misplacedBefore;
  if (!only.empty()) misplacedBefore = doc::homeFireAlarms(m.document()).misplaced;
  for (const ObjectId& id : std::vector<ObjectId>(alarms.misplaced)) {
    if (!wanted(id)) {  // not asked for, and all the same said when it is these moves that bring it too near (lane codereview16)
      if (std::find(misplacedBefore.begin(), misplacedBefore.end(), id) == misplacedBefore.end())
        if (const auto d = deviceOf(scratch.document(), id))
          left.push_back({{"id", id}, {"what", hangs(*d) + "：この案で給気口などが近づき、感知器の離れが足りなくなります"}, {"why", "ids に入っていないので動かしません。ids を付けずに呼ぶと、一緒に納めます"}});
      continue;
    }
    const auto d = deviceOf(scratch.document(), id);
    if (!d) continue;
    const doc::RoomInfo* room = roomAt(d->position);
    std::string text = "感知器の位置が、壁・はり・給気口に近いか、天井の面から外れています";
    bool done = false;
    if (room) {
      const std::size_t before = wanting(alarms);
      for (const Spot& s : spotsIn(*room, ceilingIn(*room, d->position), d->position)) {
        put(scratch, id, *d, s);
        const auto now = doc::homeFireAlarms(scratch.document());
        if (misplaced(now, id) || wanting(now) > before) continue;
        moves.push_back({{"id", id}, {"device", hangs(*d)}, {"room", room->name}, {"why", text}, {"from", xyz(d->position)}, {"to", xyz(s.at)}, {"mount", s.mount}});
        alarms = now, done = true;
        break;
      }
    }
    if (!done) {
      put(scratch, id, *d, {d->position, d->mount});
      left.push_back({{"id", id}, {"what", hangs(*d) + "：" + text}, {"why", room ? "この室の中に、点検を通る所が見つかりません" : "どの室の中か読めません"}});
    }
  }

  // Lane worklist1: the outdoor units on a step, a ます or a 竪樋, and the downlights at a wall, a post or a beam: each to the free
  // place its reading found, looked at again there.
  std::set<ObjectId> seen;
  for (bool more = true; more;) {
    more = false;
    for (const doc::SiteFit& f : doc::siteFits(scratch.document())) {
      if ((f.kind != "outdoor_unit_meets" && f.kind != "ceiling_light_framing") || f.ids.empty() || !wanted(f.ids.front()) || !seen.insert(f.ids.front()).second) continue;
      const ObjectId id = f.ids.front();
      const auto d = deviceOf(scratch.document(), id);
      if (!d) continue;
      const std::string what = f.text, kind = f.kind, todo = f.todo;
      const std::optional<gp_Pnt> to = f.to;
      if (!to) {
        left.push_back({{"id", id}, {"what", what}, {"why", todo}});
        continue;
      }
      put(scratch, id, *d, {*to, {}});
      const auto now = doc::siteFits(scratch.document());
      if (std::any_of(now.begin(), now.end(), [&](const doc::SiteFit& g) { return (g.kind == kind || g.kind == "ceiling_hatch_light") && !g.ids.empty() && g.ids.front() == id; })) {
        put(scratch, id, *d, {d->position, {}});
        left.push_back({{"id", id}, {"what", what}, {"why", "近くの空いた所でも、ほかの物に当たります。位置は人が決めます"}});
      } else {
        moves.push_back({{"id", id}, {"device", kind == "outdoor_unit_meets" ? "外の機器" : "ダウンライト"}, {"why", what}, {"from", xyz(d->position)}, {"to", xyz(*to)}, {"shift_mm", std::round(d->position.Distance(*to))}});
      }
      more = true;  // (the list was of the model before it was moved)
      break;
    }
  }

  // The places with none.
  if (a.value("alarms", true) && only.empty()) {
    for (const auto& place : std::vector<doc::HomeFireAlarmPlace>(alarms.places)) {
      if (place.state != "要確認" || place.smoke + place.heat > 0) continue;
      std::vector<std::pair<const doc::RoomInfo*, gp_Pnt>> in;
      for (const doc::RoomInfo& r : rooms)
        if (r.id == place.target && r.closed) in.push_back({&r, r.at});
      if (in.empty())
        if (const doc::Object* o = m.document().find(place.target)) {  // a stair: the rooms round its top (the check tells which spot counts)
          const Bnd_Box b = m.document().worldBounds(*o);
          if (!b.IsVoid()) {
            const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax(), mid((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, 0);
            for (const doc::RoomInfo& r : rooms) {
              if (!r.closed || r.at.Z() < lo.Z() + 1000) continue;
              const auto& poly = outlineOf(r);
              if (std::any_of(poly.begin(), poly.end(), [&](const gp_Pnt& p) { return p.X() > lo.X() - 950 && p.X() < hi.X() + 950 && p.Y() > lo.Y() - 950 && p.Y() < hi.Y() + 950; }))
                in.push_back({&r, mid});
            }
          }
        }
      const std::size_t before = wanting(alarms);
      bool done = false;
      for (const auto& [room, from] : in) {
        ObjectId made;
        for (const Spot& s : spotsIn(*room, ceilingIn(*room, from), from)) {
          if (made.empty()) {
            const auto id = scratch.placeDevice("smoke_detector", s.at, std::nullopt, "煙式", s.mount);
            if (!id) throw std::runtime_error(id.error());
            made = id.value();
          } else {
            const auto d = deviceOf(scratch.document(), made);
            put(scratch, made, *d, s);
          }
          const auto now = doc::homeFireAlarms(scratch.document());
          if (misplaced(now, made) || wanting(now) >= before) continue;
          adds.push_back({{"place", place.what}, {"basis", place.basis}, {"device", {{"kind", "smoke_detector"}, {"position", xyz(s.at)}, {"mount", s.mount}, {"note", "煙式"}}}});
          if (place.note.find("定温") != std::string::npos) adds.back()["or"] = "定温式（heat_detector）でもよい所です。どちらにするかは人が決めます";
          alarms = now, done = true;
          break;
        }
        if (done) break;
        if (!made.empty()) (void)scratch.remove({made});
      }
      if (!done) left.push_back({{"what", place.what + "：" + place.note}, {"why", "点検を通る置き場所が見つかりません"}});
    }
  }

  json out = {{"preview", preview}, {"moves", moves}, {"adds", adds}, {"revision", m.history().revision()}};
  if (!left.empty()) out["left"] = left;
  const bool any = !moves.empty() || !adds.empty();
  out["text"] = !any ? (left.empty() ? "直す所はありません" : "動かす先が見つかった物はありません（left を見ます）")
                     : std::to_string(moves.size()) + " 個を動かし、" + std::to_string(adds.size()) + " 個を足す案です" + (preview ? "。まだ変えていません。apply を足して呼ぶと入ります" : "。入れました");
  if (!any) return out;
  if (preview) {
    out["apply"] = {{"preview", false}, {"expected_revision", m.history().revision()}};
    out["to_confirm"] = "位置は、アプリの点検（穴と部材・感知器の離れ）を通る、いちばん近い所です。家具・見た目（照明の並び）・機種の条件（前の空き・穴の大きさ）は見ていません。人に見せてから入れます";
    return out;
  }
  m.history().beginGroup("機器の位置を納める");
  try {
    for (const json& move : moves) {
      const auto d = deviceOf(m.document(), move.at("id").get<std::string>());
      const json& p = move.at("to");
      put(m, d->id, *d, {gp_Pnt(p[0], p[1], p[2]), move.value("mount", std::string())});
    }
    for (json& add : out["adds"]) {
      const json& p = add.at("device").at("position");
      const auto id = m.placeDevice("smoke_detector", gp_Pnt(p[0], p[1], p[2]), std::nullopt, "煙式", add.at("device").at("mount").get<std::string>());
      if (!id) throw std::runtime_error(id.error());
      add["id"] = id.value();
    }
  } catch (...) {
    m.history().abortGroup();
    throw;
  }
  m.history().endGroup();
  out["revision"] = m.history().revision();
  return out;
}
}  // namespace sbr::construction
