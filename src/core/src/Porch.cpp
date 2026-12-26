// Lane porch (docs/428 §4 の 6 と 8 の外の段, docs/lanes/porch.md): a porch (ポーチ) and the steps on the ground outside
// a door (外の段). See sbr/doc/Porch.h.
#include "sbr/doc/Porch.h"
#include "MadeAgain.h"  // lane fuzz1
#include "sbr/doc/PlanDetails.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <gp_Lin.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/GroundLevel.h"  // lane houses3
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr const char* kKind = "porch";
constexpr double kMaxRise = 180.0;  // the default steps' rise at most (for drawing: no law's value)
// The sources (read in this lane, 2026-12-06).
constexpr const char* kKanagawa = "神奈川県 建築基準法取扱基準（令和7年4月1日版・同年12月1日一部改訂。横浜市の取扱基準集が案内）";
// Lane review10: with the words for a site elsewhere.
std::string kanagawa(const Document& document) { return kKanagawa + kanagawaRuleAside(document); }
constexpr const char* kGroundText =
    "屋根・柱・壁の無い地面の上の物は建築物の部分として数えない（法2条1号の読み。資料に個別の項目なし）";

std::string attributeOf(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) {
  const long long r = std::llround(v);
  std::string s = std::to_string(std::llabs(r));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return (r < 0 ? "−" : "") + s;
}
std::string m2(double mm2) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.2f", mm2 / 1e6);
  return std::string(buf) + " m²";
}
std::string typeLabel(const std::string& type) {
  return type == "recessed" ? "寄り付き型" : type == "ground" ? "地面の段（屋根なし）" : type == "slope" ? "スロープ" : "ひさし型";
}
// Lane porch2: "1/12" (one decimal when not whole).
std::string gradientText(double n) {
  char buf[32];
  if (std::abs(n - std::round(n)) < 0.05) std::snprintf(buf, sizeof buf, "1/%.0f", n);
  else std::snprintf(buf, sizeof buf, "1/%.1f", n);
  return buf;
}
// A prism of a closed loop of 3D points (in any plane) moved along `v`.
TopoDS_Shape prismAlong(const std::vector<gp_Pnt>& loop, const gp_Vec& v) {
  if (loop.size() < 3 || v.Magnitude() < 1e-6) return {};
  BRepBuilderAPI_MakePolygon wire;
  for (const gp_Pnt& p : loop) wire.Add(p);
  wire.Close();
  if (!wire.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(wire.Wire(), Standard_True);
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism made(face.Face(), v);
  if (!made.IsDone()) return {};
  return made.Shape();
}

TopoDS_Shape prism(std::vector<gp_Pnt> polygon, double z0, double z1) {
  double area2 = 0.0;
  for (std::size_t i = 0; i < polygon.size(); ++i) {
    const gp_Pnt& p = polygon[i];
    const gp_Pnt& n = polygon[(i + 1) % polygon.size()];
    area2 += p.X() * n.Y() - n.X() * p.Y();
  }
  if (std::abs(area2) < 1e-6 || z1 - z0 < 1e-6) return {};
  if (area2 < 0) std::reverse(polygon.begin(), polygon.end());
  BRepBuilderAPI_MakePolygon wire;
  for (const gp_Pnt& p : polygon) wire.Add(gp_Pnt(p.X(), p.Y(), z0));
  wire.Close();
  if (!wire.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(wire.Wire(), Standard_True);
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism made(face.Face(), gp_Vec(0, 0, z1 - z0));
  if (!made.IsDone()) return {};
  return made.Shape();
}

// The porch's frame on the plan: its middle on the wall's face, out from the wall, to the right seen from outside.
struct Frame {
  gp_Pnt face;
  gp_Vec out, along;
  gp_Pnt at(double u, double n) const { return gp_Pnt(face.X() + along.X() * u + out.X() * n, face.Y() + along.Y() * u + out.Y() * n, 0.0); }
  std::vector<gp_Pnt> rect(double u0, double n0, double u1, double n1) const { return {at(u0, n0), at(u1, n0), at(u1, n1), at(u0, n1)}; }
  double u(double x, double y) const { return (x - face.X()) * along.X() + (y - face.Y()) * along.Y(); }
  double n(double x, double y) const { return (x - face.X()) * out.X() + (y - face.Y()) * out.Y(); }
};

struct Door {
  Modeler::OpeningInfo info;
  double floorLevel = 0.0;  // the storey's FL behind it
};
Result<Door> doorOf(const Document& document, const ObjectId& host, const std::string& opening) {
  using R = Result<Door>;
  const Object* wall = document.find(host);
  if (!wall) return R::failure("The wall is not found");
  const auto list = Modeler::openingsIn(document, host);
  if (!list) return R::failure(list.status().message());
  const auto it = std::find_if(list->begin(), list->end(), [&](const Modeler::OpeningInfo& o) {
    return o.id == opening || std::to_string(o.index) == opening;
  });
  if (it == list->end()) return R::failure("No opening '" + opening + "' in this wall");
  if (std::abs(it->normal.Z()) > 1e-6) return R::failure("A porch goes in front of a door in a wall");
  Door d;
  d.info = *it;
  d.floorLevel = it->bottom;
  double best = -1e300;
  for (const FloorLevel& l : document.settings().levels)
    if (!isGroundLevelName(l.name) && l.elevation <= it->storeyZ() + 1.0 && l.elevation > best) best = l.elevation;
  if (best > -1e299) d.floorLevel = best;
  return d;
}
double groundOf(const Document& document) {
  for (const FloorLevel& l : document.settings().levels)
    if (isGroundLevelName(l.name)) return l.elevation;
  return 0.0;
}
// Lane houses3 (家 D-7): the ground at a plan point by the 接地外周's measured points (the nearest place on it), when their datum's
// height in the model is given; else the GL. On a site out of level a porch made from the GL hung 0.9 m over the ground.
double groundAt(const Document& document, double x, double y) {
  const double gl = groundOf(document);
  const auto& site = document.settings().siteBoundary;
  if (!site || !site->ground || !site->ground->datumZ) return gl;
  const GroundLevelStudy study = groundLevelStudy(document);
  if (!study.report) return gl;
  const SiteGroundReport& r = *study.report;
  double best = 1e300, z = gl;
  for (std::size_t i = 0; i < r.vertices.size() && r.heightsMm.size() == r.vertices.size(); ++i) {
    const std::size_t j = (i + 1) % r.vertices.size();
    const double ax = r.vertices[i].X(), ay = r.vertices[i].Y(), dx = r.vertices[j].X() - ax, dy = r.vertices[j].Y() - ay;
    const double l2 = dx * dx + dy * dy;
    const double t = l2 > 1e-9 ? std::clamp(((x - ax) * dx + (y - ay) * dy) / l2, 0.0, 1.0) : 0.0;
    const double away = std::hypot(x - ax - t * dx, y - ay - t * dy);
    if (away < best) best = away, z = *site->ground->datumZ + r.heightsMm[i] * (1 - t) + r.heightsMm[j] * t;
  }
  return std::round(z);
}
// 「GL+360」, and the ground at its foot where that is not the GL.
std::string porchHeightWords(const PorchInfo& p) {
  std::string s = porchLevelText(p.topZ, p.glZ, "GL");
  if (std::abs(p.groundZ - p.glZ) >= 1.0) s += "、足元の地盤 " + porchLevelText(p.groundZ, p.glZ, "GL");
  return s;
}
std::string porchFootWords(const PorchInfo& p) { return std::abs(p.groundZ - p.glZ) >= 1.0 ? "足元の地盤" : "GL"; }
// The canopy over the door (made by make_canopy over the same opening), or the one named.
const Object* canopyFor(const Document& document, const ObjectId& host, const std::string& openingId, const std::string& named) {
  if (!named.empty()) {
    const Object* c = document.find(named);
    return c && attributeOf(*c, "kind") == "canopy" ? c : nullptr;
  }
  for (const Object& o : document.objects())
    if (attributeOf(o, "kind") == "canopy" && attributeOf(o, "host") == host && attributeOf(o, "opening") == openingId) return &o;
  return nullptr;
}
// The earth floor (土間) just behind the door, if any.
std::optional<double> earthFloorTopBehind(const Document& document, const Door& door) {
  const gp_Vec n(door.info.normal.X(), door.info.normal.Y(), 0);
  const gp_Pnt in(door.info.center.X() - n.X() * (door.info.depth + 150.0), door.info.center.Y() - n.Y() * (door.info.depth + 150.0), 0);
  for (const EarthFloorShape& s : earthFloorsIn(document)) {
    bool inside = false;
    const auto& p = s.outline;
    for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
      if ((p[i].Y() > in.Y()) != (p[j].Y() > in.Y()) &&
          in.X() < (p[j].X() - p[i].X()) * (in.Y() - p[i].Y()) / (p[j].Y() - p[i].Y()) + p[i].X())
        inside = !inside;
    if (inside) return s.top();
  }
  return std::nullopt;
}

json specJson(const PorchSpec& s) {
  json posts = json::array();
  for (const PorchPost& p : s.posts) posts.push_back({{"along", p.along}, {"out", p.out}, {"wall", p.wall}});
  json j{{"type", s.type}, {"opening", s.opening}, {"width", s.width}, {"depth", s.depth}, {"shift", s.shift},
         {"steps", s.steps}, {"tread", s.tread}, {"posts", posts}, {"post_size", s.postSize}, {"wall_thickness", s.wallThickness},
         {"enclosed", s.enclosed}, {"recess", {s.recessWidth, s.recessDepth}}, {"canopy", s.canopy}, {"finish", s.finish}};
  if (!s.roof.empty()) j["roof"] = s.roof;  // lane porch2
  if (s.type == "slope") {
    j["landing"] = s.landing;
    j["side"] = s.side;
    j["length"] = s.length;
    j["gradient"] = s.gradient;
    j["offset"] = s.offset;
    j["rails"] = s.rails;
    j["rail_height"] = s.railHeight;
    if (s.nonSlip >= 0) j["non_slip"] = s.nonSlip == 1;
  }
  if (s.top) j["top"] = *s.top;
  if (s.ground) j["ground"] = *s.ground;
  return j;
}

// The rise of each step and the number of treads in front, for a porch from `ground` up to `top`.
std::pair<double, int> stepsOf(double top, double ground, int asked) {
  const double h = top - ground;
  if (h <= 1.0) return {0.0, 0};
  const int risers = asked >= 0 ? asked + 1 : std::max(1, static_cast<int>(std::ceil(h / kMaxRise - 1e-9)));
  return {h / risers, risers - 1};
}
}  // namespace

std::string porchLevelText(double z, double datum, const char* name) {
  const long long d = std::llround(z - datum);
  return std::string(name) + (d == 0 ? "±0" : (d > 0 ? "+" : "−") + std::to_string(std::llabs(d)));
}

std::optional<double> coverAbove(const Document& document, double x, double y, double above, std::string* id) {
  std::optional<double> best;
  for (const Object& o : document.objects()) {
    const std::string kind = attributeOf(o, "kind");
    if ((kind != "roof" && kind != "canopy") || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || x < box.CornerMin().X() - 1 || x > box.CornerMax().X() + 1 || y < box.CornerMin().Y() - 1 ||
        y > box.CornerMax().Y() + 1 || box.CornerMax().Z() <= above)
      continue;
    IntCurvesFace_ShapeIntersector cut;
    cut.Load(document.worldShape(o), 1e-6);
    cut.Perform(gp_Lin(gp_Pnt(x, y, 0), gp::DZ()), -1e9, 1e9);
    if (!cut.IsDone()) continue;
    for (int i = 1; i <= cut.NbPnt(); ++i) {
      const double z = cut.Pnt(i).Z();
      if (z > above && (!best || z < *best)) {
        best = z;
        if (id) *id = o.id;
      }
    }
  }
  return best;
}

std::vector<PlanRect> eavesCountedCells(const PlanRect& c, const std::vector<std::pair<double, double>>& lines, bool leftFree,
                                        bool rightFree) {
  std::vector<PlanRect> out;
  if (c.x1 - c.x0 < 1.0 || c.y1 < 1.0) return out;
  // The lines between posts standing at one depth (the front line of 図2-9's upper drawings).
  struct Front { double xa, xb, y; };
  std::vector<std::pair<double, double>> sorted = lines;
  std::sort(sorted.begin(), sorted.end());
  std::vector<Front> fronts;
  for (std::size_t i = 0; i + 1 < sorted.size(); ++i)
    if (std::abs(sorted[i].second - sorted[i + 1].second) < 1.0 && sorted[i + 1].first - sorted[i].first > 1.0)
      fronts.push_back({sorted[i].first, sorted[i + 1].first, sorted[i].second});
  std::vector<double> xs{c.x0, c.x1, c.x0 + 1000.0, c.x1 - 1000.0}, ys{0.0, c.y1, c.y1 - 1000.0};
  for (const auto& [x, y] : lines) {
    xs.push_back(x);
    ys.push_back(y);
  }
  const auto tidy = [](std::vector<double>& v, double lo, double hi) {
    for (double& x : v) x = std::clamp(x, lo, hi);
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end(), [](double a, double b) { return std::abs(a - b) < 0.5; }), v.end());
  };
  tidy(xs, c.x0, c.x1);
  tidy(ys, 0.0, c.y1);
  const auto counted = [&](double x, double y) {
    for (const Front& f : fronts)  // enclosed by the posts' centre lines and the wall's
      if (x > f.xa && x < f.xb && y < f.y) return true;
    // The front: a front line between the point and the edge, its overhang under 1 m: cut there; else 1 m back.
    {
      double nearest = -1e300;
      for (const Front& f : fronts)
        if (x > f.xa && x < f.xb && f.y > y && f.y < c.y1) nearest = std::max(nearest, f.y);
      const double bound = nearest > -1e299 && c.y1 - nearest < 1000.0 ? nearest : c.y1 - 1000.0;
      if (y >= bound) return false;
    }
    if (leftFree) {
      double nearest = 1e300;
      for (const auto& [lx, ly] : lines)
        if (y < ly && lx > c.x0 && lx < x) nearest = std::min(nearest, lx);
      const double bound = nearest < 1e299 && nearest - c.x0 < 1000.0 ? nearest : c.x0 + 1000.0;
      if (x <= bound) return false;
    }
    if (rightFree) {
      double nearest = -1e300;
      for (const auto& [lx, ly] : lines)
        if (y < ly && lx < c.x1 && lx > x) nearest = std::max(nearest, lx);
      const double bound = nearest > -1e299 && c.x1 - nearest < 1000.0 ? nearest : c.x1 - 1000.0;
      if (x >= bound) return false;
    }
    return true;
  };
  for (std::size_t i = 0; i + 1 < xs.size(); ++i)
    for (std::size_t j = 0; j + 1 < ys.size(); ++j) {
      if (xs[i + 1] - xs[i] < 0.5 || ys[j + 1] - ys[j] < 0.5) continue;
      if (counted((xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2)) out.push_back({xs[i], ys[j], xs[i + 1], ys[j + 1]});
    }
  return out;
}

