// Lane floor1: see sbr/doc/FloorDiaphragm.h and docs/lanes/structurecalc.md.
#include "sbr/doc/FloorDiaphragm.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <set>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Pln.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionAssist.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/ConstructionWall.h"
#include "sbr/FrameBraces.h"
#include "sbr/FrameJoints.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/JointCheck.h"  // braceFrictionFactor
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "PublicSources.h"
#include "sbr/doc/SeismicLoad.h"  // unreadStoreys

namespace sbr::doc {
namespace {
using json = nlohmann::json;
using construction::RoofFitLoop;
using construction::RoofFitPlane;
using Stretches = std::vector<std::pair<double, double>>;

constexpr const char* kKey = "floor_diaphragm";
constexpr const char* kWhere = "ツール › 木造 › 水平構面（床・屋根）の検定...（AI では set_floor_diaphragm）";
constexpr double kUnit = 1.96;        // kN/m of 倍率 1
constexpr double kSameLine = 100.0;   // mm: walls this near stand on one line
constexpr double kSliver = 150.0;     // mm: a strip this narrow is a beam's or a wall's thickness, not a place of the plane
constexpr double kEps = 0.5;          // mm: beside a corner, not on it
constexpr double kOpening = 300.0;    // mm: boards with no slab under this much are over an opening, not over the slab's rim

std::string num(double v, int digits) {
  char b[64];
  if (std::abs(v) < 0.5 * std::pow(10.0, -digits)) v = 0;  // not 「-0.00」
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::optional<double> numberOf(const json& o, const char* key) {
  if (!o.is_object() || !o.contains(key) || !o.at(key).is_number()) return std::nullopt;
  return o.at(key).get<double>();
}
std::string textOf(const json& o, const char* key) {
  return o.is_object() && o.contains(key) && o.at(key).is_string() ? o.at(key).get<std::string>() : std::string();
}
json member(const json& o, const char* key) {
  return o.is_object() && o.contains(key) && o.at(key).is_object() ? o.at(key) : json::object();
}
json listOf(const json& o, const char* key) {
  return o.is_object() && o.contains(key) && o.at(key).is_array() ? o.at(key) : json::array();
}
json opt(const std::optional<double>& v) { return v ? json(*v) : json(nullptr); }

const DiaphragmRow* rowOf(const std::string& id) {
  for (const auto& r : diaphragmRows())
    if (r.id == id) return &r;
  return nullptr;
}
const DiaphragmJointRow* jointRowOf(const std::string& id) {
  for (const auto& r : diaphragmJointRows())
    if (r.id == id) return &r;
  return nullptr;
}

// ---- stretches on a scan line ----
double total(const Stretches& s) {
  double sum = 0;
  for (const auto& [a, b] : s) sum += b - a;
  return sum;
}
Stretches united(Stretches s, double gap = 0.05) {
  std::sort(s.begin(), s.end());
  Stretches out;
  for (const auto& p : s)
    if (!out.empty() && p.first <= out.back().second + gap) out.back().second = std::max(out.back().second, p.second);
    else out.push_back(p);
  return out;
}
Stretches common(const Stretches& a, const Stretches& b) {
  Stretches out;
  for (const auto& p : a)
    for (const auto& q : b)
      if (const double lo = std::max(p.first, q.first), hi = std::min(p.second, q.second); hi > lo) out.push_back({lo, hi});
  return united(out);
}
Stretches without(const Stretches& a, const Stretches& b) {
  Stretches out;
  const Stretches cut = united(b);
  for (auto p : a) {
    for (const auto& q : cut) {
      if (q.second <= p.first || q.first >= p.second) continue;
      if (q.first > p.first) out.push_back({p.first, q.first});
      p.first = q.second;
      if (p.first >= p.second) break;
    }
    if (p.second > p.first) out.push_back(p);
  }
  return out;
}

struct Rect {
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
RoofFitLoop loopOf(const Rect& r) { return {{r.x0, r.y0}, {r.x1, r.y0}, {r.x1, r.y1}, {r.x0, r.y1}}; }
std::optional<Rect> rectOf(const json& j) {
  if (!j.is_array() || j.size() != 4) return std::nullopt;
  for (const auto& v : j)
    if (!v.is_number() || !std::isfinite(v.get<double>()) || std::abs(v.get<double>()) > 1e7) return std::nullopt;
  const double a = j[0], b = j[1], c = j[2], d = j[3];
  Rect r{std::min(a, c), std::min(b, d), std::max(a, c), std::max(b, d)};
  return r.x1 - r.x0 >= 1 && r.y1 - r.y0 >= 1 ? std::optional<Rect>(r) : std::nullopt;
}

// A direction's way of looking: the force along `x` ? X : Y; s runs along the beam (across the force), t is the depth.
struct View {
  bool x = true;
  double s(double px, double py) const { return x ? py : px; }
  double t(double px, double py) const { return x ? px : py; }
  Stretches clip(const RoofFitPlane& p, double at) const { return x ? p.clip(0, at, 1, 0) : p.clip(at, 0, 0, 1); }
  double s0(const Rect& r) const { return x ? r.y0 : r.x0; }
  double s1(const Rect& r) const { return x ? r.y1 : r.x1; }
  double t0(const Rect& r) const { return x ? r.x0 : r.y0; }
  double t1(const Rect& r) const { return x ? r.x1 : r.y1; }
};

// A part of the plane with one make: a floor (its boards or slabs together) or a roof.
struct Surface {
  std::string key, label, kind;     // floor | roof
  RoofFitPlane plan;                // its faces in plan
  std::optional<RoofFitPlane> within;  // a roof: the lines it bears on (its eaves are outside the plane)
  std::optional<RoofFitPlane> slab;    // the frame's boards: the floor tool's slab there, whose openings (a stair's) the boards may not have
  std::string make;                 // what the model says of it
  double slopeDeg = 0.0;            // the steepest plane
  // The choice:
  std::string row, source;
  std::optional<double> dq;         // kN/m
  std::string text, why;
};
std::string beamWord(const std::string& role) {
  return role == "rim_beam" ? "胴差" : role == "eave_beam" ? "軒桁" : role == "floor_beam" ? "床梁" : role == "roof_beam" ? "小屋梁" : "梁";
}
struct Beam {
  const Object* object = nullptr;
  std::string role;
  gp_Pnt a, b;
  double depth = 0.0;
  bool alongX() const { return std::abs(b.X() - a.X()) >= std::abs(b.Y() - a.Y()); }
  bool level() const { return std::abs(a.Z() - b.Z()) < 1.0; }
  // Runs along the beam of view v (s changes).
  bool runsAlong(const View& v) const { return alongX() != v.x; }
  double line(const View& v) const { return v.t((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2); }
  double from(const View& v) const { return std::min(v.s(a.X(), a.Y()), v.s(b.X(), b.Y())); }
  double to(const View& v) const { return std::max(v.s(a.X(), a.Y()), v.s(b.X(), b.Y())); }
};
struct BraceRegion {
  Rect rect;
  int count = 0;
  double depth = 0.0;               // the smallest depth of the beams the 火打 hold
  double multiplier = 0.0, dq = 0.0;
  std::string why;
  bool given = false;
};
struct Override {
  bool stands = false;              // over a place with no floor of the model, for the most part: something told there on purpose
  Rect rect;
  bool open = false;                // no floor there
  std::string name, row, source, text;
  std::optional<double> dq;
};
struct WallOn {
  std::string id, storey, direction;
  double line = 0, a = 0, b = 0;
  std::optional<double> ratio, braceRatio;
  bool counted = false;
};
struct Storey {
  std::string name, plane;
  double fl = 0, top = 0;           // its floor; the floor above it (the top storey: its roof's bearing)
  bool hasFloorAbove = false;
  std::vector<Surface> surfaces;
  std::vector<Beam> beams;
  std::vector<BraceRegion> regions;
  std::vector<Override> areas;
  int braces = 0, unplaced = 0, weak = 0;
};

// The faces of a slab that look up, as plan polygons.
void upwardFaces(const TopoDS_Shape& shape, RoofFitPlane& plan) {
  for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    BRepAdaptor_Surface surface(face);
    if (surface.GetType() != GeomAbs_Plane) continue;
    gp_Dir normal = surface.Plane().Axis().Direction();
    if (!surface.Plane().Direct()) normal.Reverse();
    if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
    if (normal.Z() < 1 - 1e-6) continue;
    std::vector<RoofFitLoop> loops;
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
      RoofFitLoop loop;
      for (BRepTools_WireExplorer edge(TopoDS::Wire(w.Current()), face); edge.More(); edge.Next()) {
        BRepAdaptor_Curve c(edge.Current());
        const bool back = edge.Current().Orientation() == TopAbs_REVERSED;
        const int steps = c.GetType() == GeomAbs_Line ? 1 : 24;
        for (int i = 0; i < steps; ++i) {
          const double k = static_cast<double>(back ? steps - i : i) / steps;
          const gp_Pnt p = c.Value(c.FirstParameter() + (c.LastParameter() - c.FirstParameter()) * k);
          loop.push_back({p.X(), p.Y()});
        }
      }
      if (loop.size() >= 3) loops.push_back(std::move(loop));
    }
    if (!loops.empty()) plan.faces.push_back(std::move(loops));
  }
}

std::optional<LinearMember> memberOf(const Document& d, const Object& o, gp_Pnt& a, gp_Pnt& b) {
  const auto expanded = construction::frameMemberObject(d, o);
  const Object& own = expanded ? *expanded : o;
  const auto* m = std::get_if<LinearMember>(&own.recipe.base);
  if (!m) return std::nullopt;
  const gp_Trsf world = d.parentTransform(o) * own.transform;
  a = m->start.Transformed(world);
  b = m->end.Transformed(world);
  return *m;
}

// The axes of the model's grid, for the names of the lines.
struct Axes {
  std::vector<std::pair<std::string, double>> x, y;  // X axes by their world X; Y axes by their world Y
  std::string at(const View& v, double s) const {
    for (const auto& [name, w] : v.x ? y : x)
      if (std::abs(w - s) <= kSameLine) return name;
    return (v.x ? "Y=" : "X=") + num(s, 0);
  }
};
Axes axesOf(const Document& d) {
  Axes out;
  for (const auto& o : d.objects()) {
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (!group || !group->grid) continue;
    const gp_Trsf w = d.worldTransform(o);
    if (std::abs(w.Value(1, 2)) > 1e-9 || std::abs(w.Value(2, 1)) > 1e-9) continue;  // turned: no names for X and Y lines
    for (const auto& a : group->grid->x) out.x.push_back({a.name, gp_Pnt(a.offset, 0, 0).Transformed(w).X()});
    for (const auto& a : group->grid->y) out.y.push_back({a.name, gp_Pnt(0, a.offset, 0).Transformed(w).Y()});
    break;
  }
  return out;
}

// The part of polygon (h, z) between h = lo and h = hi: its area.
double stripArea(std::vector<std::array<double, 2>> p, double lo, double hi) {
  for (const bool upper : {false, true}) {
    std::vector<std::array<double, 2>> q;
    const double at = upper ? hi : lo;
    const auto in = [&](const std::array<double, 2>& c) { return upper ? c[0] <= at : c[0] >= at; };
    for (std::size_t i = 0; i < p.size(); ++i) {
      const auto &a = p[i], &b = p[(i + 1) % p.size()];
      if (in(a)) q.push_back(a);
      if (in(a) != in(b)) q.push_back({at, a[1] + (b[1] - a[1]) * (at - a[0]) / (b[0] - a[0])});
    }
    p = std::move(q);
  }
  double area = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const auto &a = p[i], &b = p[(i + 1) % p.size()];
    area += a[0] * b[1] - b[0] * a[1];
  }
  return std::abs(area) / 2;
}

// ---- the study ----
struct Study {
  const Document& d;
  const json in;
  std::vector<DiaphragmLineForce> computed;
  Axes axes;
  std::vector<Storey> storeys;
  std::vector<WallOn> walls;
  json missing = json::array(), notes = json::array();

