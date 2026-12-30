// Lane worklist1 (docs/lanes/worklist1.md): what nobody looked at: the outdoor units (室外機・給湯器・メーター) on a step, a ます or a 竪樋, the
// pipes through or under a porch, a stair or a balcony, and the downlights whose hole comes on a wall, a post or a beam. Found from the
// model alone, for any house, with the nearest free place where one can be worked out. See SiteFit.h.
//
// Every distance here is this drawing's guide (「この図の目安」): no law and no maker says it. The units and the holes have no size in the
// model, so one is taken and said as taken; the product's own is to be looked up.
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <Standard_Failure.hxx>
#include <TopoDS_Shape.hxx>

#include "DrainHeights.h"
#include "sbr/doc/Counted.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PlanPlaces.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::doc {
namespace {
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string whole(double v) { return std::to_string(std::llround(v)); }

struct Box {
  double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
  double away(double x, double y) const { return std::hypot(std::max({x0 - x, x - x1, 0.0}), std::max({y0 - y, y - y1, 0.0})); }
};
std::optional<Box> boxOf(const Document& document, const Object& o) {
  if (o.shape.IsNull() || !counted(document, o)) return std::nullopt;
  const Bnd_Box b = document.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
  return Box{lo.X(), lo.Y(), lo.Z(), hi.X(), hi.Y(), hi.Z()};
}
SiteFit& add(std::vector<SiteFit>& out, const char* kind, const gp_Pnt& at, std::string text, std::string todo, std::vector<ObjectId> ids) {
  SiteFit f;
  f.kind = kind, f.at = at, f.text = std::move(text), f.todo = std::move(todo), f.ids = std::move(ids), f.workOnly = true;
  out.push_back(std::move(f));
  return out.back();
}
std::string nameOf(const Object& o, const char* otherwise) { return o.name.empty() ? std::string(otherwise) : o.name; }

// --- the outdoor units ---
// A thing's plan: its middle, half its width across `front`, half its depth along it.
struct Plan {
  gp_Pnt at;
  gp_Vec front{0, 1, 0}, across{1, 0, 0};
  double halfWidth = 0, halfDepth = 0;
  double away(double x, double y) const {
    const gp_Vec v(x - at.X(), y - at.Y(), 0);
    return std::hypot(std::max(std::abs(v.Dot(across)) - halfWidth, 0.0), std::max(std::abs(v.Dot(front)) - halfDepth, 0.0));
  }
  std::array<gp_Pnt, 4> corners() const {
    const gp_Vec w = across * halfWidth, d = front * halfDepth;
    return {at.Translated(w + d), at.Translated(w - d), at.Translated(-w - d), at.Translated(-w + d)};
  }
  // How far the two are in each other (the least of the four ways out); 0: not.
  double inside(const Plan& o) const {
    double least = 1e300;
    for (const Plan* p : {this, &o})
      for (const gp_Vec& way : {p->front, p->across}) {
        double lo0 = 1e300, hi0 = -1e300, lo1 = 1e300, hi1 = -1e300;
        for (const gp_Pnt& c : corners()) lo0 = std::min(lo0, gp_Vec(gp_Pnt(), c).Dot(way)), hi0 = std::max(hi0, gp_Vec(gp_Pnt(), c).Dot(way));
        for (const gp_Pnt& c : o.corners()) lo1 = std::min(lo1, gp_Vec(gp_Pnt(), c).Dot(way)), hi1 = std::max(hi1, gp_Vec(gp_Pnt(), c).Dot(way));
        least = std::min(least, std::min(hi0, hi1) - std::max(lo0, lo1));
      }
    return std::max(least, 0.0);
  }
};
// The first length of a ます as its words give it (「φ150」, 「300×300」), else 0.
double sizeIn(const std::string& words) {
  for (std::size_t i = 0; i < words.size(); ++i) {
    if (!std::isdigit(static_cast<unsigned char>(words[i])) || (i && std::isdigit(static_cast<unsigned char>(words[i - 1])))) continue;
    const double v = std::strtod(words.c_str() + i, nullptr);
    if (v >= 100.0 && v <= 1500.0) return v;
  }
  return 0.0;
}
struct Unit {
  ObjectId id;
  std::string label;
  Plan plan;
  bool ground = true;  // it stands on the ground (a heater hung on the wall has a ます under it, not in it)
  bool turned = false;  // which way it faces is known
};
constexpr double kBasin = 300.0;      // a ます with no size given
constexpr double kDownspout = 50.0;   // from a 竪樋's middle: half a usual one and its band
struct Meeting {
  std::string with;
  std::vector<ObjectId> ids;
};
struct Yard {
  struct Thing {
    std::string name;
    ObjectId id;
    Plan plan;
    bool low = true;   // on the ground only
    double keep = 0;   // from a point
  };
  std::vector<Thing> things;
  std::vector<Box> walls;
  std::vector<Plan> doors;  // before each outer door
};
std::optional<Meeting> meetingOf(const Yard& yard, const Unit& u, const Plan& plan) {
  Meeting m;
  for (const Yard::Thing& t : yard.things) {
    if (t.low && !u.ground) continue;
    if (t.keep > 0 ? plan.away(t.plan.at.X(), t.plan.at.Y()) >= t.keep : plan.inside(t.plan) <= 10.0) continue;
    m.with += (m.with.empty() ? "" : "・") + t.name;
    if (!t.id.empty()) m.ids.push_back(t.id);
  }
  if (m.with.empty()) return std::nullopt;
  return m;
}
void unitFits(const Document& document, std::vector<SiteFit>& out) {
  static const std::map<std::string, std::array<double, 2>> kSizes{{"ac_outdoor", {800, 300}}, {"water_heater", {500, 250}}, {"gas_meter", {300, 200}}, {"power_meter", {200, 150}}};
  static const std::map<std::string, std::string> kNames{{"ac_outdoor", "エアコンの室外機"}, {"water_heater", "給湯器"}, {"gas_meter", "ガスメーター"}, {"power_meter", "電力量計"}};
  std::vector<Unit> units;
  const StoreyRooms rooms(document);
  const auto lights = lightDevicesIn(document);
  for (const auto& d : Modeler::devicesIn(document)) {
    const auto size = kSizes.find(d.kind);
    if (size == kSizes.end() || !document.isVisible(d.id) || rooms.at(d.position)) continue;
    Unit u;
    u.id = d.id, u.label = kNames.at(d.kind), u.plan.at = d.position;
    u.plan.halfWidth = size->second[0] / 2, u.plan.halfDepth = size->second[1] / 2;
    for (const LightDevice& l : lights)
      if (l.id == d.id && l.front && std::abs(l.front->Z()) < 0.1) u.plan.front = gp_Vec(*l.front), u.turned = true;
    if (!u.turned && d.kind != "ac_outdoor") u.plan.halfWidth = u.plan.halfDepth;  // (which way it faces is not in the model: what is there either way)
    u.plan.across = gp_Vec(-u.plan.front.Y(), u.plan.front.X(), 0);
    units.push_back(std::move(u));
  }
  if (units.empty()) return;
  Yard yard;
  std::optional<double> ground;
  for (const auto& l : document.settings().levels)
    if (l.name == "GL") ground = l.elevation;
  for (const PorchInfo& p : porchesIn(document)) {
    if (!document.isVisible(p.id)) continue;
    Yard::Thing t;
    const Object* o = document.find(p.id);
    t.name = o ? nameOf(*o, p.spec.type == "ground" ? "外の段" : "ポーチ") : "ポーチ", t.id = p.id;
    t.plan.front = gp_Vec(p.out), t.plan.across = gp_Vec(p.along);
    t.plan.at = p.face.Translated(t.plan.across * ((p.u0 + p.u1) / 2) + t.plan.front * ((p.v0 + p.v1) / 2));
    t.plan.halfWidth = (p.u1 - p.u0) / 2, t.plan.halfDepth = (p.v1 - p.v0) / 2;
    yard.things.push_back(std::move(t));
    if (!ground) ground = p.groundZ;
  }
  const SiteDrainage drains = siteDrainageOf(document);
  for (std::size_t k = 0; k < drains.points.size(); ++k) {
    const DrainagePoint& p = drains.points[k];
    Yard::Thing t;
    t.plan.at = gp_Pnt(p.at[0], p.at[1], 0);
    if (p.kind == "downspout") {
      t.name = "竪樋", t.low = false, t.keep = kDownspout, t.id = p.part;
    } else {
      const double given = sizeIn(p.size), size = given > 0 ? given : kBasin;
      t.name = drainagePointName(p.kind) + "（" + drainagePointCode(drains, k) + "）のふた";
      t.plan.halfWidth = t.plan.halfDepth = size / 2;
    }
    yard.things.push_back(std::move(t));
  }
  for (const SepticTank& s : drains.septicTanks) {
    if (s.widthMm <= 0 || s.lengthMm <= 0) continue;
    Yard::Thing t;
    t.name = "浄化槽", t.plan.at = gp_Pnt(s.at[0], s.at[1], 0), t.plan.halfWidth = s.widthMm / 2, t.plan.halfDepth = s.lengthMm / 2;
    yard.things.push_back(std::move(t));
  }
  if (yard.things.empty()) return;
  for (const Object& o : document.objects())
    if (attr(o, "kind") == "wall")
      if (const auto b = boxOf(document, o)) yard.walls.push_back(*b);
  for (const OpeningRow& row : openingSchedule(document).rows) {
    if (row.kind == "window" || row.inner || std::abs(row.normal.Z()) > 0.5) continue;
    Plan p;
    p.front = gp_Vec(row.normal.X(), row.normal.Y(), 0), p.across = gp_Vec(-p.front.Y(), p.front.X(), 0);
    p.at = row.center, p.halfWidth = row.width / 2, p.halfDepth = 900.0;
    yard.doors.push_back(p);
  }
  for (Unit& u : units) u.ground = !ground || u.plan.at.Z() < *ground + 500.0;
  for (const Unit& u : units) {
    const auto meets = meetingOf(yard, u, u.plan);
    if (!meets) continue;
    // Along its own wall to the nearest place clear of all of them, of the doors and of the other units.
    const auto onWall = [&](const Plan& p) {
      const gp_Vec back = p.front * -1.0;
      for (const double s : {-1.0, 0.0, 1.0}) {
        bool there = false;
        for (double far = p.halfDepth; far <= p.halfDepth + 400.0 && !there; far += 40.0) {
          const gp_Pnt q = p.at.Translated(p.across * (s * p.halfWidth) + back * far);
          there = std::any_of(yard.walls.begin(), yard.walls.end(), [&](const Box& b) { return b.away(q.X(), q.Y()) < 1.0 && b.z1 > p.at.Z() + 100.0 && b.z0 < p.at.Z() + 2500.0; });
        }
        if (!there) return false;
      }
      return true;
    };
    std::optional<gp_Pnt> best;
    double least = 0;
    if (u.turned && onWall(u.plan))
      for (int k = 1; k <= 600 && !best; ++k) {
        const double by = (k % 2 ? 1 : -1) * 10.0 * ((k + 1) / 2);
        Plan p = u.plan;
        p.at.Translate(p.across * by);
        if (meetingOf(yard, u, p) || !onWall(p)) continue;
        if (std::any_of(yard.doors.begin(), yard.doors.end(), [&](const Plan& d) { return p.inside(d) > 1.0; })) continue;
        if (std::any_of(units.begin(), units.end(), [&](const Unit& o) { return o.id != u.id && p.inside(o.plan) > 1.0; })) continue;
        best = p.at, least = std::abs(by);
      }
    std::vector<ObjectId> ids{u.id};
    ids.insert(ids.end(), meets->ids.begin(), meets->ids.end());
    const std::string taken = "幅 " + whole(2 * u.plan.halfWidth) + "・奥行 " + whole(2 * u.plan.halfDepth);
    SiteFit& f = add(out, "outdoor_unit_meets", u.plan.at,
                     u.label + "（" + gridPlace(document, u.plan.at) + "）が、" + meets->with + (static_cast<unsigned char>(meets->with.back()) < 0x80 ? " " : "") + "に重なる（" + taken + " とみた、この図の目安。大きさは品番で確かめる）",
                     best ? "壁に沿って " + whole(least) + " mm ずらした（" + whole(best->X()) + ", " + whole(best->Y()) + "）なら重なりません。前と横の空きは製品の据付説明書で確かめます"
                          : "機器か、重なる物（段・ます・竪樋）の位置を変えます。前と横の空きは製品の据付説明書で確かめます",
                     std::move(ids));
    f.to = best;
  }
}

// --- the pipes through or under a porch, a stair, a balcony ---
void pipeFits(const Document& document, std::vector<SiteFit>& out) {
  std::vector<PipeRun> runs;
  std::map<ObjectId, std::string> open;  // what a drain's height wants
  for (PipeRun& r : serviceRunsIn(document))
    if (r.system != "power" && document.isVisible(r.id)) {
      // (codereview17: a drain drawn level by its slope and its basin's 管底, as the sleeves and the clashes have it)
      DrainHeights heights = drainHeights(document, r);
      r.points = std::move(heights.points);
      if (!heights.open.empty()) open[r.id] = heights.open;
      runs.push_back(std::move(r));
    }
  if (runs.empty()) return;
  constexpr double kUnder = 200.0;  // as a drain's (drain_under_porch)
  constexpr double kThrough = 20.0;
  std::map<ObjectId, PorchInfo> porches;
  for (PorchInfo& p : porchesIn(document)) porches.emplace(p.id, p);
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (kind != "porch" && kind != "stair" && kind != "balcony") continue;
    const auto b = document.isVisible(o.id) ? boxOf(document, o) : std::nullopt;
    if (!b) continue;
    TopoDS_Shape shape;
    std::map<std::string, std::array<double, 2>> lengths;  // by the pipe: through it, under it
    std::map<std::string, std::vector<ObjectId>> ids;
    std::map<std::string, gp_Pnt> at;
    for (const PipeRun& r : runs)
      for (std::size_t k = 1; k < r.points.size(); ++k) {
        const gp_Pnt &p = r.points[k - 1], &q = r.points[k];
        if (p.Distance(q) < 1.0 || std::max(p.X(), q.X()) <= b->x0 || std::min(p.X(), q.X()) >= b->x1 || std::max(p.Y(), q.Y()) <= b->y0 || std::min(p.Y(), q.Y()) >= b->y1 ||
            std::min(p.Z(), q.Z()) >= b->z1)
          continue;
        const std::string pipe = runSystemLabel(r.system) + (r.size.empty() ? "" : " " + r.size + " ");
        double through = 0, under = 0;
        gp_Pnt middle((p.XYZ() + q.XYZ()) / 2);
        if (std::max(p.Z(), q.Z()) > b->z0) {
          try {
            if (shape.IsNull()) shape = document.worldShape(o.id);
            BRepAlgoAPI_Common common(BRepBuilderAPI_MakeEdge(p, q).Edge(), shape);
            if (common.IsDone() && !common.Shape().IsNull()) {
              GProp_GProps props;
              BRepGProp::LinearProperties(common.Shape(), props);
              if (props.Mass() > 1.0) through = props.Mass(), middle = props.CentreOfMass();
            }
          } catch (const Standard_Failure&) {
          }
        }
        // Under a porch's floor: what is in its plan and lower than its concrete (one of a slanting wall by its own frame).
        if (const auto porch = porches.find(o.id); porch != porches.end()) {
          const PorchInfo& f = porch->second;
          double t0 = 0, t1 = 1;  // the part of the stretch within it, as drainFits' (SiteFitPlaces.cpp)
          const auto clip = [&](double from, double to, double lo, double hi) {
            const double d = to - from;
            if (std::abs(d) < 1e-9) {
              if (from <= lo || from >= hi) t1 = -1;
              return;
            }
            const double x = (lo - from) / d, y = (hi - from) / d;
            t0 = std::max(t0, std::min(x, y)), t1 = std::min(t1, std::max(x, y));
          };
          const auto on = [&](const gp_Pnt& c, const gp_Dir& way) { return gp_Vec(c.X() - f.face.X(), c.Y() - f.face.Y(), 0).Dot(gp_Vec(way)); };
          clip(on(p, f.along), on(q, f.along), f.u0, f.u1), clip(on(p, f.out), on(q, f.out), f.v0, f.v1), clip(p.Z(), q.Z(), -1e9, b->z0 + 0.5);
          if (t1 > t0) under = (t1 - t0) * std::hypot(q.X() - p.X(), q.Y() - p.Y());
        }
        if (through + under < 1.0) continue;
        lengths[pipe][0] += through, lengths[pipe][1] += under;
        if (std::find(ids[pipe].begin(), ids[pipe].end(), r.id) == ids[pipe].end()) ids[pipe].push_back(r.id);
        at.emplace(pipe, middle);
      }
    const std::string thing = nameOf(o, kind == "porch" ? "ポーチ" : kind == "stair" ? "階段" : "バルコニー");
    for (const auto& [pipe, length] : lengths) {
      std::vector<ObjectId> all = ids[pipe];
      std::string height;
      for (const ObjectId& id : all)
        if (const auto it = open.find(id); it != open.end()) height = "（管の高さは " + it->second + " が未入力で、描いた線の高さで見た）";
      all.push_back(o.id);
      if (length[0] > kThrough)
        add(out, "pipe_through_steps", at.at(pipe), pipe + "が、" + thing + (kind == "porch" ? " の床・段の中を " : kind == "stair" ? " の段・側板の中を " : " の床・手すりの中を ") + whole(length[0]) + " mm 通る" + height,
            "管を" + thing + " の外へ回すか、高さを変えます", std::move(all));
      else if (length[1] > kUnder)
        add(out, "pipe_through_steps", at.at(pipe), pipe + "が、" + thing + " の床・段の下を " + whole(length[1]) + " mm 通る（コンクリートの下で、点検も取り替えもできない）" + height,
            "管を床・段の外へ回すか、さや管に入れるかを決めます", std::move(all));
    }
  }
}