std::optional<PorchInfo> porchOf(const Document& document, const Object& o) {
  if (attributeOf(o, "kind") != kKind) return std::nullopt;
  const json j = json::parse(attributeOf(o, kKind), nullptr, false);
  if (!j.is_object() || !j.contains("face") || !j.contains("out")) return std::nullopt;
  PorchInfo p;
  p.id = o.id;
  p.name = o.name;
  const auto made = porchSpecFromJson(j.value("spec", json::object()).dump());
  if (!made) return std::nullopt;
  p.spec = *made;
  p.spec.host = attributeOf(o, "host");
  p.face = gp_Pnt(j.at("face")[0].get<double>(), j.at("face")[1].get<double>(), 0);
  p.out = gp_Dir(j.at("out")[0].get<double>(), j.at("out")[1].get<double>(), 0);
  p.along = gp_Dir(gp_Vec(0, 0, 1).Crossed(gp_Vec(p.out)));
  p.behind = j.value("behind", 0.0);
  p.rise = j.value("rise", 0.0);
  p.groundZ = j.value("ground_z", 0.0);
  p.glZ = groundOf(document);
  p.topZ = j.value("top_z", 0.0);
  p.floorLevel = j.value("fl", p.topZ);
  p.spec.top = p.topZ;
  p.spec.ground = p.groundZ;
  p.spec.steps = j.value("treads", 0);
  const std::string openingId = j.value("opening_id", std::string());
  if (!document.find(p.spec.host)) {
    p.problems.push_back("扉の壁がありません（消された）。");
  } else if (const auto door = doorOf(document, p.spec.host, openingId); !door) {
    p.problems.push_back("扉（開口）がありません（消された・壁を作り直した）。ポーチを作り直します。");
  } else {
    const gp_Vec n(door->info.normal.X(), door->info.normal.Y(), 0);
    const gp_Pnt c(door->info.center.X(), door->info.center.Y(), 0);
    const gp_Vec a = gp_Vec(0, 0, 1).Crossed(n);
    const gp_Pnt expected(c.X() + a.X() * p.spec.shift, c.Y() + a.Y() * p.spec.shift, 0);
    if (expected.Distance(p.face) > 1.0 || gp_Vec(p.out).Angle(n) > 1e-3)
      p.problems.push_back("扉か壁が動いた・変わった（ポーチは前の位置のまま）。「ポーチを直す」で作り直します。");
  }
  if (p.spec.type != "slope") {
    if (const Object* c = canopyFor(document, p.spec.host, openingId, p.spec.canopy)) p.canopy = c->id;
    else if (!p.spec.canopy.empty()) p.problems.push_back("指定した庇がありません。");
  }
  // Lane porch2: its plan in its frame, a slope's ends, the roof over it.
  if (j.contains("plan") && j.at("plan").is_array() && j.at("plan").size() == 4) {
    p.u0 = j.at("plan")[0].get<double>();
    p.v0 = j.at("plan")[1].get<double>();
    p.u1 = j.at("plan")[2].get<double>();
    p.v1 = j.at("plan")[3].get<double>();
  } else {
    p.u0 = -p.spec.width / 2;
    p.u1 = p.spec.width / 2;
    p.v1 = p.spec.depth;
  }
  if (j.contains("high") && j.contains("low")) {
    p.highU = j.at("high")[0].get<double>();
    p.highV = j.at("high")[1].get<double>();
    p.lowU = j.at("low")[0].get<double>();
    p.lowV = j.at("low")[1].get<double>();
  }
  if (p.spec.type == "slope" || (p.spec.type == "canopy" && p.canopy.empty())) {
    // Probed at its posts, then its high end, then its middle (a long slope may run out from under the eaves).
    const Frame f{p.face, gp_Vec(p.out), gp_Vec(p.along)};
    std::vector<gp_Pnt> probes;
    for (const PorchPost& q : p.spec.posts) probes.push_back(f.at(q.along, q.out));
    if (p.spec.type == "slope") probes.push_back(f.at(p.highU, p.highV));
    probes.push_back(f.at((p.u0 + p.u1) / 2, (p.v0 + p.v1) / 2));
    for (const gp_Pnt& at : probes) {
      std::string over;
      if (const auto z = coverAbove(document, at.X(), at.Y(), p.topZ + 1.0, &over); z && attributeOf(*document.find(over), "kind") == "roof") {
        p.roof = over;
        break;
      }
    }
    if (!p.spec.roof.empty() && p.roof != p.spec.roof) p.problems.push_back("指定した屋根がポーチの上にありません。");
  }
  if (p.spec.type == "slope") {
    const Object* landing = document.find(p.spec.landing);
    const auto l = landing ? porchOf(document, *landing) : std::nullopt;
    if (!l) {
      p.problems.push_back("踊り場のポーチがありません（消された）。");
    } else if (l->face.Distance(p.face) > 1.0 || gp_Vec(l->out).Angle(gp_Vec(p.out)) > 1e-3 ||
               (!j.value("spec", json::object()).contains("top") && std::abs(l->topZ - p.topZ) > 1.0)) {
      p.problems.push_back("踊り場のポーチが動いた・変わった（スロープは前の位置のまま）。「スロープを直す」で作り直します。");
    }
  }
  if (j.contains("min") && j.contains("max") && !o.shape.IsNull()) {
    const Bnd_Box box = document.worldBounds(o);
    const gp_Pnt lo(j.at("min")[0].get<double>(), j.at("min")[1].get<double>(), j.at("min")[2].get<double>());
    const gp_Pnt hi(j.at("max")[0].get<double>(), j.at("max")[1].get<double>(), j.at("max")[2].get<double>());
    if (!box.IsVoid() && (box.CornerMin().Distance(lo) > 1.0 || box.CornerMax().Distance(hi) > 1.0))
      p.problems.push_back("ポーチを手で動かした・形を変えた（面積は作った時の寸法で数えています）。");
  }
  return p;
}

std::vector<PorchInfo> porchesIn(const Document& document) {
  std::vector<PorchInfo> out;
  for (const Object& o : document.objects())
    if (auto p = porchOf(document, o)) out.push_back(std::move(*p));
  return out;
}