  Study(const Document& document, const std::vector<DiaphragmLineForce>& given)
      : d(document), in(json::parse(floorDiaphragmInputs(document))), computed(given), axes(axesOf(document)) {}

  void miss(const std::string& t) {
    if (std::find(missing.begin(), missing.end(), t) == missing.end()) missing.push_back(t);
  }
  void note(const std::string& t) {
    if (std::find(notes.begin(), notes.end(), t) == notes.end()) notes.push_back(t);
  }
  int storeyAt(double z) const {
    int at = -1;
    for (std::size_t i = 0; i < storeys.size(); ++i)
      if (z >= storeys[i].fl - 100) at = static_cast<int>(i);
    return at;
  }

  void readStoreys() {
    for (const AreaRow& r : areaTable(d).rows) {
      if (!r.enclosedKnown || !r.legalKnown || r.level.empty() || r.basement || !(r.legalFloor > 0)) continue;
      Storey s;
      s.name = r.level;
      s.fl = r.elevation;
      storeys.push_back(std::move(s));
    }
    for (std::size_t i = 0; i + 1 < storeys.size(); ++i) {
      storeys[i].top = storeys[i + 1].fl;
      storeys[i].hasFloorAbove = true;
      storeys[i].plane = storeys[i + 1].name + " の床と、" + storeys[i].name + " の階の屋根";
    }
    // Lane structaudit2: a storey that cannot be read would leave its plane, and the walls standing on it, out in silence.
    for (const std::string& lost : unreadStoreys(d)) miss(lost);
    if (storeys.empty()) return miss("建物の階（レベルと壁の囲い、床）がモデルから読めません");
    storeys.back().plane = storeys.back().name + " の階の屋根・小屋ばり組";
    storeys.back().top = storeys.back().fl;
  }

  void choose(Surface& s) {
    const json c = member(member(in, "surfaces"), s.key.c_str());
    s.source = textOf(c, "source");
    s.row = textOf(c, "row");
    if (const auto v = numberOf(c, "kn_m")) {
      s.dq = *v;
      s.text = num(*v, 2) + " kN/m（入力の値。出典：" + s.source + "）";
      return;
    }
    if (s.row.empty()) {
      s.why = s.label + " の仕様（張り方・くぎ）";
      return;
    }
    const DiaphragmRow* r = rowOf(s.row);
    if (!r || r->group != s.kind) {
      s.why = s.label + " の仕様（選んだ行が、この部位の行ではない）";
      return;
    }
    double m = r->multiplier;
    std::string item = r->item;
    if (s.kind == "roof") {
      if (s.slopeDeg > 45 + 1e-6) {
        s.why = s.label + " は勾配が 45 度を超え、告示の行が当たらない。耐力と出典";
        return;
      }
      const bool low = s.slopeDeg <= 30 + 1e-6;
      if (low) m = r->lowSlope;
      item = s.row == "roof_ply" ? (low ? "(12)" : "(11)") : (low ? "(14)" : "(13)");
    }
    s.dq = m * kUnit;
    s.text = "存在床倍率 " + num(m, 2) + "（表の" + item + "）× 1.96 = " + num(*s.dq, 2) + " kN/m";
  }

  void readSurfaces() {
    // Floors: the frame's boards; the slabs where the frame has none at that floor.
    std::vector<Surface> boards(storeys.size()), slabs(storeys.size());
    std::vector<std::set<std::string>> makes(storeys.size());
    for (const auto& o : d.objects()) {
      const std::string kind = attr(o, "kind");
      if ((kind != "floor_sheathing" && kind != "slab") || o.shape.IsNull()) continue;
      const Bnd_Box box = construction::lineBounds(d, o);
      if (box.IsVoid()) continue;
      Rect r;
      double z0, z1;
      box.Get(r.x0, r.y0, z0, r.x1, r.y1, z1);
      for (std::size_t i = 0; i < storeys.size(); ++i) {
        if (!storeys[i].hasFloorAbove || std::abs(z1 - storeys[i].top) > 300) continue;
        if (kind == "slab") {
          upwardFaces(d.worldShape(o), slabs[i].plan);
        } else {
          const double gap = box.GetGap();
          boards[i].plan.faces.push_back({loopOf({r.x0 + gap, r.y0 + gap, r.x1 - gap, r.y1 - gap})});
          makes[i].insert("架構の床板 " + num(z1 - z0 - 2 * gap, 0) + " mm");
        }
      }
    }
    for (std::size_t i = 0; i < storeys.size(); ++i) {
      if (!storeys[i].hasFloorAbove) continue;
      const bool framed = !boards[i].plan.faces.empty();
      Surface s = framed ? std::move(boards[i]) : std::move(slabs[i]);
      // Lane structaudit2: a slab over most of the boards tells the openings too (a stair opened in it after the frame was made).
      if (framed && slabs[i].plan.planArea() >= 0.5 * s.plan.planArea()) s.slab = std::move(slabs[i].plan);
      if (s.plan.faces.empty()) {
        note(storeys[i + 1].name + " の床の形（床の道具の床か、架構の床板）がモデルに無いので、床は 0 と数えています");
        continue;
      }
      s.kind = "floor";
      s.key = "floor:" + storeys[i + 1].name;
      s.label = storeys[i + 1].name + " の床";
      for (const auto& m : makes[i]) s.make += (s.make.empty() ? "" : "・") + m;
      if (s.make.empty()) s.make = "床の道具の床";
      choose(s);
      if (s.slab) {
        Surface whole = s;
        whole.slab.reset();
        double lost = 0;
        for (double at = 50; at < 200000; at += 100) {  // from the plan's least Y
          const double y = leastY(s.plan) + at;
          if (y > mostY(s.plan)) break;
          lost += total(covered(whole, View{true}, y)) - total(covered(s, View{true}, y));
        }
        if (lost * 100 > 0.1e6)
          note(s.label + "：架構の床板はあるが、床の道具の床が開いている所（階段・吹抜けなど）が約 " + num(lost * 100 / 1e6, 1) + " ㎡あります。床の無い所と数えています（架構を作り直すと床板も合います）");
      }
      storeys[i].surfaces.push_back(std::move(s));
    }
    for (const auto& r : construction::roofsToFit(d, gp_Trsf())) {
      int at = storeyAt(r.bearing - 300);
      if (at < 0) continue;
      Surface s;
      s.kind = "roof";
      s.key = "roof:" + r.id;
      s.label = "屋根「" + r.name + "」";
      for (const auto& p : r.planes) {
        s.plan.faces.insert(s.plan.faces.end(), p.faces.begin(), p.faces.end());
        s.slopeDeg = std::max(s.slopeDeg, std::atan(p.slope()) * 180 / M_PI);
      }
      if (r.outline.size() >= 3) {
        s.within.emplace();
        s.within->faces.push_back({r.outline});
      }
      // Lane structaudit2: a 下屋 bearing a little over the upper floor is the lower storey's all the same: beside the upper storey's
      // walls, not over what they enclose. In the upper plane it would add a strength that plane has not.
      if (at > 0 && r.bearing < storeys[static_cast<std::size_t>(at)].fl + 1500) {
        RoofFitPlane upper;
        for (const auto& poly : Modeler::enclosedOutlines(d, storeys[static_cast<std::size_t>(at)].fl)) {
          RoofFitLoop loop;
          for (const gp_Pnt& p : poly) loop.push_back({p.X(), p.Y()});
          if (loop.size() >= 3) upper.faces.push_back({loop});
        }
        double own = 0, over = 0;
        for (double y = leastY(s.plan) + 50; y < mostY(s.plan); y += 100) {
          const Stretches c = covered(s, View{true}, y);
          own += total(c), over += total(common(c, united(View{true}.clip(upper, y))));
        }
        if (!upper.faces.empty() && own > 0 && over < 0.5 * own) --at;
      }
      s.make = "勾配 " + num(s.slopeDeg, 1) + " 度";
      choose(s);
      auto& st = storeys[static_cast<std::size_t>(at)];
      if (!st.hasFloorAbove) st.top = std::max(st.top, r.bearing);
      st.surfaces.push_back(std::move(s));
    }
    for (const auto& a : listOf(in, "areas")) {
      Override o;
      o.rect = *rectOf(a.at("rect"));
      o.open = a.value("void", false);
      o.name = textOf(a, "name");
      if (o.name.empty()) o.name = o.open ? "床の無い所（入力）" : "仕様の違う所（入力）";
      o.row = textOf(a, "row");
      o.source = textOf(a, "source");
      if (const auto v = numberOf(a, "kn_m")) o.dq = *v, o.text = num(*v, 2) + " kN/m（入力の値。出典：" + o.source + "）";
      else if (const DiaphragmRow* r = rowOf(o.row))
        o.dq = r->multiplier * kUnit, o.text = "存在床倍率 " + num(r->multiplier, 2) + "（表の" + r->item + "）× 1.96 = " + num(*o.dq, 2) + " kN/m";
      bool found = false;
      for (auto& s : storeys)
        if (s.name == textOf(a, "storey")) s.areas.push_back(o), found = true;
      if (!found) note("「" + o.name + "」の階「" + textOf(a, "storey") + "」が今のモデルに無いので使っていません");
    }
    // Lane structaudit2: a part 「made otherwise」 is a part of the floor there is: what of it runs over a 吹抜け or outside the house is 0.
    // One laid for the most part where the model has none (a floor the model has not) is the person's word: counted, and told.
    for (auto& s : storeys)
      for (auto& a : s.areas) {
        if (a.open || s.surfaces.empty()) continue;
        double off = 0;
        for (double y = a.rect.y0 + 50; y < a.rect.y1; y += 100) off += total(without({{a.rect.x0, a.rect.x1}}, modelled(s, View{true}, y))) * 100;
        a.stands = off > 0.5 * (a.rect.x1 - a.rect.x0) * (a.rect.y1 - a.rect.y0);
        if (a.stands) note("「" + a.name + "」（" + s.name + "）は、モデルに床・屋根が無い所（約 " + num(off / 1e6, 1) + " ㎡）に、入力の耐力をそのまま数えています。そこに本当に床があるか確かめます");
        else if (off > 0.1e6) note("「" + a.name + "」（" + s.name + "）の範囲のうち約 " + num(off / 1e6, 1) + " ㎡は、モデルに床・屋根が無い所（吹抜け・建物の外）なので 0 と数えています");
      }
  }

