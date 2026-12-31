// Lane examplefix2 (docs/lanes/examplefix2.md): things put where something else is already: a 床下点検口 over the 大引, a kitchen
// before a door, a drain under the porch, a hood away from the wall it blows through, a beam's joint under a post of the storey
// over it. Found from the model for any house, and told with the place that is free where one can be worked out. See SiteFit.h.
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <nlohmann/json.hpp>

#include "KeptArguments.h"
#include "PrecutTables.h"
#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/doc/CeilingHeight.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PlanPlaces.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/StairWork.h"
#include "sbr/doc/VentOutlets.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Stair.h"

namespace sbr::doc {
namespace {
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string whole(double v) { return std::to_string(std::llround(v)); }

struct Box {
  double x0, y0, z0, x1, y1, z1;
  bool meets(double ax, double ay, double bx, double by) const { return ax < x1 - 1.0 && bx > x0 + 1.0 && ay < y1 - 1.0 && by > y0 + 1.0; }
};
std::optional<Box> boxOf(const Document& document, const Object& o) {
  if (o.shape.IsNull() || !counted(document, o)) return std::nullopt;
  const Bnd_Box b = document.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
  return Box{lo.X(), lo.Y(), lo.Z(), hi.X(), hi.Y(), hi.Z()};
}
void add(std::vector<SiteFit>& out, const char* kind, const gp_Pnt& at, std::string text, std::string todo, std::vector<ObjectId> ids) {
  SiteFit f;
  f.kind = kind, f.at = at, f.text = std::move(text), f.todo = std::move(todo), f.ids = std::move(ids), f.workOnly = true;
  out.push_back(std::move(f));
}

// --- the 床下点検口 ---
// Its size in its note (「600×600」), else 600 square: the usual one, said as taken.
constexpr double kHatch = 600.0;
double hatchSize(const std::string& note) {
  for (std::size_t i = 0; i + 2 < note.size(); ++i) {
    if (!std::isdigit(static_cast<unsigned char>(note[i])) || (i && std::isdigit(static_cast<unsigned char>(note[i - 1])))) continue;
    std::size_t end = i;
    while (end < note.size() && std::isdigit(static_cast<unsigned char>(note[end]))) ++end;
    const bool times = note.compare(end, 2, "×") == 0 || (end < note.size() && (note[end] == 'x' || note[end] == 'X' || note[end] == '*'));
    if (const double v = end - i <= 4 ? std::stod(note.substr(i, end - i)) : 0.0; times && v >= 300.0 && v <= 1200.0) return v;
  }
  return 0.0;
}
void hatchFits(const Document& document, std::vector<SiteFit>& out) {
  std::vector<Modeler::DeviceInfo> hatches;
  for (const auto& d : Modeler::devicesIn(document))
    if (d.kind == "floor_hatch" && document.isVisible(d.id)) hatches.push_back(d);
  if (hatches.empty()) return;
  struct Thing {
    std::string name;  // empty: only kept clear of when another place is looked for
    Box box;
    ObjectId id;
  };
  static const std::map<std::string, std::string> kUnder{{"floor_girder", "大引"}, {"sill", "土台"}, {"floor_post", "床束"}};
  std::vector<Thing> things;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    const auto under = kUnder.find(kind);
    if (under == kUnder.end() && kind != "column" && kind != "through_column" && kind != "wall" && kind != "stair" && kind != "earth_floor") continue;
    if (under != kUnder.end() && kind != "floor_post" && attr(o, "display_only") == "true") continue;
    if (const auto b = boxOf(document, o)) things.push_back({under == kUnder.end() ? std::string() : under->second, *b, o.id});
  }
  for (const FixtureInfo& f : fixturesIn(document)) {
    const auto outline = f.outline();
    if (outline.empty()) continue;
    Box b{1e300, 1e300, f.position.Z(), -1e300, -1e300, f.position.Z() + 100.0};
    for (const gp_Pnt& p : outline) b.x0 = std::min(b.x0, p.X()), b.y0 = std::min(b.y0, p.Y()), b.x1 = std::max(b.x1, p.X()), b.y1 = std::max(b.y1, p.Y());
    things.push_back({std::string(), b, f.id});
  }
  const StoreyRooms rooms(document);
  for (const auto& d : hatches) {
    const double given = hatchSize(d.note), half = (given > 0 ? given : kHatch) / 2;
    const double x = d.position.X(), y = d.position.Y(), z = d.position.Z();
    // The framing under this floor (its top within 600 under it), and what stands on it.
    const auto near = [&](const Thing& t) { return t.name.empty() ? t.box.z0 < z + 300.0 && t.box.z1 > z - 300.0 : t.box.z1 < z + 50.0 && t.box.z1 > z - 600.0; };
    std::set<std::string> crossed;
    std::vector<ObjectId> ids{d.id};
    for (const Thing& t : things)
      if (!t.name.empty() && near(t) && t.box.meets(x - half, y - half, x + half, y + half)) crossed.insert(t.name), ids.push_back(t.id);
    if (crossed.empty()) continue;
    // The nearest place in the same room with none of them in the opening.
    const RoomInfo* room = rooms.at(d.position);
    std::optional<gp_Pnt> best;
    double least = 1e300;
    constexpr double kStep = 5.0, kReach = 1500.0;
    std::vector<const Thing*> close;
    for (const Thing& t : things)
      if (near(t) && t.box.meets(x - kReach - half, y - kReach - half, x + kReach + half, y + kReach + half)) close.push_back(&t);
    const int n = static_cast<int>(kReach / kStep);
    if (room)
      for (int i = -n; i <= n; ++i)
        for (int j = -n; j <= n; ++j) {
          const double dx = i * kStep, dy = j * kStep, far = std::hypot(dx, dy);
          if (far >= least - 1e-6 || far > kReach) continue;
          const double px = x + dx, py = y + dy;
          if (std::any_of(close.begin(), close.end(), [&](const Thing* t) { return t->box.meets(px - half, py - half, px + half, py + half); })) continue;
          bool inside = true;
          for (const double sx : {-half, half})
            for (const double sy : {-half, half}) inside = inside && rooms.at(gp_Pnt(px + sx, py + sy, z)) == room;
          if (inside) least = far, best = gp_Pnt(px, py, z);
        }
    std::string words;
    for (const std::string& w : crossed) words += (words.empty() ? "" : "・") + w;
    add(out, "hatch_over_framing", d.position,
        "床下点検口 " + gridPlace(document, d.position) + " の真下に" + words + "が通る（開口を " + whole(2 * half) + " 角" + (given > 0 ? "" : "とみて") + "）",
        best ? "いちばん近い空いた所は（" + whole(best->X()) + ", " + whole(best->Y()) + "）で、" + whole(least) + " mm ずらすと当たりません（根太は切って受け材を入れます）"
             : "この室の近くに、" + whole(2 * half) + " 角の空いた所がありません。別の室に置くか、大引・床束の割り付けを変えます",
        std::move(ids));
    out.back().to = best;
  }
}

// --- a fixture standing right before a door ---
void doorFits(const Document& document, std::vector<SiteFit>& out) {
  for (const FixtureInfo& f : fixturesIn(document)) {
    if (!document.isVisible(f.id)) continue;
    const std::string door = doorBehindFixture(document, f.id, 300.0, 150.0);
    if (door.empty() || door.rfind("戸", 0) != 0) continue;  // an opening without a leaf may have a counter in it (対面キッチン)
    std::string label = f.kind;
    for (const auto& [kind, words] : fixtureKinds())
      if (kind == f.kind) label = words;
    add(out, "fixture_before_door", f.position, label + "（" + gridPlace(document, f.position) + "）が" + door + " の前をふさぎ、出入りができない",
        "器具を戸の前から外れる所へずらすか、戸の位置を変えます", {f.id});
  }
}

// --- a drain under a porch's floor or steps ---
void drainFits(const Document& document, std::vector<SiteFit>& out) {
  const SiteDrainage drains = siteDrainageOf(document);
  if (drains.routes.empty()) return;
  for (const PorchInfo& p : porchesIn(document)) {
    const Object* o = document.find(p.id);
    const auto b = o ? boxOf(document, *o) : std::nullopt;
    if (!b) continue;
    std::map<std::string, double> under;
    for (const auto& r : drains.routes)
      for (std::size_t k = 1; k < r.points.size(); ++k) {  // the part of each stretch within its plan (the steps too)
        const double ax = r.points[k - 1][0], ay = r.points[k - 1][1], bx = r.points[k][0], by = r.points[k][1];
        double t0 = 0, t1 = 1;
        const auto clip = [&](double from, double d, double lo, double hi) {
          if (std::abs(d) < 1e-9) {
            if (from <= lo || from >= hi) t1 = -1;
            return;
          }
          const double a = (lo - from) / d, c = (hi - from) / d;
          t0 = std::max(t0, std::min(a, c)), t1 = std::min(t1, std::max(a, c));
        };
        clip(ax, bx - ax, b->x0, b->x1), clip(ay, by - ay, b->y0, b->y1);
        if (t1 > t0) under[r.kind] += (t1 - t0) * std::hypot(bx - ax, by - ay);
      }
    for (const auto& [kind, length] : under)
      if (length > 200.0)
        add(out, "drain_under_porch", gp_Pnt((b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2, b->z1),
            drainageRouteName(kind) + "が、" + (o->name.empty() ? std::string("ポーチ") : o->name) + " の床・段の下を " + whole(length) + " mm 通る（コンクリートの下で、点検も取り替えもできない）",
            "ますと管を、床・段の外へ回します", {p.id});
  }
}

// --- a hood whose wall is not beside it, with no duct given ---
void hoodFits(const Document& document, std::vector<SiteFit>& out) {
  constexpr double kHoodHalf = 300.0;  // lane sitefix1b: its back on the wall
  constexpr double kBeside = 350.0;  // half of a 600 mm deep hood, and a little
  std::vector<Box> walls;
  for (const Object& o : document.objects())
    if (attr(o, "kind") == "wall")
      if (const auto b = boxOf(document, o)) walls.push_back(*b);
  std::set<ObjectId> ducted;
  for (const VentOutlet& v : ventOutlets(document))
    if (!v.duct.empty()) ducted.insert(v.id);
  for (const auto& d : Modeler::devicesIn(document)) {
    if (d.kind != "range_hood" || !d.airflow || std::abs(d.airflow->Z()) > 0.1 || !document.isVisible(d.id)) continue;
    if (ducted.count(d.id)) continue;
    const bool alongX = std::abs(d.airflow->X()) > 0.99;
    if (!alongX && std::abs(d.airflow->Y()) < 0.99) continue;  // a slanted wall: not measured
    const double way = alongX ? d.airflow->X() : d.airflow->Y(), from = alongX ? d.position.X() : d.position.Y(), side = alongX ? d.position.Y() : d.position.X();
    double wall = 1e300;
    for (const Box& b : walls) {
      if (d.position.Z() < b.z0 || d.position.Z() > b.z1 + 300.0) continue;
      const double s0 = alongX ? b.y0 : b.x0, s1 = alongX ? b.y1 : b.x1, n0 = alongX ? b.x0 : b.y0, n1 = alongX ? b.x1 : b.y1;
      if (side < s0 || side > s1) continue;
      if (from > n0 && from < n1) wall = 0;
      else if (const double far = way > 0 ? n0 - from : from - n1; far >= 0) wall = std::min(wall, far);
    }
    if (wall < kBeside || wall > 1e200) continue;
    add(out, "hood_off_wall", d.position,
        "レンジフード（" + gridPlace(document, d.position) + "）の中心から、排気を出す壁まで " + whole(wall) + " mm あり、間のダクトが未入力",
        "ダクトの材料・径・通る所を入れるか、こんろと一緒に壁のそばへ寄せます", {d.id});
    const double by = way * (wall - kHoodHalf);
    out.back().to = gp_Pnt(d.position.X() + (alongX ? by : 0.0), d.position.Y() + (alongX ? 0.0 : by), d.position.Z());
  }
}

// --- a 横架材's joint under a post standing on it ---
void jointFits(const Document& document, std::vector<SiteFit>& out) {
  static const std::map<std::string, std::string> kBeams{{"rim_beam", "胴差"}, {"floor_beam", "床梁"}, {"eave_beam", "桁"}};
  const auto joints = jointsInMembers(document);
  if (joints.empty()) return;
  std::vector<std::pair<ObjectId, Box>> posts;
  for (const Object& o : document.objects())
    if (const std::string kind = attr(o, "kind"); kind == "column" || kind == "through_column")
      if (const auto b = boxOf(document, o)) posts.push_back({o.id, *b});
  std::map<std::string, SiteFit> told;  // by the timber's kind
  std::map<std::string, int> count;
  for (const auto& [id, points] : joints) {
    const Object* o = document.find(id);
    if (!o) continue;
    const auto name = kBeams.find(attr(*o, "kind"));
    const auto b = name == kBeams.end() ? std::nullopt : boxOf(document, *o);
    if (!b) continue;
    const bool alongX = b->x1 - b->x0 >= b->y1 - b->y0;
    for (const gp_Pnt& j : points)
      for (const auto& [post, c] : posts) {
        if (c.z0 < b->z1 - 5.0 || c.z0 > b->z1 + kPostOverBeamMm) continue;
        const double cx = (c.x0 + c.x1) / 2, cy = (c.y0 + c.y1) / 2;
        if (alongX ? cy < b->y0 || cy > b->y1 : cx < b->x0 || cx > b->x1) continue;
        const double off = std::abs(alongX ? j.X() - cx : j.Y() - cy), half = (alongX ? c.x1 - c.x0 : c.y1 - c.y0) / 2;
        if (off >= half + kJointFromPostMm - 0.5) continue;
        SiteFit& f = told[name->first];
        if (count[name->first]++ < 4) f.text += (f.text.empty() ? "" : "・") + gridPlace(document, j) + "（柱の芯から " + whole(off) + " mm）";
        if (f.ids.empty()) f.at = j;
        f.ids.push_back(id), f.ids.push_back(post);
      }
  }
  for (auto& [kind, f] : told)
    add(out, "joint_under_post", f.at,
        kBeams.at(kind) + "の継手が、上の階の柱の足元に当たる：" + f.text + (count[kind] > 4 ? " ほか" : ""),
        "架構を作り直すと、上の柱を避けた所で継ぎます。ほかに継ぐ所が無い時は、定尺を変えるか、下に柱を足します", std::move(f.ids));
}

// --- lane framefix3: a column through a beam that runs on past it, and a 受け梁 that misses the beam crossing over it ---
// The frame stands an upper column on the highest beam held up there, and takes a column up to the beam over a 受け梁's end; what is
// left (moved by hand, made by a version before, a deeper beam over the 受け梁's middle) is told with its figure.
constexpr double kMiss = 80.0;  // farther apart: not of one joint (the beams' check reads the same: BeamCheck.cpp)
void timberFits(const Document& document, std::vector<SiteFit>& out) {
  static const std::map<std::string, std::string> kBeams{{"floor_beam", "床梁"}, {"rim_beam", "胴差"}, {"eave_beam", "桁"}, {"roof_beam", "小屋梁"}};
  struct Timber {
    const Object* o;
    std::string name;
    Box b;
    bool header;
    bool alongX() const { return b.x1 - b.x0 >= b.y1 - b.y0; }
  };
  std::vector<Timber> beams, columns;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    const auto beam = kBeams.find(kind);
    const bool column = kind == "column" || kind == "through_column";
    if (!column && beam == kBeams.end()) continue;
    const auto b = boxOf(document, o);
    if (!b || (!column && b->z1 - b->z0 > 600.0)) continue;  // (a sloping one's box)
    (column ? columns : beams).push_back({&o, column ? "柱" : beam->second, *b, !column && !attr(o, "beam_support").empty()});
  }
  for (const Timber& c : columns) {
    const double x = (c.b.x0 + c.b.x1) / 2, y = (c.b.y0 + c.b.y1) / 2;
    const Timber* top = nullptr;
    for (const Timber& m : beams) {
      const bool along = m.alongX();
      if (along ? y < m.b.y0 + 20.0 || y > m.b.y1 - 20.0 : x < m.b.x0 + 20.0 || x > m.b.x1 - 20.0) continue;
      if (along ? m.b.x0 > c.b.x0 - 20.0 || m.b.x1 < c.b.x1 + 20.0 : m.b.y0 > c.b.y0 - 20.0 || m.b.y1 < c.b.y1 + 20.0) continue;  // it ends at the column
      if (c.b.z0 < m.b.z1 - 5.0 && c.b.z1 > m.b.z1 + 5.0 && (!top || m.b.z1 > top->b.z1)) top = &m;
    }
    if (!top) continue;
    const double into = top->b.z1 - std::max(c.b.z0, top->b.z0);
    add(out, "column_through_beam", gp_Pnt(x, y, top->b.z1),
        "柱（" + gridPlace(document, gp_Pnt(x, y, top->b.z1)) + "）が、切れ目なく通る" + top->name + "を " + whole(into) + " mm 貫いている（柱の下端が、梁の上端より " +
            whole(top->b.z1 - c.b.z0) + " mm 下）",
        "架構を作り直すと、柱を梁の上に立てます。通し柱にする時は、梁を柱の両側で切って掛けます", {c.o->id, top->o->id});
  }
  for (const Timber& h : beams) {
    if (!h.header) continue;
    for (const Timber& m : beams) {
      if (m.o == h.o || m.alongX() == h.alongX() || m.b.z1 <= h.b.z1 + kMiss) continue;
      const double x0 = std::max(m.b.x0, h.b.x0), x1 = std::min(m.b.x1, h.b.x1), y0 = std::max(m.b.y0, h.b.y0), y1 = std::min(m.b.y1, h.b.y1);
      if (x1 - x0 < 1.0 || y1 - y0 < 1.0) continue;
      const double apart = m.b.z0 - h.b.z1, x = (x0 + x1) / 2, y = (y0 + y1) / 2;
      if (std::abs(apart) < 1.0 || std::abs(apart) > kMiss) continue;
      const bool held = std::any_of(columns.begin(), columns.end(), [&](const Timber& c) {  // on a column of its own there, the 受け梁 at its side
        return std::abs(c.b.z1 - m.b.z0) < 1.0 && x > c.b.x0 - 70.0 && x < c.b.x1 + 70.0 && y > c.b.y0 - 70.0 && y < c.b.y1 + 70.0;
      });
      if (held) continue;
      add(out, "header_off_beam", gp_Pnt(x, y, h.b.z1),
          "受け梁（" + gridPlace(document, gp_Pnt(x, y, h.b.z1)) + "）の上端と、上を渡る" + m.name + "の下端が " + whole(std::abs(apart)) + " mm " +
              (apart > 0 ? "離れている（この梁は受け梁に載っていない）" : "重なっている"),
          "架構を作り直すと、受け梁の端では柱を上の梁まで伸ばします。端でない時は、梁の成をそろえるか、下に柱を足します", {h.o->id, m.o->id});
    }
  }
}
// --- the frame's hole over a stair, wider than the stair ---
// Lane mockreview3 (模擬審査 3 回目、例題G・N): the hole goes by the grid's bays and the stair does not: past the stair's end there
// is no floor and no beam on the 2階床伏図 and the sections, and floor on the 平面図 and in the 床面積.
constexpr double kHoleOverStair = 300.0;  // the wall and the clearance beside a stair are not told
bool within(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
void stairHoleFits(const Document& document, std::vector<SiteFit>& out) {
  std::optional<double> floor;
  for (const FloorLevel& l : document.settings().levels)
    if (floorLevelStorey(l.name) == 2 && (!floor || l.elevation < *floor)) floor = l.elevation;
  if (!floor) return;
  for (const FloorHole& hole : floorHoles(document, "second_floor")) {
    if (!hole.stair || !hole.given) continue;
    const auto& h = hole.at;
    std::optional<Box> stairs;  // all of them in this hole
    std::vector<ObjectId> ids;
    for (const Object& o : document.objects()) {
      if (attr(o, "kind") != "stair") continue;
      const auto b = boxOf(document, o);
      if (!b || !b->meets(h[0], h[1], h[2], h[3]) || b->z0 > *floor - 600.0 || b->z1 < *floor - 600.0) continue;
      if (!stairs) stairs = b;
      stairs->x0 = std::min(stairs->x0, b->x0), stairs->y0 = std::min(stairs->y0, b->y0);
      stairs->x1 = std::max(stairs->x1, b->x1), stairs->y1 = std::max(stairs->y1, b->y1);
      ids.push_back(o.id);
    }
    if (!stairs) continue;
    const std::array<std::array<double, 4>, 4> past = {{{h[0], h[1], stairs->x0, h[3]}, {stairs->x1, h[1], h[2], h[3]},
                                                       {h[0], h[1], h[2], stairs->y0}, {h[0], stairs->y1, h[2], h[3]}}};
    for (std::size_t k = 0; k < past.size(); ++k) {
      const auto& p = past[k];
      const double wide = k < 2 ? p[2] - p[0] : p[3] - p[1];
      if (wide < kHoleOverStair) continue;
      const double x = (p[0] + p[2]) / 2, y = (p[1] + p[3]) / 2;
      // Only where the 平面図 has floor: a room of that storey that is not a void.
      const RoomInfo* over = nullptr;
      const auto rooms = Modeler::roomsIn(document);
      for (const RoomInfo& r : rooms)
        if (r.closed && r.centre.size() >= 3 && std::abs(r.at.Z() - *floor) < 300.0 && within(r.centre, x, y)) over = &r;
      const Object* named = over ? document.find(over->id) : nullptr;
      if (!over || isVoidRoom(over->name, named ? roomFinishOf(*named).use : std::string())) continue;
      add(out, "stair_hole_wide", gp_Pnt(x, y, *floor),
          "2 階の床の開口が階段より " + whole(wide) + " mm 大きく（" + gridPlace(document, gp_Pnt(x, y, *floor)) + " のあたり、" + whole(p[2] - p[0]) + "×" +
              whole(p[3] - p[1]) + " mm）、床伏図と断面図ではそこに床と床梁が無いのに、平面図と床面積では「" + over->name + "」の床として数えている",
          "床の開口を階段の端までにして受け梁を入れるか、開けたままにするなら吹抜けの室に分けます（床面積も変わります）", ids);
      out.back().workOnly = false;  // the application's sheets differ from each other too
      out.back().storey = 2;
    }
  }
}

// Lane stairfix1 (例題K): the frame's hole over a stair has no beam in it. A slab left there (it was opened over the treads alone)
// or a wall stood on it is on nothing, and the 平面図 shows a floor the 床伏図 does not have. stair_hole_wide does not see it: the
// hole is no larger than the stair, which turns and lies under that floor.
void stairHoleFloorFits(const Document& document, std::vector<SiteFit>& out) {
  constexpr double kEdge = 130.0;  // half a wall and the stair's clearance, at the hole's sides
  std::optional<double> floor;
  for (const FloorLevel& l : document.settings().levels)
    if (floorLevelStorey(l.name) == 2 && (!floor || l.elevation < *floor)) floor = l.elevation;
  if (!floor) return;
  for (const FloorHole& hole : floorHoles(document, "second_floor")) {
    const auto& h = hole.at;
    if (!hole.stair || !hole.given || h[2] - h[0] < 2 * kEdge + 1 || h[3] - h[1] < 2 * kEdge + 1) continue;
    for (const Object& o : document.objects()) {
      const std::string kind = attr(o, "kind");
      if (kind != "slab" && kind != "wall") continue;
      const auto b = boxOf(document, o);
      if (!b || !b->meets(h[0], h[1], h[2], h[3])) continue;
      if (kind == "wall") {
        if (std::abs(b->z0 - *floor) > 100.0) continue;
        // Its length and its middle line, inside the hole; one on the hole's side stands on the beam there.
        const bool alongX = b->x1 - b->x0 > b->y1 - b->y0;
        const double run = alongX ? std::min(b->x1, h[2]) - std::max(b->x0, h[0]) : std::min(b->y1, h[3]) - std::max(b->y0, h[1]);
        const double middle = alongX ? (b->y0 + b->y1) / 2 : (b->x0 + b->x1) / 2;
        const double in = std::min(middle - (alongX ? h[1] : h[0]), (alongX ? h[3] : h[2]) - middle);
        if (run < kHoleOverStair || in < kHoleOverStair) continue;
        const gp_Pnt at(alongX ? (std::max(b->x0, h[0]) + std::min(b->x1, h[2])) / 2 : middle, alongX ? middle : (std::max(b->y0, h[1]) + std::min(b->y1, h[3])) / 2, *floor);
        add(out, "stair_hole_floor", at,
            "2 階の壁「" + o.name + "」（" + gridPlace(document, at) + " のあたり、長さ " + whole(run) + " mm）が、床伏図で階段の開口にしている所に、縁から " + whole(in) +
                " mm 入って立っていて、下に受ける梁が無い",
            "壁を開口の縁の梁の上へ移すか、床伏図の開口を小さくして壁の下に受け梁を入れます", {o.id});
      } else {
        if (b->z1 < *floor - 400.0 || b->z1 > *floor + 50.0) continue;
        try {
          KeptArguments<BRepAlgoAPI_Common> common(document.worldShape(o), BRepPrimAPI_MakeBox(gp_Pnt(h[0] + kEdge, h[1] + kEdge, b->z0 - 1.0), gp_Pnt(h[2] - kEdge, h[3] - kEdge, b->z1 + 1.0)).Shape());
          if (!common.IsDone()) continue;
          for (TopExp_Explorer e(common.Shape(), TopAbs_SOLID); e.More(); e.Next()) {
            const Bnd_Box left = geom::exactBounds(e.Current());
            if (left.IsVoid()) continue;
            const gp_Pnt lo = left.CornerMin(), hi = left.CornerMax(), at((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, *floor);
            if (hi.X() - lo.X() < kHoleOverStair || hi.Y() - lo.Y() < kHoleOverStair) continue;
            add(out, "stair_hole_floor", at,
                "2 階の床の板「" + o.name + "」が、床伏図で階段の開口にしている所に " + whole(hi.X() - lo.X()) + "×" + whole(hi.Y() - lo.Y()) + " mm 残っていて（" +
                    gridPlace(document, at) + " のあたり）、下に受ける梁が無い",
                "床を階段に合わせて開け直すか（open_floor_for_stair）、床伏図の開口を小さくして受け梁を入れます", {o.id});
          }
        } catch (const Standard_Failure&) {
        }
      }
    }
  }
}

// Lane stairfix1: a stair's steps as bodies, each its tread with the riser under it and the board's thickness: from the underside
// of the steps up. Not the handrail, and not what a stair drawn as one block is filled with down to the floor.
struct Step {
  TopoDS_Shape body;
  Bnd_Box box;
};
std::vector<Step> stepsOf(const geom::StairSpec& given) {
  std::vector<Step> steps;
  geom::StairSpec spec = given;
  spec.handrail = "none";
  spec.newels = false;
  const auto made = geom::makeStair(spec);
  if (!made) return steps;
  const double deep = spec.thickness + (spec.style == "boards" && !spec.riserBoards ? 0.0 : made->riser);
  for (const auto& t : made->treads) {
    if (t.outline.size() < 3) continue;
    BRepBuilderAPI_MakePolygon ring;
    for (const gp_Pnt& p : t.outline) ring.Add(p.Translated(gp_Vec(0, 0, -deep)));
    ring.Close();
    if (!ring.IsDone()) continue;
    BRepBuilderAPI_MakeFace face(ring.Wire(), Standard_True);
    if (!face.IsDone()) continue;
    const TopoDS_Shape body = BRepPrimAPI_MakePrism(face.Face(), gp_Vec(0, 0, deep)).Shape();
    steps.push_back({body, geom::exactBounds(body)});
  }
  return steps;
}

// Lane stairfix1 (例題H): a store under the upper part of a stair, with a flat ceiling given as high as the other rooms': the steps
// come through it. The room the stair starts from (and a 階段室) has the stair in it, not over it, and its ceiling is open there.
void stairOverCeilingFits(const Document& document, std::vector<SiteFit>& out) {
  constexpr double kIn = 10.0;
  const auto rooms = Modeler::roomsIn(document);
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "stair" || !document.isVisible(o.id)) continue;
    const auto spec = stairInWorld(document, o);
    if (!spec) continue;
    const auto steps = stepsOf(*spec);
    if (steps.empty()) continue;
    const gp_Pnt lo0 = steps.front().box.CornerMin(), hi0 = steps.front().box.CornerMax();
    const double footX = (lo0.X() + hi0.X()) / 2, footY = (lo0.Y() + hi0.Y()) / 2;
    for (const RoomInfo& room : rooms) {
      const Object* marker = document.find(room.id);
      if (!marker || !room.closed || std::abs(room.at.Z() - spec->base) > 600.0) continue;
      const RoomFinish finish = roomFinishOf(*marker);
      if (finish.noCeiling || finish.slopedCeiling || finish.ceilingHeight <= 0.0) continue;
      const std::string called = room.name + " " + finish.use;
      const bool store = called.find("階段下") != std::string::npos || called.find("階段の下") != std::string::npos;
      if (!store && called.find("階段") != std::string::npos) continue;
      const auto& ring = room.innerKnown && room.inner.size() >= 3 ? room.inner : room.centre;
      if (ring.size() < 3) continue;
      bool foot = false;
      for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
        if ((ring[i].Y() > footY) != (ring[j].Y() > footY) &&
            footX < (ring[j].X() - ring[i].X()) * (footY - ring[i].Y()) / (ring[j].Y() - ring[i].Y()) + ring[i].X())
          foot = !foot;
      if (foot) continue;
      const double floor = room.at.Z() + finish.floorOffset.value_or(0.0), ceiling = ceilingUndersideZ(room.at.Z(), finish.floorOffset, finish.ceilingHeight);
      try {
        BRepBuilderAPI_MakePolygon line;
        for (const gp_Pnt& p : ring) line.Add(gp_Pnt(p.X(), p.Y(), floor));
        line.Close();
        if (!line.IsDone()) continue;
        BRepBuilderAPI_MakeFace face(line.Wire(), Standard_True);
        if (!face.IsDone()) continue;
        const TopoDS_Shape space = BRepPrimAPI_MakePrism(face.Face(), gp_Vec(0, 0, ceiling - floor)).Shape();  // up to its ceiling
        const Bnd_Box spaceBox = geom::exactBounds(space);
        double in = 0.0;
        gp_Pnt at;
        for (const Step& s : steps) {
          if (s.box.IsOut(spaceBox)) continue;
          KeptArguments<BRepAlgoAPI_Common> common(s.body, space);
          if (!common.IsDone() || geom::volume(common.Shape()) < 1000.0) continue;  // 1 cm3
          const Bnd_Box box = geom::exactBounds(common.Shape());
          if (box.IsVoid()) continue;
          const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
          if (std::min(hi.X() - lo.X(), hi.Y() - lo.Y()) < kIn || ceiling - lo.Z() <= std::max(in, kIn)) continue;
          in = ceiling - lo.Z(), at = gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, lo.Z());
        }
        if (in <= 0.0) continue;
        const std::string low = whole(std::floor(ceiling - in - floor + 1e-6));
        add(out, "stair_through_ceiling", at,
            "「" + o.name + "」の下の室「" + room.name + "」の天井（CH " + whole(finish.ceilingHeight) + "）が、上を通る段と最大 " + whole(in) +
                " mm 当たり、平らに張れない（いちばん低い段の裏は床から " + low + " mm、" + gridPlace(document, at) + " のあたり）",
            "天井なし（段の裏が天井）にするか、天井の高さを " + low + " mm 以下にします（戸の高さも合わせます）", {room.id, o.id});
        for (const FloorLevel& l : document.settings().levels)  // on its own storey's ceiling plan
          if (isFloorLevelName(l.name) && std::abs(l.elevation - room.at.Z()) < 1.0) out.back().storey = floorLevelStorey(l.name);
      } catch (const Standard_Failure&) {
      }
    }
  }
}