Result<PorchSpec> porchSpecFromJson(const std::string& argsJson, PorchSpec s) {
  using R = Result<PorchSpec>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object()) return R::failure("The porch's values are not a JSON object");
  try {
    if (a.contains("host")) s.host = a.at("host").get<std::string>();
    if (a.contains("opening")) s.opening = a.at("opening").is_number() ? std::to_string(a.at("opening").get<int>()) : a.at("opening").get<std::string>();
    if (a.contains("type")) s.type = a.at("type").get<std::string>();
    if (a.contains("width")) s.width = a.at("width").get<double>();
    if (a.contains("depth")) s.depth = a.at("depth").get<double>();
    if (a.contains("shift")) s.shift = a.at("shift").get<double>();
    if (a.contains("top")) {
      if (a.at("top").is_null()) s.top.reset();
      else s.top = a.at("top").get<double>();
    }
    if (a.contains("ground")) {
      if (a.at("ground").is_null()) s.ground.reset();
      else s.ground = a.at("ground").get<double>();
    }
    if (a.contains("steps")) s.steps = a.at("steps").get<int>();
    if (a.contains("tread")) s.tread = a.at("tread").get<double>();
    if (a.contains("post_size")) s.postSize = a.at("post_size").get<double>();
    if (a.contains("wall_thickness")) s.wallThickness = a.at("wall_thickness").get<double>();
    if (a.contains("enclosed")) s.enclosed = a.at("enclosed").get<bool>();
    if (a.contains("recess")) {
      const json& r = a.at("recess");
      if (r.is_array() && r.size() == 2) {
        s.recessWidth = r[0].get<double>();
        s.recessDepth = r[1].get<double>();
      } else if (r.is_object()) {
        s.recessWidth = r.value("width", 0.0);
        s.recessDepth = r.value("depth", 0.0);
      } else {
        return R::failure("'recess': {width, depth}");
      }
    }
    if (a.contains("canopy") && a.at("canopy").is_string()) s.canopy = a.at("canopy").get<std::string>();
    if (a.contains("finish")) s.finish = a.at("finish").get<std::string>();
    // Lane porch2.
    if (a.contains("roof")) s.roof = a.at("roof").is_null() ? std::string() : a.at("roof").get<std::string>();
    if (a.contains("landing")) s.landing = a.at("landing").get<std::string>();
    if (a.contains("porch") && a.at("porch").is_string()) s.landing = a.at("porch").get<std::string>();
    if (a.contains("side")) s.side = a.at("side").get<std::string>();
    if (a.contains("length")) s.length = a.at("length").get<double>();
    if (a.contains("gradient")) {
      const json& g = a.at("gradient");
      if (g.is_number()) {
        const double v = g.get<double>();
        s.gradient = v > 0 && v < 1 ? 1 / v : v;  // 12 or 1/12 (0.0833)
      } else {
        const std::string t = g.get<std::string>();
        const auto slash = t.find('/');
        if (slash == std::string::npos) return R::failure("'gradient': 12, 0.0833 or \"1/12\"");
        s.gradient = std::stod(t.substr(slash + 1)) / std::stod(t.substr(0, slash));
      }
      s.length = a.contains("length") ? s.length : 0.0;
    }
    if (a.contains("offset")) s.offset = a.at("offset").get<double>();
    if (a.contains("rails")) s.rails = a.at("rails").get<std::string>();
    if (a.contains("rail_height")) s.railHeight = a.at("rail_height").get<double>();
    if (a.contains("non_slip")) s.nonSlip = a.at("non_slip").is_null() ? -1 : a.at("non_slip").get<bool>() ? 1 : 0;
    if (a.contains("name")) s.name = a.at("name").get<std::string>();
    if (a.contains("posts")) {
      const json& p = a.at("posts");
      s.posts.erase(std::remove_if(s.posts.begin(), s.posts.end(), [](const PorchPost& q) { return !q.wall; }), s.posts.end());
      const bool walls = p.is_array() && std::any_of(p.begin(), p.end(), [](const json& q) {
        return (q.is_array() && q.size() > 2 && q[2].get<bool>()) || (q.is_object() && q.value("wall", false));
      });
      if (walls) s.posts.clear();
      // Lane porch2: front_left / front_right (one front corner), a slope's high / low (the outer corner at that end),
      // {"from_low": mm}, {"at": [x, y]} (a plan point).
      const auto shortcut = [&](const std::string& w) -> bool {
        if (w == "front_corners") s.posts.push_back({1e300, 0, false});  // filled in when made
        else if (w == "front_left" || w == "front_right" || w == "high" || w == "low" || w == "ends") {
          PorchPost q;
          q.shortcut = w;
          s.posts.push_back(q);
        } else if (w != "none") return false;
        return true;
      };
      if (p.is_string()) {
        if (!shortcut(p.get<std::string>()))
          return R::failure("'posts': front_corners, front_left, front_right, none (a slope's: high, low, ends) or a list");
      } else if (p.is_array()) {
        for (const json& q : p) {
          if (q.is_array() && q.size() >= 2) s.posts.push_back({q[0].get<double>(), q[1].get<double>(), q.size() > 2 && q[2].get<bool>()});
          else if (q.is_string()) {
            if (!shortcut(q.get<std::string>())) return R::failure("'posts': unknown '" + q.get<std::string>() + "'");
          } else if (q.is_object() && q.contains("at")) {
            PorchPost one;
            one.shortcut = "at";
            one.x = q.at("at")[0].get<double>();
            one.y = q.at("at")[1].get<double>();
            s.posts.push_back(one);
          } else if (q.is_object() && q.contains("from_low")) {
            PorchPost one;
            one.shortcut = "from_low";
            one.param = q.at("from_low").get<double>();
            s.posts.push_back(one);
          } else if (q.is_object()) s.posts.push_back({q.value("along", 0.0), q.value("out", 0.0), q.value("wall", false)});
          else return R::failure("'posts': [[along, out], ...]");
        }
      } else {
        return R::failure("'posts': front_corners, none or a list");
      }
    }
    if (a.contains("wing_walls")) {
      const std::string w = a.at("wing_walls").get<std::string>();
      s.posts.erase(std::remove_if(s.posts.begin(), s.posts.end(), [](const PorchPost& q) { return q.wall; }), s.posts.end());
      if (w == "left" || w == "both") s.posts.push_back({-1e300, 0, true});
      if (w == "right" || w == "both") s.posts.push_back({1e300, 0, true});
      if (w != "left" && w != "right" && w != "both" && w != "none") return R::failure("'wing_walls': left, right, both or none");
    }
  } catch (const std::exception& e) {
    return R::failure(std::string("The porch's values cannot be read: ") + e.what());
  }
  return s;
}