  void readMembers() {
    static const std::set<std::string> roles = {"rim_beam", "floor_beam", "eave_beam", "roof_beam", "beam", "girder"};
    struct Brace {
      gp_Pnt a, b;
      double lesser = 0;
      int storey = -1;
    };
    std::vector<Brace> braces;
    for (const auto& o : d.objects()) {
      const std::string kind = attr(o, "kind");
      const bool brace = kind == "horizontal_brace";
      if ((!brace && !roles.count(kind)) || o.isContainer() || attr(o, "display_only") == "true") continue;
      gp_Pnt a, b;
      const auto m = memberOf(d, o, a, b);
      if (!m) {
        note((brace ? "火打「" : "横架材「") + o.name + "」は形を直してあって軸が読めないので、数えていません");
        continue;
      }
      const int at = storeyAt(std::max(a.Z(), b.Z()) - 300);
      if (at < 0) continue;
      if (brace) {
        braces.push_back({a, b, std::min(m->section.width, m->section.depth), at});
        continue;
      }
      Beam beam{&o, kind, a, b, m->section.depth};
      if (beam.level()) storeys[static_cast<std::size_t>(at)].beams.push_back(beam);
    }
    const json ok = member(in, "braces");
    for (std::size_t i = 0; i < storeys.size(); ++i) {
      Storey& s = storeys[i];
      const auto touch = [](const Beam& b, const gp_Pnt& p) {  // the 火打's end is on the beam, in plan
        const double x0 = std::min(b.a.X(), b.b.X()), x1 = std::max(b.a.X(), b.b.X()), y0 = std::min(b.a.Y(), b.b.Y()), y1 = std::max(b.a.Y(), b.b.Y());
        return p.X() > x0 - kSliver && p.X() < x1 + kSliver && p.Y() > y0 - kSliver && p.Y() < y1 + kSliver && std::abs(p.Z() - b.a.Z()) < 600;
      };
      std::set<const Beam*> holds;
      for (const auto& b : braces)
        if (b.storey == static_cast<int>(i))
          for (const auto& beam : s.beams)
            if (touch(beam, b.a) || touch(beam, b.b)) holds.insert(&beam);
      for (const auto& r : listOf(in, "brace_regions"))
        if (textOf(r, "storey") == s.name) {
          BraceRegion g;
          g.rect = *rectOf(r.at("rect"));
          g.given = true;
          s.regions.push_back(g);
        }
      const bool drawn = !s.regions.empty();
      for (const auto& b : braces) {
        if (b.storey != static_cast<int>(i)) continue;
        ++s.braces;
        if (b.lesser < 90 - 1e-6 && !ok.value("ok", false)) {
          ++s.weak;
          continue;
        }
        const double x = (b.a.X() + b.b.X()) / 2, y = (b.a.Y() + b.b.Y()) / 2;
        BraceRegion* region = nullptr;
        for (auto& r : s.regions)
          if (x > r.rect.x0 && x < r.rect.x1 && y > r.rect.y0 && y < r.rect.y1 && (drawn == r.given)) region = &r;
        if (!region && !drawn) {
          // Out from the 火打 to the nearest beam that holds a 火打, on each side: the frame it stiffens. A 小梁 between
          // that holds none does not make the frame smaller (the smaller area would read stronger).
          std::optional<double> x0, x1, y0, y1;
          for (const Beam* beam : holds) {
            const double cx = (beam->a.X() + beam->b.X()) / 2, cy = (beam->a.Y() + beam->b.Y()) / 2;
            if (beam->alongX()) {
              if (x < std::min(beam->a.X(), beam->b.X()) - 1 || x > std::max(beam->a.X(), beam->b.X()) + 1) continue;
              if (cy <= y && (!y0 || cy > *y0)) y0 = cy;
              if (cy > y && (!y1 || cy < *y1)) y1 = cy;
            } else {
              if (y < std::min(beam->a.Y(), beam->b.Y()) - 1 || y > std::max(beam->a.Y(), beam->b.Y()) + 1) continue;
              if (cx <= x && (!x0 || cx > *x0)) x0 = cx;
              if (cx > x && (!x1 || cx < *x1)) x1 = cx;
            }
          }
          if (x0 && x1 && y0 && y1) {
            BraceRegion g;
            g.rect = {*x0, *y0, *x1, *y1};
            for (auto& r : s.regions)
              if (std::abs(r.rect.x0 - *x0) + std::abs(r.rect.x1 - *x1) + std::abs(r.rect.y0 - *y0) + std::abs(r.rect.y1 - *y1) < 4) region = &r;
            if (!region) s.regions.push_back(g), region = &s.regions.back();
          }
        }
        if (!region) {
          ++s.unplaced;
          continue;
        }
        ++region->count;
        for (const Beam* beam : holds)
          if (touch(*beam, b.a) || touch(*beam, b.b)) region->depth = region->depth > 0 ? std::min(region->depth, beam->depth) : beam->depth;
      }
      for (auto& r : s.regions) {
        const double area = (r.rect.x1 - r.rect.x0) * (r.rect.y1 - r.rect.y0) / 1e6;
        r.multiplier = r.count ? floorBraceMultiplier(area / r.count, r.depth) : 0;
        r.dq = r.multiplier * kUnit;
        r.why = !r.count ? "火打が無い" : r.multiplier > 0 ? "" : r.depth < 105 - 1e-6 ? "取り付く横架材のせいが 105 mm 未満" : "1 本あたり 5 ㎡を超える";
      }
      if (s.unplaced) note(s.name + " の上の火打 " + std::to_string(s.unplaced) + " 本は、囲む横架材が読めないので数えていません（brace_regions で範囲を入れられます）");
      if (s.weak) note(s.name + " の上の火打 " + std::to_string(s.weak) + " 本は、短辺が 90 mm 未満か鋼製で、告示の「90 mm 以上の製材と同等」を確かめていないので数えていません（braces に出典つきで入れます）");
    }
  }

  void readWalls() {
    const auto checked = construction::checkWallQuantity(d);
    if (!checked) return note("壁量計算の耐力壁が読めないので、耐力壁線は入力した線だけです：" + checked.error());
    const json r = json::parse(*checked, nullptr, false);
    if (!r.is_object()) return;
    const json floors = listOf(member(r, "inputs"), "floors");
    std::map<std::string, std::string> nameOf;
    for (std::size_t i = 0; i < floors.size(); ++i) {
      const std::string id = textOf(floors[i], "id"), name = textOf(floors[i], "name");
      for (const auto& s : storeys)
        if (s.name == name || s.name == id) nameOf[id] = s.name;
      if (!nameOf.count(id) && floors.size() == storeys.size()) nameOf[id] = storeys[i].name;
    }
    for (auto& c : computed)  // named by the wall calculation's storey id: the same storey here (lane link1)
      if (const auto it = nameOf.find(c.storey); it != nameOf.end()) c.storey = it->second;
    std::set<std::string> uncounted;
    for (const auto& w : listOf(r, "walls")) {
      if (!w.contains("start") || !w.at("start").is_array() || !nameOf.count(textOf(w, "floor"))) continue;
      WallOn o;
      o.id = textOf(w, "id");
      o.storey = nameOf[textOf(w, "floor")];
      o.direction = textOf(w, "direction");
      const View v{o.direction == "X"};
      const double x0 = w.at("start")[0], y0 = w.at("start")[1], x1 = w.at("end")[0], y1 = w.at("end")[1];
      o.line = v.s(x0, y0);
      o.a = std::min(v.t(x0, y0), v.t(x1, y1));
      o.b = std::max(v.t(x0, y0), v.t(x1, y1));
      o.ratio = numberOf(w, "ratio");
      o.braceRatio = numberOf(w, "brace_ratio");
      o.counted = numberOf(w, "effective_m").value_or(0) > 0;
      if (!o.counted) uncounted.insert(o.storey + " " + o.id);
      walls.push_back(std::move(o));
    }
    if (!uncounted.empty()) {
      std::string list;
      int n = 0;
      for (const auto& u : uncounted)
        if (++n <= 6) list += (list.empty() ? "" : "、") + u;
      note("壁量計算で数えていない壁（確かめていない仕様など）が " + std::to_string(uncounted.size()) + " か所あり、その壁だけの線は耐力壁線に入れていません：" + list + (n > 6 ? " など" : ""));
    }
  }

  // ---- a scan ----
  struct Part {
    std::string what, text, why;
    std::optional<double> dq;
    double depthMm = 0;
  };
  struct Scan {
    double at = 0, overall = 0, t0 = 0, t1 = 0, depth = 0;  // mm; depth: with a floor or a roof
    int pieces = 0;                                          // separate parts across the depth
    double doubled = 0;                                      // mm: two surfaces of the model over each other: the stronger alone counts
    std::vector<Part> parts;
    std::optional<double> qa;                                // kN
  };
  Stretches covered(const Surface& s, const View& v, double at) const {
    Stretches c = united(v.clip(s.plan, at));
    if (s.slab) {
      Stretches open;
      for (const auto& p : without(c, united(v.clip(*s.slab, at))))
        if (p.second - p.first > kOpening) open.push_back(p);
      c = without(c, open);
    }
    return s.within ? common(c, v.clip(*s.within, at)) : c;
  }
  // Where the model has a floor or a roof.
  Stretches modelled(const Storey& s, const View& v, double at) const {
    Stretches all;
    for (const auto& f : s.surfaces) {
      const Stretches c = covered(f, v, at);
      all.insert(all.end(), c.begin(), c.end());
    }
    return united(all);
  }
  static double leastY(const RoofFitPlane& p) {
    double y = std::numeric_limits<double>::infinity();
    for (const auto& f : p.faces)
      for (const auto& l : f)
        for (const auto& q : l) y = std::min(y, static_cast<double>(q.y));
    return y;
  }
  static double mostY(const RoofFitPlane& p) {
    double y = -std::numeric_limits<double>::infinity();
    for (const auto& f : p.faces)
      for (const auto& l : f)
        for (const auto& q : l) y = std::max(y, static_cast<double>(q.y));
    return y;
  }
  Scan scan(const Storey& s, const View& v, double at) const {
    Scan out;
    out.at = at;
    Stretches all, cut;
    for (const auto& a : s.areas)
      if (at > v.s0(a.rect) && at < v.s1(a.rect)) cut.push_back({v.t0(a.rect), v.t1(a.rect)});
    double lo = std::numeric_limits<double>::infinity(), hi = -lo, sum = 0;
    bool known = true;
    const auto add = [&](const std::string& what, const std::string& text, const std::string& why, const std::optional<double>& dq, double depth) {
      if (depth < 1) return;
      out.parts.push_back({what, text, why, dq, depth});
      if (dq) sum += *dq * depth / 1000;
      else known = false;
    };
    // Lane structaudit2: a floor and a roof (or two roofs) over each other in plan, e.g. a 下屋 roof not cut by the upper storey: the
    // stronger one alone, an unknown one before all.
    std::vector<std::size_t> order(s.surfaces.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
      const auto &p = s.surfaces[a].dq, &q = s.surfaces[b].dq;
      return p && q ? *p > *q : !p && q;
    });
    std::vector<Stretches> rests(s.surfaces.size());
    Stretches used;
    for (const std::size_t i : order) {
      const Stretches c = covered(s.surfaces[i], v, at);
      for (const auto& [a, b] : c) lo = std::min(lo, a), hi = std::max(hi, b);
      const Stretches mine = without(c, cut);
      rests[i] = without(mine, used);
      out.doubled += total(mine) - total(rests[i]);
      used.insert(used.end(), rests[i].begin(), rests[i].end());
    }
    for (std::size_t i = 0; i < s.surfaces.size(); ++i) {
      const Surface& f = s.surfaces[i];
      all.insert(all.end(), rests[i].begin(), rests[i].end());
      add(f.label, f.text, f.why, f.dq, total(rests[i]));
    }
    Stretches taken;
    for (const auto& a : s.areas)  // no floor there, whatever another part says
      if (a.open && at > v.s0(a.rect) && at < v.s1(a.rect)) taken.push_back({v.t0(a.rect), v.t1(a.rect)});
    for (const auto& a : s.areas) {
      if (!(at > v.s0(a.rect) && at < v.s1(a.rect)) || a.open) continue;
      Stretches c = without({{v.t0(a.rect), v.t1(a.rect)}}, taken);
      if (!s.surfaces.empty() && !a.stands) c = common(c, modelled(s, v, at));
      taken.insert(taken.end(), c.begin(), c.end());
      all.insert(all.end(), c.begin(), c.end());
      for (const auto& [p, q] : c) lo = std::min(lo, p), hi = std::max(hi, q);
      add(a.name, a.text, "", a.dq, total(c));
    }
    for (const auto& r : s.regions)
      if (r.multiplier > 0 && at > v.s0(r.rect) && at < v.s1(r.rect))
        add("火打構面", "存在床倍率 " + num(r.multiplier, 2) + "（表の(15)〜(19)。" + std::to_string(r.count) + " 本、取り付く横架材のせい " + num(r.depth, 0) + " mm）× 1.96 = " + num(r.dq, 2) + " kN/m",
            "", r.dq, v.t1(r.rect) - v.t0(r.rect));
    for (const auto& b : s.beams)
      if (b.runsAlong(v) && b.from(v) <= at && b.to(v) >= at) lo = std::min(lo, b.line(v)), hi = std::max(hi, b.line(v));
    all = united(all, kSliver);
    out.depth = total(all);
    out.pieces = static_cast<int>(all.size());
    if (hi > lo) out.t0 = lo, out.t1 = hi, out.overall = hi - lo;
    if (known) out.qa = sum;
    return out;
  }
  std::vector<double> corners(const Storey& s, const View& v) const {
    std::vector<double> at;
    const auto loops = [&](const RoofFitPlane& p) {
      for (const auto& f : p.faces)
        for (const auto& l : f)
          for (const auto& q : l) at.push_back(v.s(q.x, q.y));
    };
    for (const auto& f : s.surfaces) {
      loops(f.plan);
      if (f.within) loops(*f.within);
      if (f.slab) loops(*f.slab);
    }
    for (const auto& a : s.areas) at.push_back(v.s0(a.rect)), at.push_back(v.s1(a.rect));
    for (const auto& r : s.regions) at.push_back(v.s0(r.rect)), at.push_back(v.s1(r.rect));
    for (const auto& b : s.beams)
      if (b.runsAlong(v)) at.push_back(b.from(v)), at.push_back(b.to(v));
    std::sort(at.begin(), at.end());
    std::vector<double> out;
    for (double a : at)
      if (out.empty() || a > out.back() + 1) out.push_back(a);
    return out;
  }