// Lane stairfix1 (例題E・K): the steps end on the grid line, where the beam's middle is: the last of them is in the beam and in the
// wall on it. The handrail is left out (it is fixed to the walls), and what is under the steps too: a stair drawn as one block is
// full down to the floor, and a wall of the store under it stands in that, not in the steps.
void stairMeetsFits(const Document& document, std::vector<SiteFit>& out) {
  constexpr double kIn = 10.0;  // less is a finish board's clearance (例題G: 5 mm): it touches
  static const std::map<std::string, std::string> kNames{{"floor_beam", "床梁"}, {"rim_beam", "胴差"}, {"beam", "梁"}, {"eave_beam", "桁"}, {"floor_girder", "大引"},
                                                         {"sill", "土台"}, {"column", "柱"}, {"through_column", "通し柱"}, {"stud", "間柱"}, {"brace", "筋かい"}, {"wall", "壁"}};
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "stair") continue;
    const auto b = boxOf(document, o);
    const auto spec = stairInWorld(document, o);
    if (!b || !spec) continue;
    const std::vector<Step> steps = stepsOf(*spec);
    struct Meet {
      std::string name;
      double in = 0.0, high = 0.0;
      gp_Pnt at;
      ObjectId id;
    };
    std::vector<Meet> meets;
    double back = 0.0;  // the steps' end short of all of them at the top, along the way up
    const gp_Pnt end = spec->path.back(), before = spec->path.size() > 1 ? spec->path[spec->path.size() - 2] : end;
    const bool line = spec->shape == "line", alongX = std::abs(end.X() - before.X()) > std::abs(end.Y() - before.Y());
    for (const Object& p : document.objects()) {
      const auto name = kNames.find(attr(p, "kind"));
      if (name == kNames.end()) continue;
      const auto q = boxOf(document, p);
      if (!q || std::min(q->x1, b->x1) - std::max(q->x0, b->x0) < kIn || std::min(q->y1, b->y1) - std::max(q->y0, b->y0) < kIn || std::min(q->z1, b->z1) - std::max(q->z0, b->z0) < kIn) continue;
      try {
        const TopoDS_Shape part = document.worldShape(p);
        const Bnd_Box partBox = document.worldBounds(p);
        // By the step: a wall under both flights is met at the foot and at the top, and not between them. The one most in is told.
        Meet m;
        for (std::size_t n = 0; n < steps.size(); ++n) {
          const Step& s = steps[n];
          if (s.box.IsOut(partBox)) continue;
          KeptArguments<BRepAlgoAPI_Common> common(s.body, part);
          if (!common.IsDone() || geom::volume(common.Shape()) < 1000.0) continue;  // 1 cm3
          const Bnd_Box box = geom::exactBounds(common.Shape());
          if (box.IsVoid()) continue;
          const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
          const double dx = hi.X() - lo.X(), dy = hi.Y() - lo.Y(), dz = hi.Z() - lo.Z();
          if (std::min({dx, dy, dz}) < kIn) continue;
          if (std::min(dx, dy) * dz > m.in * m.high) {
            m.at = gp_Pnt((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, (lo.Z() + hi.Z()) / 2);
            m.in = std::min(dx, dy), m.high = dz;
          }
          if (!line || n + 1 != steps.size() || (alongX ? dx > dy : dy > dx)) continue;  // (a wall beside it is not at its end)
          const double e = alongX ? end.X() : end.Y(), from = alongX ? before.X() : before.Y();
          const double inner = e > from ? (alongX ? lo.X() : lo.Y()) : (alongX ? hi.X() : hi.Y()), outer = e > from ? (alongX ? hi.X() : hi.Y()) : (alongX ? lo.X() : lo.Y());
          if (std::abs(outer - e) < 1.0) back = std::max(back, std::abs(e - inner));
        }
        if (m.in <= 0.0) continue;
        m.name = attr(p, "kind") == "wall" ? "壁「" + p.name + "」" : name->second + "（" + whole(std::min(q->x1 - q->x0, q->y1 - q->y0)) + "×" + whole(q->z1 - q->z0) + "）";
        if (attr(p, "kind") == "column" || attr(p, "kind") == "through_column" || attr(p, "kind") == "stud") m.name = name->second;
        m.id = p.id;
        meets.push_back(std::move(m));
      } catch (const Standard_Failure&) {
      }
    }
    if (meets.empty()) continue;
    std::stable_sort(meets.begin(), meets.end(), [](const Meet& a, const Meet& c) { return a.in * a.high > c.in * c.high; });
    std::string all;
    std::vector<ObjectId> ids{o.id};
    for (std::size_t i = 0; i < meets.size(); ++i) {
      ids.push_back(meets[i].id);
      if (i < 4) all += (i ? "、" : "") + meets[i].name + "に横 " + whole(meets[i].in) + " mm・縦 " + whole(meets[i].high) + " mm";
    }
    if (meets.size() > 4) all += "、ほか " + std::to_string(meets.size() - 4) + " 本";
    const std::string place = gridPlace(document, meets.front().at);
    add(out, "stair_meets_frame", meets.front().at, "「" + o.name + "」の段が、" + all + " 食い込んでいる" + (place.empty() ? "" : "（いちばん大きい所は " + place + " のあたり）"),
        back >= 1.0 ? "階段の上の端を " + whole(std::ceil(back - 1e-6)) + " mm 手前にして、最後の段が梁と壁の面で終わるようにします（段の踏面か、下の端の位置も変わります）"
                    : "階段の位置・幅を直して、段を梁・柱・壁の面で止めます", ids);
  }
}