namespace {
struct Built {
  PorchSpec spec;
  Door door;
  Frame frame;
  double behind = 0, top = 0, ground = 0, rise = 0;
  int treads = 0;
  const Object* canopy = nullptr;
  TopoDS_Shape solid;
  // Lane porch2: its plan in its frame; a slope's ends; the roof over it.
  double u0 = 0, v0 = 0, u1 = 0, v1 = 0, highU = 0, highV = 0, lowU = 0, lowV = 0;
  std::string roof;
};

// Lane porch2: where each post given as a shortcut or a plan point stands (along, out) on the plan (u0..u1, v0..v1):
// front_left / front_right / front_corners at the front corners (out v1), a slope's high / low / ends / from_low on its
// outer edge (`side` right / left: the edge away from the wall; front: both side edges), `at` a plan point.
Result<std::vector<PorchPost>> placePosts(const std::vector<PorchPost>& given, const Frame& f, double u0, double v0, double u1,
                                          double v1, double size, const std::string& side, bool slope) {
  using R = Result<std::vector<PorchPost>>;
  std::vector<PorchPost> out;
  const double h = size / 2;
  for (const PorchPost& p : given) {
    if (p.shortcut.empty()) {
      out.push_back(p);
      continue;
    }
    PorchPost q;
    if (p.shortcut == "at") {
      q.along = f.u(p.x, p.y);
      q.out = f.n(p.x, p.y);
      out.push_back(q);
    } else if (p.shortcut == "front_left" || p.shortcut == "front_right") {
      if (slope) return R::failure("A slope's posts: high, low, ends, {from_low} or {at}");
      q.along = p.shortcut == "front_left" ? u0 + h : u1 - h;
      q.out = v1 - h;
      out.push_back(q);
    } else {
      if (!slope) return R::failure("high / low / ends / from_low are a slope's posts");
      // Distances from the low end along the run, on the outer edge(s).
      std::vector<double> from;
      const double run = side == "front" ? v1 - v0 : u1 - u0;
      if (p.shortcut == "high" || p.shortcut == "ends") from.push_back(run - h);
      if (p.shortcut == "low" || p.shortcut == "ends") from.push_back(h);
      if (p.shortcut == "from_low") from.push_back(std::clamp(p.param, h, run - h));
      for (const double d : from) {
        if (side == "front") {
          for (const double u : {u0 + h, u1 - h}) out.push_back({u, v1 - d, false});
        } else {
          const double u = side == "right" ? u1 - d : u0 + d;
          out.push_back({u, v1 - h, false});
        }
      }
    }
  }
  return out;
}

Result<Built> buildSlope(const Document& document, PorchSpec s) {
  using R = Result<Built>;
  const Object* landingObject = document.find(s.landing);
  const auto landing = landingObject ? porchOf(document, *landingObject) : std::nullopt;
  if (!landing) return R::failure("'landing': the porch (make_porch) the slope goes down from");
  if (landing->slope()) return R::failure("A slope goes down from a porch, not from another slope");
  if (s.side != "right" && s.side != "left" && s.side != "front") return R::failure("'side': right, left or front");
  s.host = landing->spec.host;
  s.opening = landing->spec.opening;
  s.shift = landing->spec.shift;
  const auto door = doorOf(document, s.host, s.opening);
  if (!door) return R::failure("The landing's door: " + door.error());
  Built b;
  b.door = *door;
  b.frame = {landing->face, gp_Vec(landing->out), gp_Vec(landing->along)};
  b.behind = landing->behind;
  b.top = s.top ? *s.top : landing->topZ;
  b.ground = s.ground ? *s.ground : landing->groundZ;
  const double rise = b.top - b.ground;
  if (rise < 1.0) return R::failure("The slope has no rise: its landing is at the ground");
  if (s.width <= 0.0) s.width = s.side == "front" ? landing->spec.width : landing->spec.depth - std::max(0.0, s.offset);
  if (!(s.width >= 300.0 && s.width <= 5000.0)) return R::failure("A slope is 300 to 5000 wide");
  if (s.length < 0.0 || (s.length <= 0.0 && !(s.gradient >= 1.0 && s.gradient <= 50.0)))
    return R::failure("'gradient' 1 to 50 (1/1 to 1/50), or a 'length'");
  const double run = s.length > 0.0 ? s.length : rise * s.gradient;
  if (!(run >= 300.0 && run <= 30000.0)) return R::failure("A slope runs 300 to 30000");
  s.length = run;
  s.gradient = run / rise;
  if (!(s.railHeight >= 300.0 && s.railHeight <= 1500.0)) return R::failure("'rail_height' 300 to 1500");
  if (!(s.postSize >= 60.0 && s.postSize <= 400.0)) return R::failure("Posts are 60 to 400");
  const bool front = s.side == "front";
  const std::set<std::string> rails = front ? std::set<std::string>{"none", "left", "right", "both"}
                                            : std::set<std::string>{"none", "outer", "wall", "both"};
  if (!rails.count(s.rails)) return R::failure(front ? "'rails' (front): none, left, right or both" : "'rails': none, outer, wall or both");
  // Its plan in the landing's frame, the high end against the landing.
  if (front) {
    b.v0 = landing->spec.depth;
    b.v1 = b.v0 + run;
    b.u0 = s.offset - s.width / 2;
    b.u1 = s.offset + s.width / 2;
    b.highU = b.lowU = s.offset;
    b.highV = b.v0;
    b.lowV = b.v1;
  } else {
    if (s.offset < 0.0) return R::failure("'offset' (out from the wall's face) is 0 or more");
    b.v0 = s.offset;
    b.v1 = s.offset + s.width;
    const bool right = s.side == "right";
    b.u0 = right ? landing->u1 : landing->u0 - run;
    b.u1 = right ? landing->u1 + run : landing->u0;
    b.highU = right ? b.u0 : b.u1;
    b.lowU = right ? b.u1 : b.u0;
    b.highV = b.lowV = (b.v0 + b.v1) / 2;
  }
  // The wedge: a triangle across its run (high end at the landing's top, low end at the ground) moved across its width.
  const gp_Vec runDir = front ? b.frame.out : (s.side == "right" ? b.frame.along : -b.frame.along);
  const gp_Vec across = front ? b.frame.along : b.frame.out;
  const gp_Pnt start = front ? b.frame.at(b.u0, b.v0) : b.frame.at(b.highU, b.v0);
  const auto at = [&](double r, double a, double z) {
    return gp_Pnt(start.X() + runDir.X() * r + across.X() * a, start.Y() + runDir.Y() * r + across.Y() * a, z);
  };
  std::vector<TopoDS_Shape> parts;
  parts.push_back(prismAlong({at(0, 0, b.ground), at(0, 0, b.top), at(run, 0, b.ground)}, across * s.width));
  // Rails (手摺): a 40 bar at rail_height over the surface, 50 in from the edge, and a 40 post at each end.
  const double surfaceAt0 = b.top;
  const auto surface = [&](double r) { return surfaceAt0 - rise * std::clamp(r / run, 0.0, 1.0); };
  std::vector<double> railAt;
  const bool nearSide = front ? (s.rails == "left" || s.rails == "both") : (s.rails == "wall" || s.rails == "both");
  const bool farSide = front ? (s.rails == "right" || s.rails == "both") : (s.rails == "outer" || s.rails == "both");
  if (nearSide) railAt.push_back(50.0);
  if (farSide) railAt.push_back(s.width - 90.0);
  const double H = s.railHeight;
  for (const double a : railAt) {
    parts.push_back(prismAlong({at(0, a, surface(0) + H - 40), at(0, a, surface(0) + H), at(run, a, surface(run) + H),
                                at(run, a, surface(run) + H - 40)},
                               across * 40.0));
    parts.push_back(prismAlong({at(0, a, b.ground), at(40, a, b.ground), at(40, a, surface(40) + H), at(0, a, surface(0) + H)}, across * 40.0));
    parts.push_back(prismAlong({at(run - 40, a, b.ground), at(run, a, b.ground), at(run, a, surface(run) + H), at(run - 40, a, surface(run - 40) + H)},
                               across * 40.0));
  }
  // Posts (独立柱) up to the roof's (or a canopy's) underside over each.
  const auto placed = placePosts(s.posts, b.frame, b.u0, b.v0, b.u1, b.v1, s.postSize, s.side, true);
  if (!placed) return R::failure(placed.error());
  for (const PorchPost& p : *placed) {
    if (p.wall) return R::failure("A slope has no wing walls");
    if (p.along < b.u0 - 1.0 || p.along > b.u1 + 1.0 || p.out < b.v0 - 1.0 || p.out > b.v1 + 1.0)
      return R::failure("A post stands off the slope");
    const gp_Pnt c = b.frame.at(p.along, p.out);
    const double r = front ? p.out - b.v0 : std::abs(p.along - b.highU);
    const double foot = surface(r);
    std::string over;
    const auto head = coverAbove(document, c.X(), c.Y(), foot + 100.0, &over);
    if (!head) return R::failure("No roof or canopy over a post of the slope: posts stand under one");
    if (attributeOf(*document.find(over), "kind") == "roof") b.roof = over;
    parts.push_back(prism(b.frame.rect(p.along - s.postSize / 2, p.out - s.postSize / 2, p.along + s.postSize / 2, p.out + s.postSize / 2),
                          b.ground, *head));
  }
  s.posts = *placed;
  for (const TopoDS_Shape& part : parts)
    if (part.IsNull()) return R::failure("The slope could not be built");
  if (parts.size() == 1) {
    b.solid = parts.front();
  } else {
    const auto all = geom::booleanCombine(geom::BooleanOp::Union, parts);
    if (!all) return R::failure("The slope could not be built: " + all.error());
    b.solid = all.value();
  }
  b.rise = rise;
  b.spec = s;
  return b;
}

Result<Built> build(const Document& document, PorchSpec s) {
  using R = Result<Built>;
  if (s.type != "canopy" && s.type != "recessed" && s.type != "ground" && s.type != "slope")
    return R::failure("'type': canopy, recessed, ground or slope");
  if (s.type == "slope") return buildSlope(document, s);
  const auto door = doorOf(document, s.host, s.opening);
  if (!door) return R::failure(door.error());
  Built b;
  b.door = *door;
  s.opening = door->info.id;
  const bool onGround = s.type == "ground";
  if (s.width <= 0.0) s.width = door->info.width + (onGround ? 200.0 : 600.0);
  if (s.depth <= 0.0) s.depth = onGround ? 600.0 : 910.0;
  if (!(s.width >= 300.0 && s.width <= 10000.0)) return R::failure("A porch is 300 to 10000 wide");
  if (!(s.depth >= 200.0 && s.depth <= 5000.0)) return R::failure("A porch is 200 to 5000 deep");
  if (!(s.tread >= 150.0 && s.tread <= 1000.0)) return R::failure("A step's tread is 150 to 1000");
  if (s.steps > 12) return R::failure("Twelve steps at most");
  if (!(s.postSize >= 60.0 && s.postSize <= 400.0) || !(s.wallThickness >= 60.0 && s.wallThickness <= 300.0))
    return R::failure("Posts are 60 to 400, wing walls 60 to 300 thick");
  if (s.recessWidth < 0.0 || s.recessDepth < 0.0) return R::failure("The recess's sizes are 0 or more");
  if (onGround && (!s.posts.empty() || s.enclosed)) return R::failure("Steps on the ground have no posts, walls or enclosure");
  b.ground = s.ground ? *s.ground : groundAt(document, door->info.center.X(), door->info.center.Y());
  const double doorFoot = door->info.bottom;
  if (s.top) {
    b.top = *s.top;
  } else if (onGround) {
    const double h = doorFoot - b.ground;
    const int risers = std::max(2, static_cast<int>(std::ceil(h / kMaxRise - 1e-9)));
    b.top = doorFoot - h / risers;
  } else if (const auto doma = earthFloorTopBehind(document, *door)) {
    b.top = *doma;
  } else {
    b.top = door->info.sill < -1.0 ? doorFoot : doorFoot - 180.0;  // a door let down to its 土間 stands on the porch
  }
  if (b.top < b.ground - 1e-6) return R::failure("The porch's top is under the ground");
  if (b.top > doorFoot + 1.0) return R::failure("The porch's top is over the door's foot");
  if (b.top - b.ground > 2000.0) return R::failure("A porch stands 2000 at most above the ground (a higher one is an outdoor stair)");
  std::tie(b.rise, b.treads) = stepsOf(b.top, b.ground, s.steps);
  const gp_Vec n(door->info.normal.X(), door->info.normal.Y(), 0);
  const gp_Vec along = gp_Vec(0, 0, 1).Crossed(n);
  const gp_Pnt c(door->info.center.X(), door->info.center.Y(), 0);
  b.frame = {gp_Pnt(c.X() + along.X() * s.shift, c.Y() + along.Y() * s.shift, 0), n, along};
  b.behind = door->info.depth / 2;
  b.canopy = onGround ? nullptr : canopyFor(document, s.host, door->info.id, s.canopy);
  if (!s.canopy.empty() && !b.canopy) return R::failure("'canopy' does not name a canopy");
  // Posts and wing walls: the shortcuts placed, each checked to stand on the porch.
  const double half = s.width / 2;
  b.u0 = -half;
  b.u1 = half;
  b.v1 = s.depth;
  const auto given = placePosts(s.posts, b.frame, -half, 0.0, half, s.depth, s.postSize, "", false);  // lane porch2
  if (!given) return R::failure(given.error());
  std::vector<PorchPost> posts;
  for (const PorchPost& p : *given) {
    if (!p.wall && p.along > 1e299) {  // front_corners
      posts.push_back({-half + s.postSize / 2, s.depth - s.postSize / 2, false});
      posts.push_back({half - s.postSize / 2, s.depth - s.postSize / 2, false});
    } else if (p.wall && std::abs(p.along) > 1e299) {
      posts.push_back({p.along < 0 ? -half + s.wallThickness / 2 : half - s.wallThickness / 2, s.depth, true});
    } else {
      posts.push_back(p);
    }
  }
  for (const PorchPost& p : posts)
    if (std::abs(p.along) > half + 1.0 || p.out <= 0.0 || p.out > s.depth + 1.0)
      return R::failure("A post or wing wall stands off the porch (along within its half width, out within its depth)");
  s.posts = posts;
  double head = b.top + 2400.0;
  if (b.canopy) {
    const json cj = json::parse(attributeOf(*b.canopy, "canopy"), nullptr, false);
    if (cj.is_object()) head = cj.value("top", head) - cj.value("thickness", 0.0);
  }
  // Lane porch2: with no canopy, under the house's roof: each post and wing wall up to the roof's underside over it.
  std::vector<double> heads(posts.size(), head);
  if (!b.canopy && !onGround) {
    const gp_Pnt mid = b.frame.at(0, s.depth / 2);
    std::string over;
    if (coverAbove(document, mid.X(), mid.Y(), b.top + 1.0, &over) && attributeOf(*document.find(over), "kind") == "roof") b.roof = over;
    for (std::size_t i = 0; i < posts.size(); ++i) {
      const gp_Pnt c = b.frame.at(posts[i].along, posts[i].wall ? posts[i].out / 2 : posts[i].out);
      std::string id;
      const auto z = coverAbove(document, c.X(), c.Y(), b.top + 100.0, &id);
      if (!z) return R::failure("Posts and wing walls stand under a canopy or the roof: make the canopy first (make_canopy), or put them under the roof");
      heads[i] = *z;
      if (attributeOf(*document.find(id), "kind") == "roof") b.roof = id;
    }
  }
  if (!s.roof.empty() && b.roof != s.roof) return R::failure("'roof' is not over the porch");
  if (head <= b.top + 100.0) return R::failure("The canopy is not over the porch's top");
  // The solid: the floor from the ground, the steps in front, the posts and walls up to the canopy.
  std::vector<TopoDS_Shape> parts;
  const double floorBottom = b.top - b.ground < 1.0 ? b.top - 1.0 : b.ground;  // a porch at the ground: a 1 mm board
  parts.push_back(prism(b.frame.rect(-half, 0, half, s.depth), floorBottom, b.top));
  for (int i = 1; i <= b.treads; ++i)
    parts.push_back(prism(b.frame.rect(-half, s.depth + (i - 1) * s.tread, half, s.depth + i * s.tread), b.ground, b.top - i * b.rise));
  for (std::size_t i = 0; i < posts.size(); ++i) {
    const PorchPost& p = posts[i];
    if (p.wall) parts.push_back(prism(b.frame.rect(p.along - s.wallThickness / 2, 0, p.along + s.wallThickness / 2, p.out), b.top, heads[i]));
    else parts.push_back(prism(b.frame.rect(p.along - s.postSize / 2, p.out - s.postSize / 2, p.along + s.postSize / 2, p.out + s.postSize / 2),
                               b.top, heads[i]));
  }
  for (const TopoDS_Shape& part : parts)
    if (part.IsNull()) return R::failure("The porch could not be built");
  if (parts.size() == 1) {
    b.solid = parts.front();
  } else {
    const auto all = geom::booleanCombine(geom::BooleanOp::Union, parts);
    if (!all) return R::failure("The porch could not be built: " + all.error());
    b.solid = all.value();
  }
  b.spec = s;
  return b;
}

std::string porchText(const Built& b) {
  const Bnd_Box box = geom::exactBounds(b.solid);
  json spec = specJson(b.spec);
  spec.erase("top");
  spec.erase("ground");
  if (b.spec.top) spec["top"] = *b.spec.top;
  if (b.spec.ground) spec["ground"] = *b.spec.ground;
  return json{{"spec", spec}, {"opening_id", b.door.info.id},
              {"face", {b.frame.face.X(), b.frame.face.Y()}}, {"out", {b.frame.out.X(), b.frame.out.Y()}}, {"behind", b.behind},
              {"top_z", b.top}, {"ground_z", b.ground}, {"rise", b.rise}, {"treads", b.treads}, {"fl", b.door.floorLevel},
              {"door_foot", b.door.info.bottom}, {"plan", {b.u0, b.v0, b.u1, b.v1}},  // lane porch2
              {"high", {b.highU, b.highV}}, {"low", {b.lowU, b.lowV}}, {"roof", b.roof},
              {"min", {box.CornerMin().X(), box.CornerMin().Y(), box.CornerMin().Z()}},
              {"max", {box.CornerMax().X(), box.CornerMax().Y(), box.CornerMax().Z()}}}
      .dump();
}
}  // namespace

namespace {
Result<ObjectId> addPorch(Modeler& m, const PorchSpec& spec, const Object* was) {
  using R = Result<ObjectId>;
  const auto b = build(m.document(), spec);
  if (!b) return R::failure(b.error());
  Object o;
  if (was) {
    o.attributes = was->attributes;  // what else was put on it (a tag, a material name) stays
    o.layer = was->layer;
    o.name = was->name;
    o.material = was->material;  // lane fuzz2: these and its group too
    o.color = was->color;
    o.visible = was->visible;
    if (!was->parent.empty() && m.document().find(was->parent)) {
      o.parent = was->parent;
      o.transform = m.document().parentTransform(*was).Inverted();
    }
  } else {
    o.name = m.freshName(!spec.name.empty() ? spec.name : spec.type == "ground" ? "外の段" : spec.type == "slope" ? "スロープ" : "ポーチ");
  }
  o.recipe.base = ImportedShape{b->solid, kKind};
  o.attributes["kind"] = kKind;
  o.attributes["host"] = b->spec.host;  // lane porch2: a slope's is its landing's
  o.attributes[kKind] = porchText(*b);
  return m.addMadeObject(std::move(o), "Porch");
}
}  // namespace

Result<ObjectId> makePorch(Modeler& m, const PorchSpec& spec) { return addPorch(m, spec, nullptr); }