  // ---- the forces of the lines ----
  struct Force {
    std::optional<double> k, w;
    std::string source;
    std::optional<double> ownK, ownW;  // of these, the person's
    std::string ownSource;
  };
  std::optional<double> placeOf(const json& line) const {
    if (const auto at = numberOf(line, "at_mm")) return at;
    const std::string name = textOf(line, "line");
    for (const auto& [n, w] : textOf(line, "direction") == "X" ? axes.y : axes.x)
      if (n == name) return w;
    return std::nullopt;
  }
  // `places`: every line of the plane. The calculation before this one may keep apart what is one line here (walls 10〜100 mm
  // off each other): their shares add up, each on its nearest line only; one of them unknown leaves the sum unknown.
  Force forceOf(const std::string& storey, const std::string& direction, double at, const std::vector<double>& places) const {
    Force f;
    double k = 0, w = 0;
    int all = 0, haveK = 0, haveW = 0;
    for (const auto& c : computed) {
      const double off = std::abs(c.atMm - at);
      if (c.storey != storey || c.direction != direction || off > kSameLine) continue;
      if (std::any_of(places.begin(), places.end(), [&](double p) { return std::abs(c.atMm - p) < off - 1e-9; })) continue;
      ++all;
      if (c.kKn) k += *c.kKn, ++haveK;
      if (c.wKn) w += *c.wKn, ++haveW;
      f.source = c.source;
    }
    if (all && haveK == all) f.k = k;
    if (all && haveW == all) f.w = w;
    for (const auto& l : listOf(in, "lines")) {
      if (textOf(l, "storey") != storey || textOf(l, "direction") != direction) continue;
      const auto p = placeOf(l);
      if (!p || std::abs(*p - at) > kSameLine) continue;
      if (const auto k = numberOf(l, "k_kn")) f.k = f.ownK = k;
      if (const auto w = numberOf(l, "w_kn")) f.w = f.ownW = w;
      f.ownSource = textOf(l, "source");
    }
    if (f.ownK && f.ownW) f.source = f.ownSource;
    else if (f.ownK) f.source = f.w ? "地震時：" + f.ownSource + "。暴風時：" + f.source : f.ownSource;
    else if (f.ownW) f.source = f.k ? "暴風時：" + f.ownSource + "。地震時：" + f.source : f.ownSource;
    return f;
  }
  struct Line {
    double at = 0;
    bool lower = false, upper = false;
    Force p, q;  // below, above
  };
  std::vector<Line> linesOf(std::size_t i, const View& v) {
    const std::string dir = v.x ? "X" : "Y";
    std::vector<Line> out;
    const auto put = [&](double at, bool upper) {
      for (auto& l : out)
        if (std::abs(l.at - at) <= kSameLine) {
          (upper ? l.upper : l.lower) = true;
          return;
        }
      Line l;
      l.at = at;
      (upper ? l.upper : l.lower) = true;
      out.push_back(l);
    };
    for (const bool upper : {false, true}) {
      if (upper && i + 1 >= storeys.size()) continue;
      const std::string& name = storeys[i + (upper ? 1 : 0)].name;
      for (const auto& w : walls)
        if (w.storey == name && w.direction == dir && w.counted) put(w.line, upper);
      for (const auto& c : computed)
        if (c.storey == name && c.direction == dir && (c.kKn || c.wKn)) put(c.atMm, upper);
      for (const auto& l : listOf(in, "lines"))
        if (textOf(l, "storey") == name && textOf(l, "direction") == dir) {
          if (const auto at = placeOf(l)) put(*at, upper);
          else note("耐力壁線の入力「" + name + " " + dir + " " + textOf(l, "line") + "」の通りが、今のモデルに無いので使っていません");
        }
    }
    std::sort(out.begin(), out.end(), [](const Line& a, const Line& b) { return a.at < b.at; });
    std::vector<double> places;
    for (const auto& l : out) places.push_back(l.at);
    for (const auto& c : computed)  // the line nearest to it takes it (forceOf), so that line is one of that storey
      for (const bool upper : {false, true}) {
        if (c.direction != dir || (!c.kKn && !c.wKn) || (upper && i + 1 >= storeys.size()) || c.storey != storeys[i + (upper ? 1 : 0)].name) continue;
        const auto best = std::min_element(out.begin(), out.end(), [&](const Line& p, const Line& q) { return std::abs(p.at - c.atMm) < std::abs(q.at - c.atMm); });
        if (best != out.end()) (upper ? best->upper : best->lower) = true;
      }
    for (auto& l : out) {
      if (l.lower) l.p = forceOf(storeys[i].name, dir, l.at, places);
      if (l.upper) l.q = forceOf(storeys[i + 1].name, dir, l.at, places);
    }
    return out;
  }

  // What the joints need of a direction already worked out.
  struct Solved {
    bool any = false;
    std::vector<double> at;                              // mm: the lines
    std::vector<double> depthMm;                         // per bay, the least
    std::map<std::string, std::optional<DiaphragmBeam>> cases;
  };