// --- the downlights by the walls, the posts and the beams ---
constexpr double kLightHole = 75.0;    // from a hole's middle to a wall's or a post's face: as from a 天井点検口's frame (SiteFitFraming.cpp)
constexpr double kLightBeam = 50.0;    // half a small hole
constexpr double kLightDepth = 100.0;  // over the ceiling: the body and its wires
void lightFits(const Document& document, std::vector<SiteFit>& out) {
  struct Thing {
    std::string name;
    Box box;
    const Object* o;
    bool beam;
    TopoDS_Shape shape;
  };
  static const std::map<std::string, std::string> kThings{{"wall", "壁"}, {"column", "柱"}, {"through_column", "柱"}, {"floor_beam", "床梁"}, {"rim_beam", "胴差"},
                                                          {"eave_beam", "桁"}, {"roof_beam", "小屋梁"}, {"joist", "根太"}};
  std::vector<Modeler::DeviceInfo> lights, hatches;
  for (const auto& d : Modeler::devicesIn(document)) {
    if (!document.isVisible(d.id)) continue;
    if (d.kind == "downlight") lights.push_back(d);
    if (d.kind == "ceiling_hatch") hatches.push_back(d);
  }
  if (lights.empty()) return;
  std::vector<Thing> things;
  for (const Object& o : document.objects()) {
    const auto name = kThings.find(attr(o, "kind"));
    if (name == kThings.end() || attr(o, "display_only") == "true") continue;
    const bool beam = name->second != "壁" && name->second != "柱";
    if (const auto b = boxOf(document, o)) things.push_back({name->second, *b, &o, beam, {}});
  }
  const StoreyRooms rooms(document);
  constexpr double kReach = 600.0;
  for (const auto& d : lights) {
    std::vector<Thing*> near;
    for (Thing& t : things) {
      const bool level = t.beam ? t.box.z1 > d.position.Z() + 1.0 && t.box.z0 < d.position.Z() + kLightDepth : t.box.z0 < d.position.Z() - 30.0 && t.box.z1 > d.position.Z() - 30.0;
      if (level && t.box.away(d.position.X(), d.position.Y()) < kReach + kLightHole) near.push_back(&t);
    }
    // The nearest wall or post, and the nearest beam, of a hole there.
    struct Found {
      std::string face, beam;
      double away = 1e300;
      std::vector<ObjectId> ids;
      bool any() const { return !face.empty() || !beam.empty(); }
    };
    const auto look = [&](const gp_Pnt& p) {
      Found f;
      for (Thing* t : near) {
        const double keep = t->beam ? kLightBeam : kLightHole;
        if (t->box.away(p.X(), p.Y()) >= keep) continue;
        double away = 1e300;
        try {
          if (t->shape.IsNull()) t->shape = document.worldShape(t->o->id);
          const TopoDS_Shape hole = t->beam ? TopoDS_Shape(BRepBuilderAPI_MakeEdge(p.Translated(gp_Vec(0, 0, 1)), p.Translated(gp_Vec(0, 0, kLightDepth))).Edge())
                                            : TopoDS_Shape(BRepBuilderAPI_MakeVertex(p.Translated(gp_Vec(0, 0, -30))).Vertex());
          BRepExtrema_DistShapeShape far(hole, t->shape);
          if (far.IsDone()) away = far.InnerSolution() ? 0.0 : far.Value();
        } catch (const Standard_Failure&) {
        }
        if (away >= keep) continue;
        if (t->beam) f.beam = t->name;
        else if (away < f.away) f.face = t->name, f.away = away;
        f.ids.push_back(t->o->id);
      }
      return f;
    };
    const Found now = look(d.position);
    if (!now.any()) continue;
    const RoomInfo* room = rooms.at(d.position);
    std::optional<gp_Pnt> best;
    double least = 0;
    if (room)
      for (double by = 10.0; by <= kReach && !best; by += 10.0)
        for (const auto& [x, y] : {std::array<double, 2>{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0.7071, 0.7071}, {-0.7071, 0.7071}, {0.7071, -0.7071}, {-0.7071, -0.7071}}) {
          const gp_Pnt p(std::round(d.position.X() + x * by), std::round(d.position.Y() + y * by), d.position.Z());
          if (rooms.at(p) != room || look(p).any()) continue;
          if (std::any_of(lights.begin(), lights.end(), [&](const auto& l) { return l.id != d.id && l.position.Distance(p) < 300.0; })) continue;
          if (std::any_of(hatches.begin(), hatches.end(), [&](const auto& h) {  // (a hatch with no size is taken as 600 square: SiteFitFraming.cpp)
                return std::abs(h.position.Z() - p.Z()) < 100.0 && std::max(std::abs(h.position.X() - p.X()), std::abs(h.position.Y() - p.Y())) < 300.0 + kLightHole;
              }))
            continue;
          best = p, least = by;
          break;
        }
    const std::string place = gridPlace(document, d.position), head = "ダウンライト（" + place + "）の";
    const std::string text = !now.face.empty() ? head + "芯が、" + now.face + (now.away < 1.0 ? "の中にある" : "の面から " + whole(now.away) + " mm しか離れていない") + (now.beam.empty() ? "" : "。すぐ上に" + now.beam + "も通る")
                                               : head + "すぐ上（天井から " + whole(kLightDepth) + " mm の中）を" + now.beam + "が通る";
    std::vector<ObjectId> ids{d.id};
    ids.insert(ids.end(), now.ids.begin(), now.ids.end());
    SiteFit& f = add(out, "ceiling_light_framing", d.position, text + "（この図の目安。照明の穴の大きさと深さは品番で確かめる）",
                     best ? "いちばん近い空いた所は（" + whole(best->X()) + ", " + whole(best->Y()) + "）で、" + whole(least) + " mm ずらすと当たりません。並びは人が見て決めます" : "この近くに空いた所がありません。照明の種類か位置を変えます",
                     std::move(ids));
    f.to = best;
    f.name = (room && !room->name.empty() ? room->name + " " : std::string()) + place;
    if (!now.face.empty()) f.kinds.push_back("ダウンライトの芯が壁・柱に近い（" + whole(kLightHole) + " mm 未満。この図の目安で、穴の大きさは品番で確かめる）");
    if (!now.beam.empty()) f.kinds.push_back("ダウンライトのすぐ上を梁・根太が通る（天井から " + whole(kLightDepth) + " mm の中。この図の目安で、深さは品番で確かめる）");
  }
}
}  // namespace

void siteFitsOfTheOutside(const Document& document, std::vector<SiteFit>& out) {
  unitFits(document, out);
  pipeFits(document, out);
  lightFits(document, out);
}
}  // namespace sbr::doc