Result<ObjectId> changePorch(Modeler& m, const ObjectId& id, const PorchSpec& spec) {
  using R = Result<ObjectId>;
  const Object* o = m.document().find(id);
  if (!o) return R::failure("Object not found");
  if (attributeOf(*o, "kind") != kKind) return R::failure("It is not a porch");
  if (o->locked) return R::failure("'" + o->name + "' is locked");
  if (const auto b = build(m.document(), spec); !b) return R::failure(b.error());
  const Object was = *o;
  const auto made = madeAgain(m, was, [&] { return addPorch(m, spec, &was); });
  if (!made) return R::failure(made.error());
  m.history().beginGroup("Change Porch");
  Command change;
  change.name = "Change Porch";
  change.deltas.push_back({id, was, *made, m.document().indexOf(id)});
  m.history().execute(std::move(change));
  // Lane porch2: the slopes going down from it, made again from the porch as it is now.
  std::vector<std::pair<ObjectId, PorchSpec>> slopes;
  for (const PorchInfo& p : porchesIn(m.document()))
    if (p.slope() && p.spec.landing == id) {
      PorchSpec again = p.spec;
      again.landing = id;
      again.top.reset();
      again.ground.reset();
      again.length = 0.0;  // the gradient kept
      slopes.emplace_back(p.id, again);
    }
  for (const auto& [slopeId, again] : slopes)
    if (const auto followed = changePorch(m, slopeId, again); !followed) {
      m.history().abortGroup();
      return R::failure("The slope going down from it cannot follow: " + followed.error());
    }
  m.history().endGroup();
  return id;
}

// ---- How they count ----

namespace {
// The porch's area frame: x along (from its middle), y out from the wall's centre line.
struct AreaFrame {
  gp_Pnt origin;  // on the wall's centre line
  gp_Vec out, along;
  gp_Pnt at(double x, double y) const { return gp_Pnt(origin.X() + along.X() * x + out.X() * y, origin.Y() + along.Y() * x + out.Y() * y, 0); }
  std::vector<gp_Pnt> rect(const PlanRect& r) const { return {at(r.x0, r.y0), at(r.x1, r.y0), at(r.x1, r.y1), at(r.x0, r.y1)}; }
  double x(const gp_Pnt& p) const { return gp_Vec(origin, gp_Pnt(p.X(), p.Y(), 0)).Dot(along); }
  double y(const gp_Pnt& p) const { return gp_Vec(origin, gp_Pnt(p.X(), p.Y(), 0)).Dot(out); }
};
// A canopy's plan in `f` (its sides and its front from the wall's centre line).
std::optional<PlanRect> canopyRect(const Document& document, const Object& canopy, const AreaFrame& f) {
  const json c = json::parse(attributeOf(canopy, "canopy"), nullptr, false);
  if (!c.is_object() || !c.contains("face") || !c.contains("out")) return std::nullopt;
  gp_Trsf world = document.worldTransform(canopy);
  gp_Pnt face(c.at("face")[0].get<double>(), c.at("face")[1].get<double>(), 0);
  face.Transform(world);
  gp_Vec out(c.at("out")[0].get<double>(), c.at("out")[1].get<double>(), 0);
  out.Transform(world);
  if (out.Magnitude() < 1e-9) return std::nullopt;
  out.Normalize();
  const gp_Vec along = gp_Vec(0, 0, 1).Crossed(out);
  const double half = c.value("width", 0.0) / 2, depth = c.value("depth", 0.0);
  const gp_Pnt a(face.X() - along.X() * half, face.Y() - along.Y() * half, 0);
  const gp_Pnt b(face.X() + along.X() * half + out.X() * depth, face.Y() + along.Y() * half + out.Y() * depth, 0);
  PlanRect r{std::min(f.x(a), f.x(b)), 0.0, std::max(f.x(a), f.x(b)), std::max(f.y(a), f.y(b))};
  return r;
}
// Whether each side of `r` is an end (not against the building).
std::pair<bool, bool> freeSides(const AreaFrame& f, const PlanRect& r, const PlanTest& inBuilding) {
  if (!inBuilding) return {true, true};
  const double y = std::min(r.y1 / 2, 300.0);
  const gp_Pnt left = f.at(r.x0 - 60.0, y), right = f.at(r.x1 + 60.0, y);
  return {!inBuilding(left.X(), left.Y()), !inBuilding(right.X(), right.Y())};
}
double cellsArea(const std::vector<PlanRect>& cells) {
  double a = 0;
  for (const PlanRect& c : cells) a += (c.x1 - c.x0) * (c.y1 - c.y0);
  return a;
}
}  // namespace

namespace {
// Lane sheeteyes2 (例題G・J): the wall's centre line behind a porch or a canopy, read where the building's plan begins (the lines the
// floor and building areas are counted by), probed in from its face at `at` (offsets along). The door's depth is the whole
// build-up's: half of it was 15.25 mm out from those lines, a gap between the house and the porch on the 求積図, and an eave
// of 995.5 written 980. Nothing when the plan cannot be read there.
std::optional<double> centreLineBehind(const gp_Pnt& face, const gp_Vec& out, const gp_Vec& along, const std::vector<double>& at, const PlanTest& inBuilding) {
  if (!inBuilding) return std::nullopt;
  for (const double u : at) {
    const auto in = [&](double d) { return inBuilding(face.X() + along.X() * u - out.X() * d, face.Y() + along.Y() * u - out.Y() * d); };
    if (in(0.0) || !in(1000.0)) continue;
    double a = 0.0, b = 1000.0;
    for (int k = 0; k < 30; ++k) {
      const double mid = (a + b) / 2;
      (in(mid) ? b : a) = mid;
    }
    if (b < 400.0) return std::round(b * 100) / 100;  // (further in: a notch of the plan, not this wall)
  }
  return std::nullopt;
}
}  // namespace

std::vector<std::vector<gp_Pnt>> canopyCounted(const Document& document, const Object& canopy, const PlanTest& inBuilding) {
  std::vector<std::vector<gp_Pnt>> out;
  const json c = json::parse(attributeOf(canopy, "canopy"), nullptr, false);
  if (!c.is_object() || !c.contains("face") || !c.contains("out")) return out;
  gp_Trsf world = document.worldTransform(canopy);
  gp_Pnt face(c.at("face")[0].get<double>(), c.at("face")[1].get<double>(), 0);
  face.Transform(world);
  gp_Vec n(c.at("out")[0].get<double>(), c.at("out")[1].get<double>(), 0);
  n.Transform(world);
  if (n.Magnitude() < 1e-9) return out;
  n.Normalize();
  const gp_Vec along = gp_Vec(0, 0, 1).Crossed(n);
  const double side = c.value("width", 0.0) / 4;
  const double behind = centreLineBehind(face, n, along, {0.0, side, -side}, inBuilding).value_or(c.value("behind", 0.0));
  AreaFrame f{gp_Pnt(face.X() - n.X() * behind, face.Y() - n.Y() * behind, 0), n, along};
  const auto r = canopyRect(document, canopy, f);
  if (!r) return out;
  const auto [leftFree, rightFree] = freeSides(f, *r, inBuilding);
  for (const PlanRect& cell : eavesCountedCells(*r, {}, leftFree, rightFree)) out.push_back(f.rect(cell));
  return out;
}

namespace {
// Lane porch2 (例題I 抜-7): porches and slopes under the house's own roof (no canopy). Those along one wall line are taken
// together: their posts (and wing walls) and the building's own walls standing out at their ends (a bathroom's wing) are
// lines from the wall's centre line out to them; two neighbouring lines, with the porches' plans spanning the whole gap
// between them, enclose what lies between (外壁又はこれに代わる柱の中心線, 令2条1項2号; 神奈川県取扱基準 図2-9). What
// lies beyond the posts is the roof's eaves (counted by the area table's roof part: 1 m back from its ends).
struct RoofPart {
  std::vector<std::vector<gp_Pnt>> parts;  // world plan polygons
  double mm2 = 0.0;
  int posts = 0, walls = 0;
};
std::map<std::string, RoofPart> underRoofCounts(const std::vector<PorchInfo>& all, const PlanTest& inBuilding) {
  std::map<std::string, RoofPart> out;
  struct Member {
    const PorchInfo* p;
    AreaFrame f;
  };
  std::vector<std::vector<Member>> groups;
  for (const PorchInfo& p : all) {
    if (p.roof.empty() || !p.canopy.empty() || (p.spec.type != "canopy" && p.spec.type != "slope")) continue;
    // The wall's centre line: where the building's plan begins, probed in from the porch's face (the door's depth is not
    // always the wall's thickness); the porch's own `behind` when the plan cannot be read there.
    double behind = p.behind;
    const gp_Vec n(p.out);
    const Frame pf{p.face, n, gp_Vec(p.along)};
    // Probed where it meets the wall: a slope at its high end (by its landing), else its middle, else near its ends.
    const double step = std::min(50.0, (p.u1 - p.u0) / 4);
    std::vector<double> at;
    if (p.slope()) at.push_back(p.highU + (p.highU <= p.u0 + 1.0 ? step : -step));
    for (const double u : {(p.u0 + p.u1) / 2, p.u0 + step, p.u1 - step}) at.push_back(u);
    for (const double mu : at) {
      const auto in = [&](double d) {
        const gp_Pnt q = pf.at(mu, -d);
        return inBuilding && inBuilding(q.X(), q.Y());
      };
      if (!inBuilding || in(0.0) || !in(1000.0)) continue;
      double a = 0.0, b = 1000.0;
      for (int k = 0; k < 30; ++k) {
        const double mid = (a + b) / 2;
        (in(mid) ? b : a) = mid;
      }
      behind = std::round(b * 100) / 100;
      break;
    }
    const Member m{&p, {gp_Pnt(p.face.X() - p.out.X() * behind, p.face.Y() - p.out.Y() * behind, 0), gp_Vec(p.out), gp_Vec(p.along)}};
    bool placed = false;
    for (auto& g : groups) {
      const AreaFrame& f0 = g.front().f;
      if (f0.out.Dot(m.f.out) > 1 - 1e-6 && std::abs(f0.y(m.f.origin)) < 1.0) {
        g.push_back(m);
        placed = true;
        break;
      }
    }
    if (!placed) groups.push_back({m});
  }
  for (const auto& g : groups) {
    const AreaFrame& f0 = g.front().f;
    struct Line { double x, y; int owner; bool wall; };
    std::vector<Line> lines;
    std::vector<std::pair<double, double>> spans;  // the members' plans along the wall (x0, x1)
    for (std::size_t i = 0; i < g.size(); ++i) {
      const PorchInfo& p = *g[i].p;
      const Frame f{p.face, gp_Vec(p.out), gp_Vec(p.along)};
      const double a = f0.x(f.at(p.u0, 0)), b = f0.x(f.at(p.u1, 0));
      spans.emplace_back(std::min(a, b), std::max(a, b));
      for (const PorchPost& q : p.spec.posts) {
        const gp_Pnt w = f.at(q.along, q.out);
        lines.push_back({f0.x(w), f0.y(w), static_cast<int>(i), q.wall});
      }
    }
    if (lines.empty()) continue;
    // The building's walls standing out at the ends (probed just out from the wall line).
    if (inBuilding) {
      double lo = 1e300, hi = -1e300, spanLo = 1e300, spanHi = -1e300;
      for (const Line& l : lines) lo = std::min(lo, l.x), hi = std::max(hi, l.x);
      for (const auto& [a, b] : spans) spanLo = std::min(spanLo, a), spanHi = std::max(spanHi, b);
      const double probeY = 60.0;
      const auto inside = [&](double x, double y) {
        const gp_Pnt w = f0.at(x, y);
        return inBuilding(w.X(), w.Y());
      };
      for (const int dir : {1, -1}) {
        const double from = dir > 0 ? hi + 1.0 : lo - 1.0, to = dir > 0 ? spanHi + 300.0 : spanLo - 300.0;
        double prev = from;
        for (double x = from; dir > 0 ? x <= to : x >= to; x += dir * 10.0) {
          if (!inside(x, probeY)) {
            prev = x;
            continue;
          }
          double a = prev, b = x;  // a outside, b inside
          for (int k = 0; k < 20; ++k) {
            const double m = (a + b) / 2;
            (inside(m, probeY) ? b : a) = m;
          }
          const double edge = std::round(b);
          double y0 = probeY, y1 = 20000.0;  // y0 inside, y1 outside
          if (inside(edge + dir * 30.0, y1)) break;
          for (int k = 0; k < 30; ++k) {
            const double m = (y0 + y1) / 2;
            (inside(edge + dir * 30.0, m) ? y0 : y1) = m;
          }
          lines.push_back({edge, std::round(y0), -1, true});
          break;
        }
      }
    }
    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.x < b.x; });
    const auto spanned = [&](double a, double b) {
      // [a, b] is covered by the members' spans joined (1 mm tolerance)
      std::vector<std::pair<double, double>> sorted = spans;
      std::sort(sorted.begin(), sorted.end());
      double reach = a;
      for (const auto& [x0, x1] : sorted)
        if (x0 <= reach + 1.0) reach = std::max(reach, x1);
      return reach >= b - 1.0;
    };
    for (std::size_t i = 0; i + 1 < lines.size(); ++i) {
      const Line &a = lines[i], &b = lines[i + 1];
      if (b.x - a.x < 1.0 || !spanned(a.x, b.x)) continue;
      const double mid = (a.x + b.x) / 2;
      int owner = 0;
      for (std::size_t k = 0; k < g.size(); ++k)
        if (mid >= spans[k].first - 1.0 && mid <= spans[k].second + 1.0) {
          owner = static_cast<int>(k);
          break;
        }
      RoofPart& part = out[g[static_cast<std::size_t>(owner)].p->id];
      part.parts.push_back({f0.at(a.x, 0), f0.at(b.x, 0), f0.at(b.x, b.y), f0.at(a.x, a.y)});
      part.mm2 += (b.x - a.x) * (a.y + b.y) / 2;
    }
    for (std::size_t i = 0; i < g.size(); ++i) {
      RoofPart& part = out[g[i].p->id];
      for (const PorchPost& q : g[i].p->spec.posts) (q.wall ? part.walls : part.posts) += 1;
    }
  }
  return out;
}
}  // namespace