  Solved direction(std::size_t i, const View& v, json& out, std::map<std::string, int>& counts) {
    Storey& s = storeys[i];
    const std::string dir = v.x ? "X" : "Y", title = s.name + " の上 " + dir + "方向";
    Solved solved;
    std::vector<Line> lines = linesOf(i, v);
    out = {{"direction", dir}, {"status", "not_evaluated"}, {"lines", json::array()}, {"bays", json::array()}};
    json lack = json::array();
    if (s.surfaces.empty() && s.areas.empty() && s.regions.empty()) lack.push_back(title + "：床・屋根・火打のどれもモデルから読めません");
    if (std::count_if(lines.begin(), lines.end(), [](const Line& l) { return l.lower; }) < 2)
      lack.push_back(title + "：" + s.name + " の " + dir + "方向の耐力壁線が 2 本以上要ります（壁量計算の耐力壁か、耐力壁線の入力）");
    if (!lack.empty()) {
      for (const auto& l : lack) miss(l);
      out["missing"] = lack;
      return solved;
    }
    // A floor or a roof that goes on past the last line: a bay held at one end (片持ち).
    const std::vector<double> cs = corners(s, v);
    std::optional<double> first, last;
    for (std::size_t c = 0; c + 1 < cs.size(); ++c)
      if (cs[c + 1] - cs[c] > 2 * kEps && scan(s, v, (cs[c] + cs[c + 1]) / 2).depth > 1) {
        if (!first) first = cs[c];
        last = cs[c + 1];
      }
    if (first && *first < lines.front().at - kSliver) lines.insert(lines.begin(), Line{*first, false, false, {}, {}});
    if (last && *last > lines.back().at + kSliver) lines.push_back(Line{*last, false, false, {}, {}});

    const std::size_t n = lines.size() - 1;
    std::vector<double> floorArea(n, 0.0), windArea(n, 0.0);
    std::vector<Scan> weakest(n);
    // The band of wind this plane takes: half the storey below it to half the storey above it.
    std::vector<std::vector<std::array<double, 2>>> outlines;
    const bool wind = std::any_of(lines.begin(), lines.end(), [](const Line& l) { return l.p.w.has_value(); });
    if (wind) {
      const double lo = (s.fl + s.top) / 2;
      const double hi = s.hasFloorAbove ? (storeys[i + 1].fl + storeys[i + 1].top) / 2 : std::numeric_limits<double>::infinity();
      outlines = construction::windOutlines(d, v.x, lo, hi);
    }
    for (std::size_t b = 0; b < n; ++b) {
      const double from = lines[b].at, to = lines[b + 1].at;
      std::vector<double> stops{from};
      for (double c : cs)
        if (c > from + 1 && c < to - 1) stops.push_back(c);
      stops.push_back(to);
      bool have = false;
      double least = std::numeric_limits<double>::infinity();  // the least depth: not always where Qa is least (another make)
      const auto weaker = [&](const Scan& a, const Scan& than) {
        if (a.qa && than.qa) return *a.qa < *than.qa - 1e-9;
        if (a.qa.has_value() != than.qa.has_value()) return !a.qa.has_value();  // an unknown make is told before all
        return a.depth < than.depth - 1e-9;
      };
      // Lane structaudit2: strips narrow one by one but side by side (a round 吹抜け, its edge many short sides) are a place of the plane
      // when together they are wider than a beam: the weakest that kSliver of their width is no stronger than.
      std::vector<std::pair<double, Scan>> thin;
      const auto together = [&] {
        for (const bool byDepth : {false, true}) {
          std::stable_sort(thin.begin(), thin.end(), [&](const auto& p, const auto& q) { return byDepth ? p.second.depth < q.second.depth : weaker(p.second, q.second); });
          double width = 0;
          for (const auto& [w, x] : thin) {
            if ((width += w) < kSliver) continue;
            if (byDepth) least = std::min(least, x.depth);
            else if (!have || weaker(x, weakest[b])) weakest[b] = x, have = true;
            break;
          }
        }
        thin.clear();
      };
      for (std::size_t c = 0; c + 1 < stops.size(); ++c) {
        const double w = stops[c + 1] - stops[c];
        if (w < 4 * kEps) continue;
        const Scan p = scan(s, v, stops[c] + kEps), q = scan(s, v, stops[c + 1] - kEps);
        floorArea[b] += (p.overall + q.overall) / 2 * w / 1e6;
        if (w < std::min(kSliver, (to - from) / 2)) {  // over a beam or a wall
          thin.push_back({w, weaker(p, q) ? p : q});
          continue;
        }
        together();
        for (const Scan& x : {p, q}) {
          least = std::min(least, x.depth);
          if (!have || weaker(x, weakest[b])) weakest[b] = x, have = true;
        }
      }
      together();
      if (!have) weakest[b] = scan(s, v, (from + to) / 2);
      for (const auto& o : outlines) windArea[b] += stripArea(o, from, to) / 1e6;
      solved.depthMm.push_back(std::min(least, weakest[b].depth));
    }
    for (const auto& l : lines) solved.at.push_back(l.at);

    // The two cases.
    std::vector<std::string> open;
    for (const std::string key : {"k", "w"}) {
      const std::string word = key == "k" ? "地震時" : "暴風時";
      std::vector<DiaphragmLine> beam;
      std::vector<std::string> absent;
      double below = 0, above = 0;
      for (const auto& l : lines) {
        const auto pick = [&](const Force& f) { return key == "k" ? f.k : f.w; };
        if (l.lower && !pick(l.p)) absent.push_back(s.name + " " + axes.at(v, l.at));
        if (l.upper && !pick(l.q)) absent.push_back(storeys[i + 1].name + " " + axes.at(v, l.at));
        beam.push_back({l.at / 1000, l.lower ? pick(l.p).value_or(0) : 0.0, l.upper ? pick(l.q).value_or(0) : 0.0});
        below += beam.back().lowerKn;
        above += beam.back().upperKn;
      }
      if (!absent.empty()) {
        std::string list;
        for (const auto& w : absent) list += (list.empty() ? "" : "、") + w;
        open.push_back(title + "（" + word + "）：耐力壁線の負担せん断力 kN（" + list + "）");
        continue;
      }
      if (below < 1e-6) {  // no earthquake and no wind leaves a storey without any force: not 「以内」
        open.push_back(title + "（" + word + "）：下の階の負担の合計が 0 kN です。入れた値を確かめます");
        continue;
      }
      if (below < above - 1e-6) {
        open.push_back(title + "（" + word + "）：下の階の負担の合計 " + num(below, 2) + " kN が、上の階の合計 " + num(above, 2) + " kN より小さい。入れた値を確かめます");
        continue;
      }
      solved.cases[key] = diaphragmBeam(beam, key == "k" ? floorArea : windArea);
      solved.any = true;
    }
    for (const auto& t : open) lack.push_back(t), miss(t);

    for (const auto& l : lines) {
      const auto side = [&](bool is, const Force& f) { return is ? json{{"k_kn", opt(f.k)}, {"w_kn", opt(f.w)}, {"source", f.source},
                                                                                  {"given", {{"k_kn", opt(f.ownK)}, {"w_kn", opt(f.ownW)}, {"source", f.ownSource}}}} : json(nullptr); };
      out["lines"].push_back({{"name", axes.at(v, l.at)}, {"at_mm", l.at}, {"lower", side(l.lower, l.p)}, {"upper", side(l.upper, l.q)}, {"free_end", !l.lower && !l.upper}});
      // A wall that no floor or roof touches along its line: the plane cannot hand its force over there.
      for (const auto& w : walls) {
        const bool below = w.storey == s.name, above = i + 1 < storeys.size() && w.storey == storeys[i + 1].name;
        if (w.direction != dir || !w.counted || (!below && !above) || std::abs(w.line - l.at) > kSameLine) continue;
        double touched = 0;
        for (const double side : {-kSliver, kSliver}) {
          Stretches c;
          for (const auto& f : s.surfaces) {
            const Stretches g = covered(f, v, w.line + side);
            c.insert(c.end(), g.begin(), g.end());
          }
          Stretches holes;
          for (const auto& a : s.areas)
            if ((a.open || a.stands || s.surfaces.empty()) && w.line + side > v.s0(a.rect) && w.line + side < v.s1(a.rect)) (a.open ? holes : c).push_back({v.t0(a.rect), v.t1(a.rect)});
          touched = std::max(touched, total(common(without(united(c), holes), {{w.a, w.b}})));
        }
        if (touched < 0.01 * (w.b - w.a))
          note(w.storey + " " + axes.at(v, l.at) + " 通りの耐力壁「" + w.id + "」は、" + s.plane + " に接していません（吹抜けに面している）。力は通りの横架材だけで伝わる事になり、この表の計算は確かめていません");
      }
    }
    int number = 0;
    bool over = false, unknown = false;
    for (std::size_t b = 0; b < n; ++b) {
      const Scan& w = weakest[b];
      const std::string name = axes.at(v, lines[b].at) + "〜" + axes.at(v, lines[b + 1].at);
      json parts = json::array();
      std::string formula;
      for (const auto& p : w.parts) {
        parts.push_back({{"what", p.what}, {"dq_kn_m", opt(p.dq)}, {"depth_m", p.depthMm / 1000}, {"qa_kn", p.dq ? json(*p.dq * p.depthMm / 1000) : json(nullptr)}, {"text", p.dq ? p.text : "未入力：" + p.why}});
        if (!p.dq) {
          const std::string t = p.why + "（または、その耐力 kN/m と出典）";
          miss(t);
          if (std::find(lack.begin(), lack.end(), t) == lack.end()) lack.push_back(t);
        }
        formula += (formula.empty() ? "" : " ＋ ") + (p.dq ? num(*p.dq, 2) : std::string("？")) + "×" + num(p.depthMm / 1000, 3);
      }
      json cases = json::object();
      double worst = 0;
      bool all = w.qa.has_value();
      for (const std::string key : {"k", "w"}) {
        if (!solved.cases.count(key)) {
          cases[key] = nullptr;
          all = false;
          continue;
        }
        const DiaphragmBay& y = solved.cases.at(key)->bays[b];
        json c = {{"load_kn", y.loadKn}, {"q0_kn", y.q0}, {"q1_kn", y.q1}, {"raw_m0_knm", y.rawM0}, {"raw_m1_knm", y.rawM1}, {"m0_knm", y.m0}, {"m1_knm", y.m1},
                  {"ratio0", nullptr}, {"ratio1", nullptr}, {"status", "not_evaluated"}};
        if (w.qa) {
          const double big = std::max(std::abs(y.q0), std::abs(y.q1));
          if (*w.qa > 1e-9) {
            c["ratio0"] = std::abs(y.q0) / *w.qa;
            c["ratio1"] = std::abs(y.q1) / *w.qa;
            worst = std::max(worst, big / *w.qa);
          }
          const bool within = big <= *w.qa * (1 + 1e-9) + 1e-9;
          c["status"] = within ? "within" : "over";
          if (!within) over = true;
        }
        cases[key] = c;
      }
      bool bayOver = false;
      for (const auto& [k, c] : cases.items()) bayOver = bayOver || (c.is_object() && c.at("status") == "over");
      const std::string status = bayOver ? "over" : all ? "within" : "not_evaluated";
      ++counts[status];
      if (!all) unknown = true;
      const double gap = std::max(0.0, w.overall - w.depth);
      std::string about;
      if (gap > kSliver) about = "この位置は、全体の奥行 " + num(w.overall / 1000, 3) + " m のうち " + num(gap / 1000, 3) + " m に床・屋根がありません（吹抜け・階段・欠けた所。0 と数える）";
      if (w.doubled > kSliver) about += (about.empty() ? "" : "。") + std::string("床・屋根が平面で ") + num(w.doubled / 1000, 3) + " m 重なっています（強い方だけを数える）";
      if (w.pieces > 1) about += (about.empty() ? "" : "。") + std::string("床がここで ") + std::to_string(w.pieces) + " つに分かれています（計算は耐力を足した値。力が一方に寄る分は見ていません）";
      out["bays"].push_back({{"no", ++number}, {"name", name}, {"from_mm", lines[b].at}, {"to_mm", lines[b + 1].at}, {"width_m", (lines[b + 1].at - lines[b].at) / 1000},
                             {"cantilever", (!lines[b].lower && !lines[b].upper) || (!lines[b + 1].lower && !lines[b + 1].upper)},
                             {"floor_area_m2", floorArea[b]}, {"wind_area_m2", wind ? json(windArea[b]) : json(nullptr)}, {"weakest_mm", w.at}, {"overall_m", w.overall / 1000},
                             {"depth_m", w.depth / 1000}, {"gap_m", gap / 1000}, {"pieces", w.pieces}, {"parts", parts}, {"qa_kn", opt(w.qa)}, {"cases", cases},
                             {"status", status}, {"ratio", all || bayOver ? (w.qa && *w.qa > 1e-9 ? json(worst) : json(nullptr)) : json(nullptr)},
                             {"text", "Qa = Σ(ΔQa × 奥行) = " + (formula.empty() ? "0（床・屋根・火打が無い）" : formula) + (w.qa ? " = " + num(*w.qa, 2) + " kN" : "（未評価）") + "。" + about}});
    }
    out["status"] = over ? "over" : unknown ? "not_evaluated" : "within";
    out["missing"] = lack;
    for (const std::string key : {"k", "w"})
      out["sum_" + key] = solved.cases.count(key) ? json{{"load_kn", solved.cases.at(key)->loadKn}, {"torsion_knm", solved.cases.at(key)->torsionKnm}} : json(nullptr);
    return solved;
  }
  // ---- the joints ----
  struct Allowable {
    std::optional<double> ta, qa, q;
    double n = 1;
    std::string text, why;
  };
  Allowable allowable(const std::string& key, const std::string& kind) const {
    Allowable out;
    const json all = member(in, "joints");
    json c = member(all, key.c_str());
    std::string from = "この接合部";
    if (c.empty()) c = member(all, kind.c_str()), from = kind == "splice" ? "継手の全部" : "仕口の全部";
    if (c.empty()) {
      out.why = kind == "splice" ? "継手の短期許容引張耐力 Ta と出典" : "仕口の短期許容引張耐力 Ta と出典";
      return out;
    }
    out.qa = numberOf(c, "qa_kn");
    out.q = numberOf(c, "q_kn");
    out.n = numberOf(c, "n").value_or(1);
    if (const auto ta = numberOf(c, "ta_kn")) {
      out.ta = ta;
      out.text = "Ta = " + num(*ta, 2) + " kN（" + from + "に入れた値。出典：" + textOf(c, "source") + "）";
    } else if (const DiaphragmJointRow* r = jointRowOf(textOf(c, "row"))) {
      const json unit = member(in, "joint_unit_kn");
      if (const auto kn = numberOf(unit, "value")) {
        out.ta = r->multiplier * *kn;
        out.text = "Ta = 存在接合部倍率 " + num(r->multiplier, 1) + "（表の" + r->id + "）× " + num(*kn, 2) + " kN（入力の値。出典：" + textOf(unit, "source") + "）= " + num(*out.ta, 2) + " kN";
      } else {
        out.why = "接合部倍率 1 あたりの引張耐力 kN と出典（告示の表は倍率だけで、kN は書いていない）";
      }
    }
    return out;
  }
  // T against Ta (with the shear when given), and its status.
  json judged(double t, const Allowable& a) {
    json j = {{"t_kn", t}, {"ta_kn", opt(a.ta)}, {"ratio", nullptr}, {"status", "not_evaluated"}, {"ta_text", a.ta ? a.text : "未入力：" + a.why}};
    if (!a.ta) {
      if (t < 5e-4) return j["status"] = "within", j["ratio"] = 0.0, j["ta_text"] = "引張力が 0 なので、耐力が未入力でも比べられる", j;
      miss("横架材の接合部：" + a.why);
      return j;
    }
    double ratio = *a.ta > 1e-9 ? t / *a.ta : t < 5e-4 ? 0.0 : std::numeric_limits<double>::infinity();
    std::string text = "T/Ta";
    if (a.qa && a.q) {
      ratio = std::pow(*a.q / *a.qa, a.n) + std::pow(ratio, a.n);
      text = "(Q/Qa)^" + num(a.n, 0) + " + (T/Ta)^" + num(a.n, 0) + "（Q = " + num(*a.q, 2) + "、Qa = " + num(*a.qa, 2) + " kN、入力の値）";
    }
    j["ratio"] = std::isfinite(ratio) ? json(ratio) : json(nullptr);
    j["ratio_text"] = text;
    j["status"] = ratio <= 1 + 1e-9 ? "within" : "over";
    return j;
  }