// Lane stairrail1 (例題E): a handrail on a side without a wall, and nothing under it: it has nothing to be fixed to.
void stairRailFits(const Document& document, std::vector<SiteFit>& out) {
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "stair" || !document.isVisible(o.id)) continue;
    const auto spec = stairInWorld(document, o);
    if (!spec || spec->handrail == "none") continue;
    std::string where;
    gp_Pnt at;
    for (const StairRailSide& side : stairRailSides(document, *spec)) {
      if (!side.rail) continue;
      for (const StairOpenRun& run : stairOpenRuns(side, kRailHeldWithin, true)) {
        if (where.empty()) at = run.at;
        where += (where.empty() ? "" : "、") + stairRunWords(side.left, run);
      }
    }
    if (where.empty()) continue;
    add(out, "stair_rail_loose", at, "「" + o.name + "」の手すりは、" + where + "に、留める壁も手すり子も無い",
        "階段の「手すり子」を「壁の無い所だけ」にして、親柱と手すり子で受けます。壁のある側だけに付けるなら、手すりの側を変えます（令第25条第2項：手すりの無い側には側壁などが要ります）", {o.id});
    for (const FloorLevel& l : document.settings().levels)  // on the plan of the storey it starts from
      if (isFloorLevelName(l.name) && std::abs(l.elevation - spec->base) < 1.0) out.back().storey = floorLevelStorey(l.name);
  }
}
}  // namespace

void siteFitsOfThePlaces(const Document& document, std::vector<SiteFit>& out) {
  hatchFits(document, out);
  doorFits(document, out);
  drainFits(document, out);
  hoodFits(document, out);
  // Lane blankwalk2: the timbers and the stairs read no device (0.3 s on 例題H for each device put).
  const auto rest = document.keptButDevices<std::vector<SiteFit>>("site_fits_places", [&] {
    std::vector<SiteFit> made;
    jointFits(document, made);
    timberFits(document, made);
    stairHoleFits(document, made);
    stairHoleFloorFits(document, made);
    for (SiteFit& f : made)
      if (f.kind == "stair_hole_floor") f.workOnly = false, f.storey = 2;  // the application's sheets differ from each other too
    stairMeetsFits(document, made);
    stairOverCeilingFits(document, made);
    stairRailFits(document, made);
    return made;
  });
  out.insert(out.end(), rest.begin(), rest.end());
}
}  // namespace sbr::doc