std::vector<PorchCount> porchCounts(const Document& document, const PlanTest& inBuilding) {
  std::vector<PorchCount> out;
  const std::vector<PorchInfo> all = porchesIn(document);
  const auto underRoof = underRoofCounts(all, inBuilding);  // lane porch2
  for (PorchInfo p : all) {
    if (p.spec.type == "canopy" && !p.canopy.empty())  // lane sheeteyes2
      if (const auto line = centreLineBehind(p.face, gp_Vec(p.out), gp_Vec(p.along), {0.0, p.spec.width / 4, -p.spec.width / 4}, inBuilding)) p.behind = *line;
    PorchCount c;
    c.id = p.id;
    c.name = p.name;
    c.type = p.spec.type;
    c.behind = p.behind;
    const AreaFrame f{gp_Pnt(p.face.X() - p.out.X() * p.behind, p.face.Y() - p.out.Y() * p.behind, 0), gp_Vec(p.out), gp_Vec(p.along)};
    const double half = p.spec.width / 2, reach = p.behind + p.spec.depth;
    const Object* canopy = p.canopy.empty() ? nullptr : document.find(p.canopy);
    const PlanRect whole{-half, 0.0, half, reach};
    const auto addRect = [&](std::vector<std::vector<gp_Pnt>>& to, const PlanRect& r) { to.push_back(f.rect(r)); };
    if (p.spec.type == "recessed") {
      const double b = p.spec.recessWidth > 0 ? p.spec.recessWidth : p.spec.width;
      const double a = p.spec.recessDepth > 0 ? p.spec.recessDepth : reach;
      const PlanRect inside{-b / 2, 0.0, b / 2, a};
      addRect(c.building, inside);
      c.buildingMm2 = a * b;
      c.buildingText = "寄り付き型：外壁等中心線で囲まれた部分に含む（" + kanagawa(document) + " p48 図2-7）。奥行 a " + mm(a) +
                       "（壁芯から）× 間口 b " + mm(b) + " = " + m2(a * b) + "。";
      if (p.spec.enclosed) {
        c.floorMm2 = a * b;
        addRect(c.floorParts, inside);
        c.floorText = "床面積に入れる " + m2(c.floorMm2) + "：シャッター・扉・囲い等を常設して閉鎖的に区画（屋内的用途。" +
                      kanagawa(document) + " p12 (2)、住指発第115号 1(2)）。";
      } else if (a > b + 0.5) {
        c.floorMm2 = (a - b) * b;
        addRect(c.floorParts, {-b / 2, 0.0, b / 2, a - b});
        c.floorText = "一部を床面積に入れる " + m2(c.floorMm2) + "：寄り付き型で奥行 a " + mm(a) + " が間口 b " + mm(b) +
                      " を超える部分 c × b = " + mm(a - b) + " × " + mm(b) + "（概ね a：b ＝ 1：1 を超える部分。" + kanagawa(document) +
                      " p12 (3) 図1-10）。";
        c.lookAt.push_back("寄り付き型の「概ね a：b ＝ 1：1」の取り方（奥行・間口をどこから測るか）を確認検査機関に確かめる。");
      } else {
        c.floorText = "床面積に入れない：寄り付き型で奥行 a " + mm(a) + " が間口 b " + mm(b) + " 以下（" + kanagawa(document) +
                      " p12 (3) 図1-10。原則として床面積に算入しない：住指発第115号 1(2)）。";
      }
      if (canopy) c.canopy = canopy->id;  // within the walls' lines: its own count left out
    } else if (p.spec.type == "slope" || (p.spec.type == "canopy" && !canopy && !p.roof.empty() && !p.spec.enclosed)) {
      // Lane porch2: a slope, or a porch under the house's roof.
      const bool slope = p.spec.type == "slope";
      if (p.roof.empty()) {
        c.floorText = std::string("数えない：") + kGroundText + "（スロープの上に屋根・庇が無い）。配置図に描く。";
        c.buildingText = c.floorText;
      } else {
        c.floorText = std::string("床面積に入れない：") +
                      (slope ? "屋外のスロープは屋内的用途に供しない部分として、ポーチと同じく数えない（住指発第115号 1(2) のポーチの扱いに準じた読み。"
                               "スロープを名指しした項目は読んだ資料に無い）。"
                             : "ポーチは原則として床面積に算入しない（住指発第115号 1(2)、" + kanagawa(document) + " p11〜12）。");
        if (slope) c.lookAt.push_back("屋根の下のスロープを床面積に入れない扱いを確認検査機関に確かめる。");
        const auto it = underRoof.find(p.id);
        const RoofPart none;
        const RoofPart& r = it == underRoof.end() ? none : it->second;
        for (const auto& part : r.parts) c.building.push_back(part);
        c.buildingMm2 = r.mm2;
        if (r.mm2 > 0.0) {
          std::string what;
          if (r.posts) what += "柱 " + std::to_string(r.posts) + " 本";
          if (r.walls) what += std::string(what.empty() ? "" : "・") + "袖壁 " + std::to_string(r.walls) + " 枚";
          c.buildingText = "主屋の屋根の下" + (what.empty() ? std::string() : "、" + what) +
                           "：柱（袖壁・建物の壁）の中心線と外壁の中心線で囲まれた部分 " + m2(r.mm2) +
                           "（令2条1項2号「外壁又はこれに代わる柱の中心線」、" + kanagawa(document) + " p49 図2-9 の考え方）。" +
                           "柱の外の軒の出は屋根の軒として数える（端から 1 m 後退。面積の表の屋根の分）。";
          c.lookAt.push_back("屋根の下の柱で囲まれた部分の取り方（同じ壁の並びのポーチ・スロープの柱を結ぶ線）を確認検査機関に確かめる。");
        } else {
          c.buildingText = std::string("主屋の屋根の下（柱で囲まれた部分は無い") +
                           (r.posts ? "：柱を結ぶ線の間に、ポーチ・スロープが続いていない" : "") +
                           "）：屋根の端から 1 m 後退した線の内側は、屋根の軒の出として面積の表で数える（令2条1項2号）。";
        }
      }
    } else if (p.spec.type == "ground" || (!canopy && !p.spec.enclosed)) {
      c.floorText = std::string("数えない：") + kGroundText + "。配置図に描く。";
      c.buildingText = c.floorText;
      if (p.spec.type != "ground") c.floorText += "（ポーチの上に庇が無い）";
    } else {
      // ひさし型: the canopy's ends 1 m back, the posts' centre lines as walls (図2-8・2-9).
      if (canopy) {
        c.canopy = canopy->id;
        if (const auto r = canopyRect(document, *canopy, f)) {
          std::vector<std::pair<double, double>> lines;
          int posts = 0, walls = 0;
          for (const PorchPost& q : p.spec.posts) {
            lines.emplace_back(q.along, p.behind + q.out);
            (q.wall ? walls : posts) += 1;
          }
          const auto [leftFree, rightFree] = freeSides(f, *r, inBuilding);
          const auto cells = eavesCountedCells(*r, lines, leftFree, rightFree);
          for (const PlanRect& cell : cells) addRect(c.building, cell);
          c.buildingMm2 = cellsArea(cells);
          const std::string sizes = "庇 " + mm(r->x1 - r->x0) + " × 出 " + mm(r->y1) + "（壁芯から）";
          if (lines.empty()) {
            c.buildingText = sizes + "：庇の端から水平距離 1 m 後退した線の内側" +
                             (c.buildingMm2 > 0 ? " " + m2(c.buildingMm2) : std::string("は無い（入れない）")) +
                             "（令2条1項2号、" + kanagawa(document) + " p48 図2-8）。";
          } else {
            std::string what;
            if (posts) what += "柱 " + std::to_string(posts) + " 本";
            if (walls) what += std::string(what.empty() ? "" : "・") + "袖壁 " + std::to_string(walls) + " 枚";
            c.buildingText = sizes + "、" + what + "：柱（袖壁）を外壁に代わる柱とし、その中心線で囲まれた部分と、庇の端から 1 m 後退した線" +
                             "（柱の外の出が 1 m 未満の辺は柱の中心線）の内側 " + m2(c.buildingMm2) + "（" + kanagawa(document) + " p49 図2-9）。";
          }
          if (!leftFree || !rightFree) c.buildingText += "庇の" + std::string(!leftFree && !rightFree ? "両側" : !leftFree ? "左" : "右") +
                                                         "は建物の壁に付くので、そこからは後退しない。";
        } else {
          c.buildingText = "庇の寸法を読めません（形を直接変えた庇）：建築面積は未評価。";
          c.lookAt.push_back("庇の寸法を読めない：庇を作り直す。");
        }
      }
      if (p.spec.enclosed) {
        c.floorMm2 = (2 * half) * reach;
        addRect(c.floorParts, whole);
        addRect(c.building, whole);
        c.buildingMm2 = std::max(c.buildingMm2, c.floorMm2);
        c.floorText = "床面積に入れる " + m2(c.floorMm2) + "：シャッター・扉・囲い等を常設して閉鎖的に区画（屋内的用途。" +
                      kanagawa(document) + " p12 (2)、住指発第115号 1(2)）。";
        c.buildingText += "囲いの中（壁芯から " + mm(reach) + "）も入れる。";
        c.lookAt.push_back("囲い・扉を常設したポーチの建築面積の取り方（囲いの中心線まで）を確認検査機関に確かめる。");
      } else {
        c.floorText = "床面積に入れない：ポーチは原則として床面積に算入しない（住指発第115号 1(2)、" + kanagawa(document) +
                      " p11〜12）。通常の出入りに必要な大きさを超える時などは、玄関・道路との位置関係・機能・用途を総合して判断（同 p12 (3)）。";
      }
    }
    for (const std::string& problem : p.problems) c.lookAt.push_back(problem);
    out.push_back(std::move(c));
  }
  return out;
}