  json edgeJoints(std::size_t i, const View& v, const Solved& solved, std::map<std::string, int>& counts) {
    json out = json::array();
    const Storey& s = storeys[i];
    if (solved.at.size() < 2) return out;
    const auto edge = [&](double at, double t) {  // on the plane's edge just beside `at`
      for (const double side : {-200.0, 0.0, 200.0}) {
        const Scan c = scan(s, v, at + side);
        if (c.overall > 1 && (std::abs(c.t0 - t) < 200 || std::abs(c.t1 - t) < 200)) return true;
      }
      return false;
    };
    const auto put = [&](const std::string& key, const std::string& kind, const Beam& beam, double at, const std::string& what) {
      const double t = beam.line(v);
      if (!edge(at, t)) return;
      const double inside = std::clamp(at, solved.at.front(), solved.at.back());
      std::size_t bay = 0;
      while (bay + 2 < solved.at.size() && inside > solved.at[bay + 1] + 1e-6) ++bay;
      // On a line, the shallower of the two bays that meet there.
      double depth = solved.depthMm[bay];
      if (bay + 2 < solved.at.size() && std::abs(inside - solved.at[bay + 1]) < 1) depth = std::min(depth, solved.depthMm[bay + 1]);
      json j = {{"key", key}, {"kind", kind}, {"what", what}, {"beam", beam.object->id}, {"beam_name", beam.object->name}, {"beam_word", beamWord(beam.role)}, {"storey", s.name}, {"direction", v.x ? "X" : "Y"},
                {"at", {v.x ? t : at, v.x ? at : t}}, {"place", axes.at(v, at) + "・" + axes.at(View{!v.x}, t)}, {"depth_m", depth / 1000}, {"m_k_knm", nullptr}, {"m_w_knm", nullptr}};
      std::optional<double> worst;
      std::string text;
      for (const auto& [name, beamCase] : solved.cases) {
        const double m = beamCase->momentAt(inside / 1000);
        j["m_" + name + "_knm"] = m;
        const double pull = std::abs(m) < 5e-4 ? 0.0 : depth > 1 ? std::abs(m) / (depth / 1000) : std::numeric_limits<double>::infinity();
        text += (text.empty() ? "" : "、") + std::string(name == "k" ? "地震時" : "暴風時") + " |M|/h = " + num(std::abs(m), 2) + "/" + num(depth / 1000, 3) + " = " + (std::isfinite(pull) ? num(pull, 2) : "―") + " kN";
        worst = std::max(worst.value_or(0), pull);
      }
      if (!worst || !std::isfinite(*worst)) {
        j.update({{"t_kn", nullptr}, {"ta_kn", nullptr}, {"ratio", nullptr}, {"status", "not_evaluated"}, {"ta_text", ""}});
        text = worst ? "継手の位置に床・屋根が無く、奥行が 0 です" : "耐力壁線の負担せん断力が未入力";
      } else {
        j.update(judged(*worst, allowable(key, kind)));
        if (solved.cases.size() < 2 && j.at("status") == "within") {
          j["status"] = "not_evaluated";
          text += solved.cases.count("k") ? "（暴風時は未評価）" : "（地震時は未評価）";
        }
      }
      j["text"] = text;
      ++counts[j.at("status").get<std::string>()];
      out.push_back(j);
    };
    for (const auto& o : d.objects()) {
      if (attr(o, "kind") != "joint") continue;
      const Object* on = construction::jointMember(d, o);
      for (const auto& b : s.beams) {
        if (b.object != on || !b.runsAlong(v)) continue;
        const Bnd_Box box = construction::lineBounds(d, o);
        if (box.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        box.Get(x0, y0, z0, x1, y1, z1);
        const std::string key = attr(o, "frame_key").empty() ? "id:" + o.id : attr(o, "frame_key");
        put(key + "@" + (v.x ? "X" : "Y"), "splice", b, v.s((x0 + x1) / 2, (y0 + y1) / 2), "継手");
      }
    }
    for (const auto& b : s.beams) {
      if (!b.runsAlong(v)) continue;
      const std::string key = construction::memberJointKey(*b.object);
      put(key + "/start@" + (v.x ? "X" : "Y"), "end", b, b.from(v), "仕口（端）");
      put(key + "/end@" + (v.x ? "X" : "Y"), "end", b, b.to(v), "仕口（端）");
    }
    std::stable_sort(out.begin(), out.end(), [](const json& a, const json& b) { return a.at("at") < b.at("at"); });
    return out;
  }

  // Lane windbeam1 (docs/lanes/structurecalc.md): the axial force of the 横架材 along the plane's edge, |M| / h as at the joints, the largest over
  // each beam's length (every 100 mm where it lies on the edge).
  json edgeChords(std::size_t i, const View& v, const Solved& solved) const {
    json out = json::array();
    const Storey& s = storeys[i];
    if (solved.at.size() < 2 || !solved.any) return out;
    for (const auto& b : s.beams) {
      if (!b.runsAlong(v)) continue;
      const double t = b.line(v), from = std::max(b.from(v), solved.at.front()), to = std::min(b.to(v), solved.at.back());
      if (to - from < 1) continue;
      std::map<std::string, double> most, where, depthThere;
      bool on = false, none = false;
      const int steps = std::max(1, static_cast<int>(std::ceil((to - from) / 100)));
      for (int k = 0; k <= steps; ++k) {
        const double at = from + (to - from) * k / steps, look = std::clamp(at, from + std::min(20.0, (to - from) / 4), to - std::min(20.0, (to - from) / 4));
        const Scan c = scan(s, v, look);
        if (c.overall <= 1 || (std::abs(c.t0 - t) >= 200 && std::abs(c.t1 - t) >= 200)) continue;
        on = true;
        std::size_t bay = 0;
        while (bay + 2 < solved.at.size() && at > solved.at[bay + 1] + 1e-6) ++bay;
        double depth = solved.depthMm[bay];
        if (bay + 2 < solved.at.size() && std::abs(at - solved.at[bay + 1]) < 1) depth = std::min(depth, solved.depthMm[bay + 1]);
        for (const auto& [name, beamCase] : solved.cases) {
          const double m = std::abs(beamCase->momentAt(at / 1000));
          if (m < 5e-4) {
            most.emplace(name, 0), where.emplace(name, at), depthThere.emplace(name, depth);
            continue;
          }
          if (depth <= 1) none = true;
          else if (const double pull = m / (depth / 1000); !most.count(name) || pull > most[name]) most[name] = pull, where[name] = at, depthThere[name] = depth;
        }
      }
      if (!on) continue;
      json j = {{"beam", b.object->id}, {"storey", s.name}, {"storey_no", i + 1}, {"direction", v.x ? "X" : "Y"}, {"t_k_kn", nullptr}, {"t_w_kn", nullptr}, {"text", none ? "床・屋根の奥行が 0 の所があります" : ""}};
      if (!none)
        for (const auto& [name, pull] : most) {
          j["t_" + name + "_kn"] = pull;
          j["text"] = j["text"].get<std::string>() + (j["text"].get<std::string>().empty() ? "" : "、") + (name == "k" ? "地震時" : "暴風時") + " N＝|M|/h＝" + num(pull * depthThere[name] / 1000, 2) + "/" +
                      num(depthThere[name] / 1000, 3) + "＝" + num(pull, 2) + " kN（" + axes.at(v, where[name]) + "）";
        }
      out.push_back(std::move(j));
    }
    return out;
  }

  // The beam's end over a brace that pushes it up and away: the brace's metal on the post only.
  json braceTops(std::map<std::string, int>& counts) {
    json out = json::array();
    const std::string plate = textOf(in, "brace_plate");
    if (plate == "both") return out;
    const json friction = member(in, "friction"), given = member(in, "wall_pa");
    const std::vector<construction::FrameBrace> all = construction::frameBraces(d);
    for (const auto& f : all) {
      if (!f.evaluable) continue;
      const int at = storeyAt(f.low.at.Z() + 300);
      if (at < 0) continue;
      const View v{f.alongX};
      const double s = v.s(f.high.at.X(), f.high.at.Y()), t = v.t(f.high.at.X(), f.high.at.Y()), foot = v.t(f.low.at.X(), f.low.at.Y());
      const Beam* beam = nullptr;
      bool start = false;
      for (const auto& b : storeys[static_cast<std::size_t>(at)].beams) {
        if (b.alongX() != f.alongX || std::abs(v.s(b.a.X(), b.a.Y()) - s) > kSameLine || std::abs(b.a.Z() - f.high.at.Z()) > 600) continue;
        const double p = std::min(v.t(b.a.X(), b.a.Y()), v.t(b.b.X(), b.b.Y())), q = std::max(v.t(b.a.X(), b.a.Y()), v.t(b.b.X(), b.b.Y()));
        // The end over the brace's head, the beam going on over the brace.
        if (foot > t && std::abs(p - t) < 200 && q > t + 200) beam = &b, start = true;
        if (foot < t && std::abs(q - t) < 200 && p < t - 200) beam = &b, start = false;
      }
      if (!beam) continue;
      const WallOn* wall = nullptr;
      for (const auto& w : walls)
        if (w.storey == storeys[static_cast<std::size_t>(at)].name && w.direction == (f.alongX ? "X" : "Y") && std::abs(w.line - s) <= kSameLine &&
            std::min(w.b, std::max(t, foot)) - std::max(w.a, std::min(t, foot)) > 0.5 * std::abs(t - foot))
          wall = &w;
      const double height = f.zMax - f.zMin, width = std::abs(t - foot);
      const std::string key = construction::memberJointKey(*beam->object) + (start ? "/start" : "/end") + "@brace";
      json j = {{"key", key}, {"kind", "end"}, {"brace", f.id}, {"brace_name", f.name}, {"beam", beam->object->id}, {"beam_name", beam->object->name}, {"beam_word", beamWord(beam->role)}, {"storey", storeys[static_cast<std::size_t>(at)].name},
                {"direction", f.alongX ? "X" : "Y"}, {"wall", wall ? json(wall->id) : json(nullptr)}, {"at", {f.high.at.X(), f.high.at.Y()}},
                {"place", axes.at(v, s) + "・" + axes.at(View{!v.x}, t)}, {"height_mm", height}, {"width_mm", width}};
      std::optional<double> pa;
      std::string text;
      if (wall) {
        const json own = member(given, wall->id.c_str());
        const auto ratio = wall->braceRatio.value_or(0) > 0 ? wall->braceRatio : wall->ratio;
        if (const auto kn = numberOf(own, "kn")) pa = kn, text = "Pa = " + num(*kn, 2) + " kN（入力の値。出典：" + textOf(own, "source") + "）";
        else if (ratio && *ratio > 0) {
          // The brace pushes the beam when it is pressed, and pressed it is stronger than its 壁倍率 (the ± of 審査マニュアル
          // 表3-14, as JointCheck.cpp's kSwing). たすき掛け: one pressed and one pulled, the 壁倍率 is already both.
          const bool cross = std::any_of(all.begin(), all.end(), [&](const construction::FrameBrace& g) {
            const auto over = [](const gp_Pnt& p, const gp_Pnt& q) { return std::hypot(p.X() - q.X(), p.Y() - q.Y()) < kSameLine; };
            return g.evaluable && g.id != f.id && over(g.high.at, f.low.at) && over(g.low.at, f.high.at) && std::abs(g.zMin - f.zMin) < 600;
          });
          double more = 0;
          gp_Pnt a, b;
          if (const Object* o = d.find(f.id); o && !cross)
            if (const auto m = memberOf(d, *o, a, b)) {
              const double thin = std::min(m->section.width, m->section.depth);
              more = thin >= 89.5 ? 2.0 : thin >= 29.5 ? 0.5 : 0.0;
            }
          pa = (*ratio + more) * kUnit * (wall->b - wall->a) / 1000;
          text = "Pa = " + (more > 0 ? "（壁倍率 " + num(*ratio, 2) + " ＋ 圧縮の時の補正 " + num(more, 1) + "）" : "壁倍率 " + num(*ratio, 2)) + " × 1.96 × " + num((wall->b - wall->a) / 1000, 3) + " m = " + num(*pa, 2) + " kN";
        }
      }
      std::string why;
      if (!wall) why = "この筋かいの耐力壁が壁量計算に無い";
      else if (!pa) why = "耐力壁「" + wall->id + "」の許容せん断耐力が出ない";
      else if (plate.empty()) why = "筋かい上端の金物が、柱だけに留まるか、柱と横架材の両方に留まるか（brace_plate）";
      if (!why.empty()) miss("筋かい上端：" + why);
      double factor = 1;
      if (const auto mu = numberOf(friction, "value"); mu && friction.value("reverse_shear", false)) {
        factor = braceFrictionFactor(height, width, *mu);
        text += std::string(text.empty() ? "" : "、") + "Cμ = 1 − (H/W)μ = 1 − (" + num(height, 0) + "/" + num(width, 0) + ")×" + num(*mu, 2) + " → " + num(factor, 3) + "（μ は入力の値。出典：" + textOf(friction, "source") + "）";
      } else {
        text += std::string(text.empty() ? "" : "、") + "Cμ = 1（摩擦の低減なし：摩擦係数の出典か、上向きの力に耐える接合の確かめが未入力。大きい側）";
      }
      j["pa_kn"] = opt(pa);
      j["c_mu"] = factor;
      if (why.empty()) j.update(judged(*pa * factor, allowable(key, "end")));
      else j.update({{"t_kn", pa ? json(*pa * factor) : json(nullptr)}, {"ta_kn", nullptr}, {"ratio", nullptr}, {"status", "not_evaluated"}, {"ta_text", ""}}), text = "未評価：" + why + (text.empty() ? "" : "。" + text);
      j["text"] = text;
      ++counts[j.at("status").get<std::string>()];
      out.push_back(j);
    }
    return out;
  }

  // An input for a storey or a part the model has not (a renamed level, a roof taken away): told, not left in silence.
  void unusedInputs() {
    const auto known = [&](const std::string& name) { return std::any_of(storeys.begin(), storeys.end(), [&](const Storey& s) { return s.name == name; }); };
    for (const char* list : {"lines", "brace_regions"})
      for (const auto& l : listOf(in, list))
        if (!known(textOf(l, "storey"))) note("入力の階「" + textOf(l, "storey") + "」が今のモデルに無いので、その" + (std::string(list) == "lines" ? "耐力壁線の力" : "火打の範囲") + "は使っていません");
    const json given = member(in, "surfaces");  // kept: items() only looks at it
    for (const auto& [key, v] : given.items()) {
      bool found = false;
      for (const auto& s : storeys)
        for (const auto& f : s.surfaces) found = found || f.key == key;
      if (!found) note("仕様の入力「" + key + "」に当たる床・屋根が今のモデルに無いので使っていません");
    }
  }

  json report() {
    readStoreys();
    if (!storeys.empty()) {
      readSurfaces();
      readMembers();
      readWalls();
      unusedInputs();
    }
    std::map<std::string, int> bays, joints, tops;
    json rows = json::array(), jointRows = json::array(), chordRows = json::array();
    for (std::size_t i = 0; i < storeys.size(); ++i) {
      const Storey& s = storeys[i];
      json surfaces = json::array(), regions = json::array(), directions = json::array(), areas = json::array();
      for (const auto& f : s.surfaces)
        surfaces.push_back({{"key", f.key}, {"label", f.label}, {"kind", f.kind}, {"make", f.make}, {"area_m2", f.plan.planArea() / 1e6}, {"row", f.row}, {"source", f.source},
                            {"dq_kn_m", opt(f.dq)}, {"text", f.dq ? f.text : "未入力：" + f.why}});
      for (const auto& r : s.regions) {
        const double area = (r.rect.x1 - r.rect.x0) * (r.rect.y1 - r.rect.y0) / 1e6;
        regions.push_back({{"rect", {r.rect.x0, r.rect.y0, r.rect.x1, r.rect.y1}}, {"given", r.given}, {"area_m2", area}, {"count", r.count},
                           {"per_brace_m2", r.count ? json(area / r.count) : json(nullptr)}, {"beam_depth_mm", r.depth}, {"multiplier", r.multiplier}, {"dq_kn_m", r.dq}, {"why", r.why}});
      }
      for (const auto& a : s.areas)
        areas.push_back({{"rect", {a.rect.x0, a.rect.y0, a.rect.x1, a.rect.y1}}, {"void", a.open}, {"name", a.name}, {"dq_kn_m", opt(a.dq)}, {"text", a.open ? "0 と数える" : a.text}});
      for (const bool x : {true, false}) {
        json one;
        const Solved solved = direction(i, View{x}, one, bays);
        directions.push_back(one);
        for (auto& j : edgeJoints(i, View{x}, solved, joints)) jointRows.push_back(j);
        for (auto& j : edgeChords(i, View{x}, solved)) chordRows.push_back(j);
      }
      rows.push_back({{"name", s.name}, {"plane", s.plane}, {"elevation_mm", s.top}, {"surfaces", surfaces}, {"areas", areas}, {"brace_count", s.braces}, {"brace_regions", regions}, {"directions", directions}});
    }
    const json topRows = storeys.empty() ? json::array() : braceTops(tops);
    const auto count = [](std::map<std::string, int>& c) { return json{{"within", c["within"]}, {"over", c["over"]}, {"not_evaluated", c["not_evaluated"]}}; };
    const int over = bays["over"] + joints["over"] + tops["over"], open = bays["not_evaluated"] + joints["not_evaluated"] + tops["not_evaluated"];
    json table = json::array(), jointTable = json::array();
    for (const auto& r : diaphragmRows())
      table.push_back({{"id", r.id}, {"group", r.group}, {"item", r.item}, {"name", r.name}, {"multiplier", r.multiplier}, {"low_slope", r.group == "roof" ? json(r.lowSlope) : json(nullptr)}});
    for (const auto& r : diaphragmJointRows()) jointTable.push_back({{"id", r.id}, {"name", r.name}, {"multiplier", r.multiplier}});
    // A place that could not be worked out at all has no bay to count: `missing` keeps the whole from reading 「以内」.
    const bool all = !storeys.empty() && open == 0 && missing.empty();
    return {{"status", over ? "over" : all ? "within" : "not_evaluated"},
            {"storeys", rows},
            {"joints", jointRows},
            {"chords", chordRows},
            {"brace_tops", topRows},
            {"counts", {{"bays", count(bays)}, {"joints", count(joints)}, {"brace_tops", count(tops)}}},
            {"missing", missing},
            {"notes", notes},
            {"inputs", in},
            {"rows", table},
            {"joint_rows", jointTable},
            {"how", kWhere},
            {"reading",
             "床・屋根を 1 本の梁と見て、下の階の耐力壁線を支え、上の階の耐力壁線を集中の荷重、ΣP下 − ΣP上 を区間に分けた荷重（地震時は床の外形の面積＝吹抜けも数える、暴風時はその区間が受ける見付面積の割合）と置いた。"
             "区間の許容せん断耐力は、区間の中でいちばん弱い位置の値（150 mm より狭い帯は梁・壁の厚さと見て除く）。吹抜け・階段は 0。屋根は軒の出を除き、載る線の内側だけ。火打構面は、火打が付く横架材で囲まれた長方形。"
             "接合部の引張力は、両端が 0 になるようにねじりの分を直した曲げモーメントを、その区間のいちばん小さい奥行で割った値で、地震時と暴風時の大きい方。力の向き（＋−）で変わる分は、入れる負担せん断力の方で大きい側を入れる"},
            {"not_included", "数えていない物：床・屋根のたわみと、柔らかい床による壁線ごとの変形の違い、吹抜けの角に寄る力の細かい分布、斜めの壁線、床から突き出た部分を壁に見立てる検討（最外周が耐力壁線の時は上の曲げの式に入る）"},
            {"basis",
             "建築基準法施行令 第46条第3項ただし書・第47条第1項・第82条（e-Gov 法令検索、令和8年11月24日施行の版、2026-12-24 に確認）、存在床倍率・存在接合部倍率は 評価方法基準（平成13年国土交通省告示第1347号、改正 令和6年国土交通省告示第1000号まで）"
             "第5の1の1-1(3)ホ③・④の表（https://www.mlit.go.jp/jutakukentiku/house/content/001753323.pdf 、2026-12-24 に確認）。1 倍 ＝ 1.96 kN/m は同 1-1(3)リ①b（耐力壁の 1 m 当たりのせん断耐力を 1.96 で割って倍率とする）と同じ換算を、床にも使った（読み）。"
             "この表は住宅性能表示の基準で、建築基準法の許容耐力として定めた物ではない"},
            {"way", std::string("床・屋根を耐力壁の通りで支えた単純梁と見る事と、縁の横架材の引張力 ＝ 曲げモーメント ÷ 奥行：法令の本文に無い見方で、公の計算例 6.4・6.6 と同じ形。") + kSchoolCalc1},
            {"notice", "参考値です（構造計算書ではありません）。「以内」は比べた比が 1 以下というだけで、適合の判定ではありません"}};
  }
};

// ---- the setting ----
struct Refused {
  std::string message;
};
void onlyKeys(const json& o, const std::set<std::string>& keys, const std::string& what) {
  if (!o.is_object()) throw Refused{what + " は object で入れます"};
  for (const auto& [k, v] : o.items())
    if (!keys.count(k)) throw Refused{what + " に「" + k + "」はありません"};
}
double amount(const json& o, const char* key, const std::string& what, double low, double high) {
  if (!o.contains(key) || !o.at(key).is_number()) throw Refused{what + " の " + key + " は数で入れます"};
  const double v = o.at(key).get<double>();
  if (!std::isfinite(v) || v < low || v > high) throw Refused{what + " の " + key + " は " + num(low, 0) + "〜" + num(high, 0) + " で入れます"};
  return v;
}
std::string line(const json& o, const char* key, const std::string& what, bool required) {
  if (o.contains(key) && !o.at(key).is_string()) throw Refused{what + " の " + key + " は文字で入れます"};
  std::string s = textOf(o, key);
  s.erase(0, std::min(s.find_first_not_of(" \t"), s.size()));
  if (s.empty() && required) throw Refused{what + (std::string(key) == "source" ? " には出典（source）が要ります" : std::string(" に ") + key + " が要ります")};
  if (s.size() > 900 || s.find('\n') != std::string::npos) throw Refused{what + " の " + key + " は 1 行、300 字までです"};
  return s;
}
void checkMake(const json& c, const std::string& kind, const std::string& what) {
  const bool row = c.contains("row"), value = c.contains("kn_m");
  if (row == value) throw Refused{what + " は、表の行（row）か、耐力（kn_m と source）のどちらか一方です"};
  if (value) {
    amount(c, "kn_m", what, 0, 100);
    line(c, "source", what, true);
  } else {
    const DiaphragmRow* r = c.at("row").is_string() ? rowOf(c.at("row").get<std::string>()) : nullptr;
    if (!r || r->group != kind) throw Refused{what + " の row は、" + (kind == "roof" ? "屋根" : "床") + "の行の id です（floor_diaphragm の rows）"};
  }
}
std::string sameLine(const json& l) { return textOf(l, "storey") + "|" + textOf(l, "direction") + "|" + (l.contains("at_mm") ? num(l.at("at_mm").get<double>(), 0) : textOf(l, "line")); }

json merged(json now, const json& change) {
  onlyKeys(change, {"lines", "surfaces", "areas", "braces", "brace_regions", "joints", "joint_unit_kn", "brace_plate", "friction", "wall_pa"}, "水平構面の入力");
  for (const auto& [key, v] : change.items()) {
    if (v.is_null()) {
      now.erase(key);
    } else if (key == "lines") {
      if (!v.is_array()) throw Refused{"lines は配列で入れます"};
      json all = listOf(now, "lines");
      for (const auto& l : v) {
        const std::string what = "耐力壁線";
        onlyKeys(l, {"storey", "direction", "line", "at_mm", "k_kn", "w_kn", "source", "remove"}, what);
        line(l, "storey", what, true);
        if (textOf(l, "direction") != "X" && textOf(l, "direction") != "Y") throw Refused{what + " の direction は X か Y です（力の向き）"};
        if (l.contains("at_mm") == l.contains("line")) throw Refused{what + " の場所は、通り芯の名前（line）か位置（at_mm）のどちらか一方です"};
        if (l.contains("at_mm")) amount(l, "at_mm", what, -1e7, 1e7);
        else line(l, "line", what, true);
        const bool remove = l.contains("remove") && l.at("remove").is_boolean() && l.at("remove").get<bool>();
        if (!remove) {
          if (!l.contains("k_kn") && !l.contains("w_kn")) throw Refused{what + " には負担せん断力（k_kn 地震時、w_kn 暴風時）が要ります"};
          for (const char* k : {"k_kn", "w_kn"})
            if (l.contains(k)) amount(l, k, what, 0, 1e5);
          line(l, "source", what, true);
        }
        json kept = json::array();
        for (const auto& o : all)
          if (sameLine(o) != sameLine(l)) kept.push_back(o);
        if (!remove) {
          json clean = l;
          clean.erase("remove");
          kept.push_back(clean);
        }
        all = kept;
      }
      if (all.size() > 500) throw Refused{"耐力壁線は 500 本までです"};
      now["lines"] = all;
    } else if (key == "surfaces" || key == "joints" || key == "wall_pa") {
      if (!v.is_object()) throw Refused{key + " は object で入れます"};
      json all = member(now, key.c_str());
      for (const auto& [k, c] : v.items()) {
        const std::string what = key + " の「" + k + "」";
        if (c.is_null()) {
          all.erase(k);
          continue;
        }
        if (key == "surfaces") {
          const bool floor = k.rfind("floor:", 0) == 0, roof = k.rfind("roof:", 0) == 0;
          if (!floor && !roof) throw Refused{what + "：floor:<レベル名> か roof:<屋根の id> で入れます"};
          onlyKeys(c, {"row", "kn_m", "source"}, what);
          checkMake(c, floor ? "floor" : "roof", what);
        } else if (key == "wall_pa") {
          onlyKeys(c, {"kn", "source"}, what);
          amount(c, "kn", what, 0, 1000);
          line(c, "source", what, true);
        } else {
          onlyKeys(c, {"ta_kn", "row", "source", "qa_kn", "q_kn", "n"}, what);
          if (c.contains("ta_kn") == c.contains("row")) throw Refused{what + " は、引張耐力（ta_kn と source）か、表の行（row）のどちらか一方です"};
          if (c.contains("ta_kn")) amount(c, "ta_kn", what, 0, 1000);
          else if (!c.at("row").is_string() || !jointRowOf(c.at("row").get<std::string>())) throw Refused{what + " の row は、接合部の行の id です（floor_diaphragm の joint_rows）"};
          if (c.contains("qa_kn") != c.contains("q_kn")) throw Refused{what + " のせん断は、qa_kn（許容）と q_kn（鉛直荷重による力）の両方を入れます"};
          if (c.contains("qa_kn")) {
            if (amount(c, "qa_kn", what, 0, 1000) <= 0) throw Refused{what + " の qa_kn は 0 より大きい数です"};
            amount(c, "q_kn", what, 0, 1000);
          }
          if (c.contains("n") && c.at("n") != 1 && c.at("n") != 2) throw Refused{what + " の n は 1 か 2 です"};
          line(c, "source", what, c.contains("ta_kn") || c.contains("qa_kn"));
        }
        all[k] = c;
      }
      now[key] = all;
    } else if (key == "areas" || key == "brace_regions") {
      if (!v.is_array() || v.size() > 200) throw Refused{key + " は配列（200 まで）で入れます"};
      for (const auto& a : v) {
        const std::string what = key;
        if (key == "areas") onlyKeys(a, {"storey", "rect", "void", "row", "kn_m", "source", "name"}, what);
        else onlyKeys(a, {"storey", "rect"}, what);
        line(a, "storey", what, true);
        if (!a.contains("rect") || !rectOf(a.at("rect"))) throw Refused{what + " の rect は [x0, y0, x1, y1]（mm）です"};
        if (key == "brace_regions") continue;
        line(a, "name", what, false);
        if (a.contains("void") && !a.at("void").is_boolean()) throw Refused{what + " の void は true / false です"};
        if (!a.value("void", false)) checkMake(a, "floor", what);
        else if (a.contains("row") || a.contains("kn_m")) throw Refused{what + " の void（床が無い所）に仕様は付けません"};
      }
      now[key] = v;
    } else if (key == "braces") {
      onlyKeys(v, {"ok", "source"}, "braces");
      if (!v.contains("ok") || !v.at("ok").is_boolean()) throw Refused{"braces の ok は true / false です"};
      line(v, "source", "braces", v.at("ok").get<bool>());
      now[key] = v;
    } else if (key == "brace_plate") {
      if (v != "both" && v != "post_only") throw Refused{"brace_plate は both（柱と横架材の両方）か post_only（柱だけ）です"};
      now[key] = v;
    } else if (key == "friction" || key == "joint_unit_kn") {
      onlyKeys(v, key == "friction" ? std::set<std::string>{"value", "source", "reverse_shear"} : std::set<std::string>{"value", "source"}, key);
      amount(v, "value", key, 0, key == "friction" ? 1 : 100);
      line(v, "source", key, true);
      if (v.contains("reverse_shear") && !v.at("reverse_shear").is_boolean()) throw Refused{"friction の reverse_shear は true / false です"};
      now[key] = v;
    }
  }
  for (auto it = now.begin(); it != now.end();)
    if (it->is_structured() && it->empty()) it = now.erase(it);
    else ++it;
  return now;
}
}  // namespace

// ---- the beam alone ----
DiaphragmBeam diaphragmBeam(const std::vector<DiaphragmLine>& lines, const std::vector<double>& weights) {
  DiaphragmBeam out;
  if (lines.size() < 2) return out;
  const std::size_t n = lines.size() - 1;
  std::vector<double> share(n);
  double all = 0;
  for (std::size_t i = 0; i < n; ++i) all += share[i] = i < weights.size() ? std::max(0.0, weights[i]) : 0.0;
  if (!(all > 0)) {
    all = 0;
    for (std::size_t i = 0; i < n; ++i) all += share[i] = lines[i + 1].atM - lines[i].atM;
  }
  for (const auto& l : lines) out.loadKn += l.lowerKn - l.upperKn;
  double q = 0, m = 0;
  for (std::size_t i = 0; i < n; ++i) {
    DiaphragmBay b;
    b.fromM = lines[i].atM;
    b.toM = lines[i + 1].atM;
    b.loadKn = all > 0 ? out.loadKn * share[i] / all : 0.0;
    b.q0 = q + lines[i].lowerKn - lines[i].upperKn;
    b.q1 = b.q0 - b.loadKn;
    b.rawM0 = m;
    b.rawM1 = m + (b.q0 + b.q1) / 2 * (b.toM - b.fromM);
    q = b.q1;
    m = b.rawM1;
    out.bays.push_back(b);
  }
  out.torsionKnm = m;
  const double first = lines.front().atM, length = lines.back().atM - first;
  for (auto& b : out.bays) {
    b.m0 = b.rawM0 - m * (b.fromM - first) / length;
    b.m1 = b.rawM1 - m * (b.toM - first) / length;
  }
  return out;
}

double DiaphragmBeam::momentAt(double atM) const {
  if (bays.empty()) return 0;
  const double tilt = torsionKnm / (bays.back().toM - bays.front().fromM);
  for (const auto& b : bays) {
    if (atM < b.fromM - 1e-9 || atM > b.toM + 1e-9) continue;
    const double d = b.toM - b.fromM, x = std::clamp(atM - b.fromM, 0.0, d);
    const double q0 = b.q0 - tilt, q1 = b.q1 - tilt, qx = q0 + (q1 - q0) * x / d;
    return b.m0 + (q0 + qx) / 2 * x;
  }
  return 0;
}

double floorBraceMultiplier(double area, double depth) {
  if (!(area > 0)) return 0;
  const double base = area <= 2.5 + 1e-9 ? 0.5 : area <= 3.3 + 1e-9 ? 0.3 : area <= 5 + 1e-9 ? 0.15 : 0.0;
  const double by = depth >= 240 - 1e-6 ? 1.6 : depth >= 150 - 1e-6 ? 1.2 : depth >= 105 - 1e-6 ? 1.0 : 0.0;
  return base * by;
}

const std::vector<DiaphragmRow>& diaphragmRows() {
  static const std::vector<DiaphragmRow> rows = [] {
    std::vector<DiaphragmRow> r;
    const auto joists = [&](const char* first, const char* item, const std::string& what, double m, double half, double flush, const char* halfItem, const char* flushItem) {
      r.push_back({first, "floor", "(" + std::string(item) + ")", what + "、根太は横架材の上に転ばし", m, 0});
      r.push_back({std::string(first) + "_half", "floor", "(" + std::string(item) + ")×(" + halfItem + ")", what + "、根太の上端の高さの差が根太せいの 1/2 以下（半欠き）", m * half, 0});
      r.push_back({std::string(first) + "_flush", "floor", "(" + std::string(item) + ")×(" + flushItem + ")", what + "、根太と横架材の上端が同じ高さ（落し込み）", m * flush, 0});
    };
    r.push_back({"f5", "floor", "(5)", "構造用合板 24 mm 以上、四周を横架材・受け材に N75@150 以下", 3.0, 0});
    r.push_back({"f6", "floor", "(6)", "構造用合板 24 mm 以上、横架材（間隔 1 m 以下）に短辺と中間を N75@150 以下（川の字）", 1.2, 0});
    joists("f1", "1", "構造用合板・構造用パネル 12 mm 以上、根太間隔 340 以下に N50@150 以下", 1.0, 1.6, 2.0, "3", "4");
    joists("f2", "2", "構造用合板・構造用パネル 12 mm 以上、根太間隔 500 以下に N50@150 以下", 0.7, 1.6, 2.0, "3", "4");
    joists("f7", "7", "板材 12 mm 以上・幅 180 以上、根太間隔 340 以下に N50@150 以下", 0.3, 1.2, 1.3, "9", "10");
    joists("f8", "8", "板材 12 mm 以上・幅 180 以上、根太間隔 500 以下に N50@150 以下", 0.2, 1.2, 1.3, "9", "10");
    r.push_back({"roof_ply", "roof", "(11)(12)", "屋根：構造用合板・構造用パネル 9 mm 以上、たる木に N50@150 以下", 0.5, 0.7});
    r.push_back({"roof_board", "roof", "(13)(14)", "屋根：板材 9 mm 以上・幅 180 以上、たる木に N50@150 以下", 0.1, 0.2});
    return r;
  }();
  return rows;
}
const std::vector<DiaphragmJointRow>& diaphragmJointRows() {
  static const std::vector<DiaphragmJointRow> rows = {
      {"(1)", "長ほぞ差し込み栓打ち", 0.7},
      {"(2)", "T 字形・V 字形の金物 2.3 mm、太め鉄丸くぎ", 1.0},
      {"(3)", "羽子板ボルト・短ざく金物 3.2 mm、径 12 mm ボルト", 1.4},
      {"(4)", "(3)＋スクリュー釘", 1.6},
      {"(5)", "腰掛けあり・大入れあり掛け＋(3)", 1.9},
      {"(6)", "腰掛けあり・大入れあり掛け＋(3) を 2 つ", 3.0},
      {"(7)", "引き寄せ金物 3.2 mm、径 12 mm ボルト 2 本＋径 16 mm ボルト", 1.8},
      {"(8)", "引き寄せ金物 3.2 mm、径 12 mm ボルト 3 本＋径 16 mm ボルト", 2.8},
      {"(9)", "引き寄せ金物 3.2 mm、径 12 mm ボルト 4 本＋径 16 mm ボルト", 3.7},
      {"(10)", "引き寄せ金物 3.2 mm、径 12 mm ボルト 5 本＋径 16 mm ボルト", 4.7},
      {"(11)", "(8) を 2 組", 5.6}};
  return rows;
}

Result<std::string> floorDiaphragmText(const std::string& current, const std::string& change) {
  const json now = json::parse(current, nullptr, false), edit = json::parse(change, nullptr, false);
  try {
    return merged(now.is_object() ? now : json::object(), edit).dump();
  } catch (const Refused& r) {
    return Result<std::string>::failure(r.message);
  }
}
std::string floorDiaphragmInputs(const Document& document) {
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  return member(all, kKey).dump();
}
Status setFloorDiaphragm(Modeler& modeler, const std::string& change) {
  const std::string before = floorDiaphragmInputs(modeler.document());
  const auto text = floorDiaphragmText(before, change);
  if (!text) return Status::failure(text.error());
  if (json::parse(*text) == json::parse(before)) return Status::success();
  return modeler.setProjectOutlineData(kKey, *text, "", "", "Floor Diaphragm");
}
std::string floorDiaphragmReport(const Document& document, const std::vector<DiaphragmLineForce>& computed) {
  Study study(document, computed);
  return study.report().dump();
}

}  // namespace sbr::doc