// ---- The permit stages ----

namespace {
std::string porchSummary(const PorchInfo& p) {
  if (p.slope()) {  // lane porch2
    const double rise = p.topZ - p.groundZ;
    std::string s = "スロープ　幅 " + mm(p.spec.width) + " × 長さ " + mm(p.spec.length) + "　勾配 " + gradientText(p.spec.gradient) +
                    "（高低差 " + mm(rise) + "：" + porchLevelText(p.topZ, p.glZ, "GL") + " から " + (std::abs(p.groundZ - p.glZ) >= 1.0 ? porchLevelText(p.groundZ, p.glZ, "GL") : std::string("GL")) + " へ）　" + p.spec.finish;
    const std::string rails = p.spec.rails == "none" ? "なし" : p.spec.rails == "both" ? "両側" : p.spec.rails == "outer" ? "外側"
                              : p.spec.rails == "wall" ? "壁側" : p.spec.rails == "left" ? "左" : "右";
    s += "\n手摺 " + rails + (p.spec.rails == "none" ? "" : "（高さ " + mm(p.spec.railHeight) + "）");
    if (!p.spec.posts.empty()) s += "\n柱 " + std::to_string(p.spec.posts.size()) + " 本（" + mm(p.spec.postSize) + " 角）";
    s += p.roof.empty() ? "\n屋根なし" : "\n主屋の屋根の下";
    return s;
  }
  std::string s = typeLabel(p.spec.type) + "　" + mm(p.spec.width) + " × " + mm(p.spec.depth) + "　" +
                  porchHeightWords(p) + "（" + porchLevelText(p.topZ, p.floorLevel, "FL") + "）　" + p.spec.finish;
  if (p.spec.steps > 0) s += "\n段 " + std::to_string(p.spec.steps) + "（蹴上 " + mm(p.rise) + "・踏面 " + mm(p.spec.tread) + "）";
  else if (p.topZ - p.groundZ > 300.0)  // lane houses3 (家 D-5): 1,310 mm is no one step: steps, or the stair beside it
    s += "\n段なし（" + porchFootWords(p) + "から " + mm(p.topZ - p.groundZ) + " 上：段か外の階段で上がる）";
  else if (p.topZ - p.groundZ > 1.0) s += "\n段なし（" + porchFootWords(p) + "から " + mm(p.topZ - p.groundZ) + " を 1 段で上がる）";
  int posts = 0, walls = 0;
  for (const PorchPost& q : p.spec.posts) (q.wall ? walls : posts) += 1;
  if (posts) s += "\n柱 " + std::to_string(posts) + " 本（" + mm(p.spec.postSize) + " 角）";
  if (walls) s += "\n袖壁 " + std::to_string(walls) + " 枚（厚さ " + mm(p.spec.wallThickness) + "）";
  if (p.spec.enclosed) s += "\n囲い・扉を常設";
  if (p.spec.type != "ground") s += !p.canopy.empty() ? "\n庇あり" : !p.roof.empty() ? "\n主屋の屋根の下" : "\n庇なし";
  return s;
}
std::string rowName(const PorchInfo& p) { return p.name; }
}  // namespace

std::vector<PermitCheck> porchSiteChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto all = porchesIn(document);
  if (all.empty()) {
    out.push_back({"ポーチ・外の段", "入力なし",
                   "玄関の扉を選んでプロパティの「ポーチを付ける...」、勝手口の扉なら「段を付ける...」で足します（AI：make_porch）。"
                   "スロープはポーチを選んで「スロープを付ける...」（AI：make_slope）。"
                   "配置図に輪郭と GL からの高さ、平面図に段と上がりが出ます。",
                   {}});
    return out;
  }
  for (const PorchInfo& p : all) {
    std::string details = porchSummary(p) + "\n配置図：輪郭（上面の投影）と高さ " + porchLevelText(p.topZ, p.glZ, "GL") + " を描く。";
    if (p.spec.type == "ground" || (p.canopy.empty() && p.roof.empty())) details += std::string("\n") + kGroundText + "。";
    for (const std::string& problem : p.problems) details += "\n" + problem;
    out.push_back({rowName(p), p.problems.empty() ? "入力済み" : "要確認", details, {p.id}, !p.problems.empty()});
  }
  return out;
}

std::vector<PermitCheck> porchFloorChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const AreaTable::PorchArea& c : areaTable(document).porchAreas) {
    std::string details = c.floorText;
    if (!c.level.empty()) details += "\n" + c.level + " の床面積に足した（面積の表・床面積求積図）。";
    for (const std::string& l : c.lookAt) details += "\n見る事：" + l;
    const std::string state = c.floorText.rfind("数えない", 0) == 0 ? "数えない"
                              : c.floorMm2 <= 0.0                  ? "入れない"
                              : c.floorText.rfind("一部", 0) == 0   ? "一部入れる"
                                                                   : "入れる";
    out.push_back({c.name + " の床面積", state, details, {c.id}});
  }
  return out;
}

std::vector<PermitCheck> porchRoofChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const AreaTable::PorchArea& c : areaTable(document).porchAreas) {
    std::string details = c.buildingText;
    if (details.empty()) details = "庇も囲いも無い：建築面積に入れない。";
    const std::string state = c.buildingText.rfind("数えない", 0) == 0 ? "数えない" : c.buildingMm2 > 0.0 ? "入れる" : "入れない";
    details += "\n面積の表の建築面積はこの範囲を足した値（庇の分は重ねて数えない）。";
    out.push_back({c.name + " の建築面積", state, details, {c.id}});
  }
  return out;
}

std::vector<PermitCheck> porchElevationChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const PorchInfo& p : porchesIn(document)) {
    std::string details = "立面・断面に、ポーチの床（" + porchLevelText(p.topZ, p.glZ, "GL") + "）と段がそのまま出ます。";
    if (!p.spec.posts.empty())
      details += std::string(p.roof.empty() || !p.canopy.empty() ? "\n柱・袖壁も庇の下まで出ます。" : "\n柱・袖壁も主屋の屋根の下面まで出ます。") + "\n見る事：外壁の後退距離（法54条）のある敷地では、柱・袖壁の位置を後退線と照らす"
                 "（横浜市の取扱基準 5-6 は屋外階段・バルコニー等の外面を外壁の面とみなす。ポーチを名指しした項目は無い。"
                 "3 m 以下の緩和は令135条の22 第1号）。工程 10「外壁の後退距離（法54条）」の行で、柱・袖壁の面から境界線までを測って照らしている。";
    if (p.slope())  // lane porch2
      details = "立面・断面に、スロープ（" + porchLevelText(p.topZ, p.glZ, "GL") + " から " + porchFootWords(p) + "へ " + gradientText(p.spec.gradient) +
                "）と手摺・柱がそのまま出ます（柱は屋根の下面まで）。法令との照らし合わせは「" + p.name + "（法令）」の行。";
    else if (p.spec.steps > 0 || p.topZ - p.groundZ > 1.0)
      details += "\n段の蹴上・踏面は描くための値で、法令の値と照らしていない（屋外の段が令23条の表の対象かは読んでいない）。";
    out.push_back({p.name + "（立面）", "参考", details, {p.id}});
  }
  for (PermitCheck& c : slopeLawChecks(document)) out.push_back(std::move(c));  // lane porch2
  return out;
}

// Lane porch2: the slope against the law. Read on e-Gov (法令 API) 2026-12-09: 建築基準法施行令 (令和8年11月20日政令第355号
// までの改正) 第23条・第25条・第26条; 高齢者、障害者等の移動等の円滑化の促進に関する法律施行令 (令和6年政令第221号までの改正)
// 第5条・第9条・第13条・第19条2項四号. The region's 福祉のまちづくり条例: its data's "welfare_slope" when it has one.
std::vector<PermitCheck> slopeLawChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const Region* region = regionOf(document);
  for (const PorchInfo& p : porchesIn(document)) {
    if (!p.slope()) continue;
    const double rise = p.topZ - p.groundZ, n = p.spec.gradient;
    bool bad = false, unsure = false;
    std::string d = "勾配 " + gradientText(n) + "（高低差 " + mm(rise) + "・長さ " + mm(p.spec.length) + "）、幅 " + mm(p.spec.width) + "。";
    // 令26条1項一号: 1/8 以下.
    const bool gentle = n >= 8.0 - 1e-9;
    bad |= !gentle;
    d += "\n令26条1項一号（階段に代わる傾斜路の勾配は 1/8 を超えない）：" + gradientText(n) + " → " + (gentle ? "規定内" : "規定外");
    d += "\n令26条1項二号（表面は粗面とし、又はすべりにくい材料で仕上げる）：";
    if (p.spec.nonSlip == 1) d += "粗面・滑りにくい仕上げ（入力）→ 規定内（仕上げ " + p.spec.finish + "）";
    else if (p.spec.nonSlip == 0) d += "粗面でない（入力）→ 規定外", bad = true;
    else d += "未入力（スロープを直すで「粗面・滑りにくい」を選ぶ）", unsure = true;
    // 令26条2項 → 23条1項ただし書 (屋外の階段の幅 60 cm 以上), 同条3項 (手すり等の幅 10 cm まではないものとみなす).
    const bool wide = p.spec.width >= 600.0 - 1e-6;
    bad |= !wide;
    d += "\n令26条2項→令23条1項ただし書（屋外の階段の幅は 60 cm 以上。手すり等は幅 10 cm まで無いものとみなす：同条3項）：幅 " +
         mm(p.spec.width) + " → " + (wide ? "規定内" : "規定外");
    // 令26条2項 → 25条 (手すり; 高さ 1 m 以下の部分には適用しない: 同条4項).
    if (rise <= 1000.0 + 1e-6) {
      d += "\n令26条2項→令25条（手すり・側壁）：高低差 " + mm(rise) + " は 1 m 以下で、同条4項により適用しない";
    } else if (p.spec.rails == "none") {
      d += "\n令26条2項→令25条1項（手すりを設ける）：手摺なし → 規定外", bad = true;
    } else {
      d += "\n令26条2項→令25条1項（手すりを設ける）：手摺あり → 規定内。手すりの無い側の側壁（同条2項）は図で確かめる";
      if (p.spec.rails != "both") unsure = true;
    }
    d += "\n見る事：建物の外のスロープが令26条の「階段に代わる傾斜路」に当たるかは確認検査機関に確かめる（屋外のスロープを名指しした項目は読んだ資料に無い）。";
    // バリアフリー法: the duty and the reference values.
    const bool ref = n >= 12.0 - 1e-9 || (rise <= 160.0 + 1e-6 && n >= 8.0 - 1e-9);
    d += "\nバリアフリー法（高齢者、障害者等の移動等の円滑化の促進に関する法律）：基準への適合の義務は特別特定建築物（施行令5条。"
         "一戸建ての住宅・共同住宅は入らない）の床面積 2,000 m² 以上（同9条）。参考の値（移動等円滑化経路の傾斜路、同19条2項四号）："
         "幅 120 cm 以上（段に併設 90 cm）・勾配 1/12 以下（高さ 16 cm 以下は 1/8）・高さ 75 cm 以内ごとに踏幅 150 cm 以上の踊場、"
         "勾配 1/12 を超えるか高さ 16 cm を超える所に手すり（同13条一号）。このスロープ：勾配は参考の値に" + std::string(ref ? "合う" : "合わない") +
         "、幅は" + (p.spec.width >= 1200.0 - 1e-6 ? "合う" : "合わない（参考）") + "。";
    // The region's 福祉のまちづくり条例.
    const std::string place = region ? region->name : std::string("この敷地の地域");
    const nlohmann::json own = region && region->raw.count("welfare_slope")
                                   ? nlohmann::json::parse(region->raw.at("welfare_slope"), nullptr, false)
                                   : nlohmann::json();
    if (own.is_object() && own.contains("source")) {
      const nlohmann::json& src = own.at("source");
      d += "\n" + own.value("title", std::string("福祉のまちづくり条例")) + "（" + src.value("citation", src.value("title", std::string())) + "）：" +
           own.value("applies", std::string("対象の建物は地域のデータの注による"));
      if (own.contains("max_gradient") && own.at("max_gradient").is_number()) {
        const double limit = own.at("max_gradient").get<double>();
        d += "。勾配 " + gradientText(limit) + " 以下 → " + (n >= limit - 1e-9 ? "合う" : "合わない");
      }
      if (own.contains("min_width_mm") && own.at("min_width_mm").is_number())
        d += "。幅 " + mm(own.at("min_width_mm").get<double>()) + " 以上 → " + (p.spec.width >= own.at("min_width_mm").get<double>() - 1e-6 ? "合う" : "合わない");
      if (own.contains("note") && own.at("note").is_string()) d += "（" + own.at("note").get<std::string>() + "）";
    } else {
      d += "\n福祉のまちづくり条例（傾斜路の整備基準）：" + place + "の値は地域のデータに無く、未確認（条例・規則の本文を読んでいない）。"
           "公営住宅・共同住宅など条例の対象の建物では、整備基準を確かめる。";
      unsure = true;
    }
    d += "\n出典：e-Gov 法令検索 で 2026-12-09 に読んだ版（建築基準法施行令：令和8年政令第355号までの改正。バリアフリー法施行令：令和6年政令第221号までの改正）。";
    out.push_back({p.name + "（法令）", bad ? "規定外" : unsure ? "要確認" : "規定内", d, {p.id}, bad});
  }
  return out;
}

std::string porchesJson(const Document& document) {
  json list = json::array();
  const auto counts = areaTable(document).porchAreas;
  for (const PorchInfo& p : porchesIn(document)) {
    json posts = json::array();
    for (const PorchPost& q : p.spec.posts) posts.push_back({{"along", q.along}, {"out", q.out}, {"wall", q.wall}});
    json one{{"id", p.id}, {"name", p.name}, {"type", p.spec.type}, {"type_label", typeLabel(p.spec.type)}, {"host", p.spec.host},
             {"opening", p.spec.opening}, {"width", p.spec.width}, {"depth", p.spec.depth}, {"shift", p.spec.shift},
             {"behind", p.behind}, {"top_z", p.topZ}, {"ground_z", p.groundZ}, {"gl_offset", p.topZ - p.glZ}, {"above_ground", p.topZ - p.groundZ}, {"fl_offset", p.topZ - p.floorLevel},
             {"steps", p.spec.steps}, {"rise", p.rise}, {"tread", p.spec.tread}, {"posts", posts}, {"post_size", p.spec.postSize},
             {"wall_thickness", p.spec.wallThickness}, {"enclosed", p.spec.enclosed},
             {"recess", {{"width", p.spec.recessWidth}, {"depth", p.spec.recessDepth}}}, {"canopy", p.canopy},
             {"finish", p.spec.finish}, {"problems", p.problems}, {"roof", p.roof},
             {"plan_in_frame", {p.u0, p.v0, p.u1, p.v1}}, {"face", {p.face.X(), p.face.Y()}}, {"out", {p.out.X(), p.out.Y()}}};
    {  // lane porch2: its plan's corners (world x, y)
      const Frame f{p.face, gp_Vec(p.out), gp_Vec(p.along)};
      json corners = json::array();
      for (const gp_Pnt& q : f.rect(p.u0, p.v0, p.u1, p.v1)) corners.push_back({std::round(q.X() * 10) / 10, std::round(q.Y() * 10) / 10});
      one["outline"] = corners;
    }
    if (p.slope()) {  // lane porch2
      one["landing"] = p.spec.landing;
      one["side"] = p.spec.side;
      one["length"] = p.spec.length;
      one["gradient"] = gradientText(p.spec.gradient);
      one["gradient_n"] = p.spec.gradient;
      one["rise"] = p.topZ - p.groundZ;
      one["rails"] = p.spec.rails;
      one["rail_height"] = p.spec.railHeight;
      one["non_slip"] = p.spec.nonSlip < 0 ? json() : json(p.spec.nonSlip == 1);
      one["offset"] = p.spec.offset;
    }
    for (const AreaTable::PorchArea& c : counts)
      if (c.id == p.id) {
        one["floor_area"] = {{"counted_m2", c.floorMm2 / 1e6}, {"text", c.floorText}};
        one["building_area"] = {{"counted_m2", c.buildingMm2 / 1e6}, {"text", c.buildingText}};
        one["look_at"] = c.lookAt;
        if (c.behind > 0) one["behind"] = c.behind;  // lane sheeteyes2: as the areas are counted
      }
    list.push_back(std::move(one));
  }
  return json{{"porches", list},
              {"text", list.empty() ? "ポーチ・外の段・スロープはありません（make_porch・make_slope で足します）。"
                                    : "面積は面積の表（area_table）と工程 3・6 の行に入っています。根拠：" + kanagawa(document) +
                                          "、住指発第115号 1(2)、令2条1項2号。"}}
      .dump();
}

// ---- The drawings ----

std::vector<draw::Item> porchItems(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                   std::vector<draw::View::BracingMark>& marks) {
  std::vector<draw::Item> out;
  const bool site = spec.kind == draw::ViewKind::SitePlan;
  const bool plan = spec.kind == draw::ViewKind::Plan && storeyPlan(spec) && spec.bracingFloor.empty() && !spec.insulation;
  if (!site && !plan) return out;
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt l = p.Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  const double cutZ = spec.frame.Location().Z();
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  for (const PorchInfo& p : porchesIn(document)) {
    if (!document.isVisible(p.id)) continue;
    if (plan) {
      // The plan of the storey it is under: cut over its top, under the next storey's floor.
      double next = 1e300;
      for (const FloorLevel& l : document.settings().levels)
        if (!isGroundLevelName(l.name) && l.elevation > p.floorLevel + 1.0) next = std::min(next, l.elevation);
      if (cutZ <= p.topZ || cutZ >= next - 1.0) continue;
    }
    const Frame f{p.face, gp_Vec(p.out), gp_Vec(p.along)};
    if (p.slope()) {  // lane porch2
      double su0 = 1e300, sv0 = 1e300, su1 = -1e300, sv1 = -1e300;
      for (const gp_Pnt& q : f.rect(p.u0, p.v0, p.u1, p.v1)) {
        const gp_Pnt2d a = uv(gp_Pnt(q.X(), q.Y(), p.topZ));
        su0 = std::min(su0, a.X());
        sv0 = std::min(sv0, a.Y());
        su1 = std::max(su1, a.X());
        sv1 = std::max(sv1, a.Y());
      }
      std::string words = "スロープ";
      if (!site) words += " " + gradientText(p.spec.gradient) + (p.spec.rails == "none" ? std::string() : "（手摺）");
      const gp_Pnt mid = f.at((p.u0 + p.u1) / 2, (p.v0 + p.v1) / 2);
      draw::View::BracingMark m{uv(gp_Pnt(mid.X(), mid.Y(), p.topZ)), words, 2.5};
      m.beside = true;
      m.lo = gp_Pnt2d(su0, sv0);
      m.hi = gp_Pnt2d(su1, sv1);
      marks.push_back(m);
      if (plan) {  // the way up: from the low end towards the landing, 上 at its tail
        const gp_Vec runDir(f.at(p.lowU, p.lowV), f.at(p.highU, p.highV));
        const double run = runDir.Magnitude();
        if (run > 1.0) {
          const gp_Vec unit = runDir / run;
          const gp_Pnt low = f.at(p.lowU, p.lowV), high = f.at(p.highU, p.highV);
          const gp_Pnt a(low.X() + unit.X() * std::min(300.0, run * 0.15), low.Y() + unit.Y() * std::min(300.0, run * 0.15), 0);
          const gp_Pnt b(high.X() - unit.X() * std::min(300.0, run * 0.15), high.Y() - unit.Y() * std::min(300.0, run * 0.15), 0);
          const gp_Pnt2d pa = uv(gp_Pnt(a.X(), a.Y(), p.topZ)), pb = uv(gp_Pnt(b.X(), b.Y(), p.topZ));
          draw::Item line;
          line.kind = draw::Item::Kind::Line;
          line.pen = draw::Pen::Visible;
          line.points = {pa, pb};
          out.push_back(line);
          const gp_Vec2d d = gp_Vec2d(pb, pa).Normalized() * (1.5 * sp);
          for (const double turn : {0.45, -0.45}) {
            draw::Item head;
            head.kind = draw::Item::Kind::Line;
            head.pen = draw::Pen::Visible;
            head.points = {pb, pb.Translated(d.Rotated(turn))};
            out.push_back(head);
          }
          marks.push_back({pa.Translated(d), "上", 2.5, true});
        }
      }
      continue;
    }
    const double half = p.spec.width / 2, depth = p.spec.depth;
    const int treads = std::max(0, p.spec.steps);
    const double reach = depth + treads * p.spec.tread;
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    for (const gp_Pnt& q : f.rect(-half, 0, half, reach)) {
      const gp_Pnt2d a = uv(gp_Pnt(q.X(), q.Y(), p.topZ));
      u0 = std::min(u0, a.X());
      v0 = std::min(v0, a.Y());
      u1 = std::max(u1, a.X());
      v1 = std::max(v1, a.Y());
    }
    const bool ground = p.spec.type == "ground";
    const std::string gl = porchLevelText(p.topZ, p.glZ, "GL");  // lane houses3 (家 D-4): the drawings' GL, not the ground at its foot
    std::string words;
    if (site) words = (ground ? "段 " : "ポーチ ") + gl;
    else words = (ground ? "段（" : "ポーチ（") + p.spec.finish + "）" + gl + "（" + porchLevelText(p.topZ, p.floorLevel, "FL") + "）";
    for (std::size_t at; (at = words.find("−")) != std::string::npos;) words.replace(at, std::string("−").size(), "-");  // DXF / JWW
    const gp_Pnt mid = f.at(0, depth / 2);
    draw::View::BracingMark m{uv(gp_Pnt(mid.X(), mid.Y(), p.topZ)), words, 2.5};
    m.beside = true;
    m.lo = gp_Pnt2d(u0, v0);
    m.hi = gp_Pnt2d(u1, v1);
    marks.push_back(m);
    // The way up: from the front step's middle to the porch's floor, an arrow towards the door, 上 at its tail.
    if (plan && p.topZ - p.groundZ > 1.0) {
      const double tail = treads > 0 ? depth + (treads - 0.5) * p.spec.tread : depth + std::min(300.0, p.spec.tread / 2);
      const gp_Pnt a = f.at(0, tail), b = f.at(0, depth * 0.35);
      const gp_Pnt2d pa = uv(gp_Pnt(a.X(), a.Y(), p.topZ)), pb = uv(gp_Pnt(b.X(), b.Y(), p.topZ));
      draw::Item line;
      line.kind = draw::Item::Kind::Line;
      line.pen = draw::Pen::Visible;
      line.points = {pa, pb};
      out.push_back(line);
      const gp_Vec2d dir(pb, pa);
      if (dir.Magnitude() > 1.0) {
        const gp_Vec2d d = dir.Normalized() * (1.5 * sp);
        for (const double turn : {0.45, -0.45}) {
          draw::Item head;
          head.kind = draw::Item::Kind::Line;
          head.pen = draw::Pen::Visible;
          head.points = {pb, pb.Translated(d.Rotated(turn))};
          out.push_back(head);
        }
        // 上 just beyond the tail, outside the steps when there is no room on them
        const gp_Pnt2d at = pa.Translated(dir.Normalized() * (1.5 * sp));
        marks.push_back({at, "上", 2.5, true});
      }
    }
  }
  return out;
}
}  // namespace sbr::doc
