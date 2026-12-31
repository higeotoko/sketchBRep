// Lane baywindow (docs/428 §4 の 5, docs/lanes/baywindow.md): the bay window (出窓). See sbr/doc/BayWindow.h.
#include "sbr/doc/BayWindow.h"
#include "MadeAgain.h"  // lane fuzz1
#include "sbr/doc/PlanDetails.h"
#include "sbr/doc/CeilingHeight.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Region.h"
#include "sbr/doc/SashSolids.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr const char* kKind = "baywindow";
// The sources (read in this lane, 2026-12-06).
constexpr const char* kNotice = "昭和61年4月30日 建設省住指発第115号 記 1 (10)";
constexpr const char* kKanagawa = "神奈川県 建築基準法取扱基準（令和7年4月1日版・同年12月1日一部改訂。横浜市の取扱基準集が案内）";
// Lane review10: with the words for a site elsewhere.
std::string kanagawa(const Document& document) { return kKanagawa + kanagawaRuleAside(document); }
constexpr double kMinHeight = 300.0;  // イ: 30 cm 以上
constexpr double kMaxDepth = 500.0;   // ロ: 50 cm 以上突き出ていない
constexpr double kFrame = 30.0, kGlass = 6.0, kGlassLines = 15.0;  // drawing sizes (as the openings' fittings)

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
std::string percent(double ratio) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.0f", std::floor(ratio * 100.0 + 1e-9));
  return std::string(buf) + "%";
}
std::string fl(double z, double floor) {
  const long long d = std::llround(z - floor);
  return std::string("FL") + (d == 0 ? "±0" : (d > 0 ? "+" : "−") + mm(static_cast<double>(std::llabs(d))));
}
std::string shapeLabel(const std::string& s) { return s == "trapezoid" ? "台形" : s == "triangle" ? "三角" : "箱"; }
std::string roofLabel(const std::string& r) {
  return r == "flat" ? "板（水平の屋根）" : r == "integrated" ? "建物の屋根・軒と一体（下屋でない）" : "下屋（片流れ）";
}
std::string faceLabel(const std::string& f) { return f == "front" ? "前面" : f == "left" ? "左の袖" : "右の袖"; }

// ---- The plan in the bay's own frame: u along the wall (to the right seen from outside), n out from its outer face.
struct P2 {
  double u = 0, n = 0;
};
P2 operator+(const P2& a, const P2& b) { return {a.u + b.u, a.n + b.n}; }
P2 operator-(const P2& a, const P2& b) { return {a.u - b.u, a.n - b.n}; }
P2 operator*(const P2& a, double k) { return {a.u * k, a.n * k}; }
double dot(const P2& a, const P2& b) { return a.u * b.u + a.n * b.n; }
double area(const std::vector<P2>& p) {
  double a = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const P2& q = p[(i + 1) % p.size()];
    a += p[i].u * q.n - q.u * p[i].n;
  }
  return std::abs(a) / 2;
}
// A counter-clockwise polygon whose edge 0 lies on the wall (n = 0): its other edges moved in by `by` (out when < 0).
std::vector<P2> offsetBayEdges(const std::vector<P2>& p, double by) {
  const std::size_t count = p.size();
  struct Line {
    P2 at, dir;
  };
  std::vector<Line> lines;
  for (std::size_t i = 0; i < count; ++i) {
    P2 d = p[(i + 1) % count] - p[i];
    const double len = std::hypot(d.u, d.n);
    d = d * (1.0 / len);
    const P2 inward{-d.n, d.u};
    lines.push_back({i == 0 ? p[i] : p[i] + inward * by, d});
  }
  std::vector<P2> out;
  for (std::size_t i = 0; i < count; ++i) {
    const Line& a = lines[(i + count - 1) % count];
    const Line& b = lines[i];
    const double cross = a.dir.u * b.dir.n - a.dir.n * b.dir.u;
    if (std::abs(cross) < 1e-9) {
      out.push_back(b.at);
      continue;
    }
    const P2 w = b.at - a.at;
    const double t = (w.u * b.dir.n - w.n * b.dir.u) / cross;
    out.push_back(a.at + a.dir * t);
  }
  return out;
}
// A convex polygon cut by the half plane dot(p, normal) <= limit.
std::vector<P2> clip(const std::vector<P2>& p, const P2& normal, double limit) {
  std::vector<P2> out;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const P2& a = p[i];
    const P2& b = p[(i + 1) % p.size()];
    const double da = dot(a, normal) - limit, db = dot(b, normal) - limit;
    if (da <= 0) out.push_back(a);
    if ((da < 0 && db > 0) || (da > 0 && db < 0)) out.push_back(a + (b - a) * (da / (da - db)));
  }
  return out;
}

struct Edge {
  std::string face;        // front / left / right
  P2 p, q, dir, inward;    // on the bay's outer face
  double length = 0, sa = 0, sb = 0;  // its clear length inside, along it from p
  P2 innerP, innerQ;       // the inner face's ends
  bool window = false;
  double s0 = 0, s1 = 0, z0 = 0, z1 = 0;
  std::string product;
};
struct Layout {
  std::vector<P2> outer, inner, roof;
  std::vector<Edge> edges;
  double sillZ = 0, ceilingZ = 0, bottomZ = 0, topZ = 0, outerWidth = 0;
};

// What the bay stands on: the opening as it was when the bay was made.
struct Seat {
  gp_Pnt face;       // the opening's middle on the wall's outer face (z 0)
  gp_Vec out, along;
  double behind = 0, width = 0, bottom = 0, height = 0, floorLevel = 0;
  gp_Pnt at(const P2& p, double z = 0.0) const {
    return gp_Pnt(face.X() + along.X() * p.u + out.X() * p.n, face.Y() + along.Y() * p.u + out.Y() * p.n, z);
  }
};

Result<Layout> layoutOf(const BayWindowSpec& s, const Seat& seat) {
  using R = Result<Layout>;
  if (s.shape != "box" && s.shape != "trapezoid" && s.shape != "triangle") return R::failure("'shape': box, trapezoid or triangle");
  if (s.roof != "lean_to" && s.roof != "flat" && s.roof != "integrated") return R::failure("'roof': lean_to, flat or integrated");
  if (s.under != "open" && s.under != "storage") return R::failure("'under': open or storage");
  if (s.shelfSide != "left" && s.shelfSide != "right") return R::failure("'shelf' side: left or right");
  if (!(s.depth >= 100.0 && s.depth <= 1500.0)) return R::failure("A bay window stands out 100 to 1500");
  if (!(s.thickness >= 30.0 && s.thickness <= 300.0)) return R::failure("A bay window's walls are 30 to 300 thick");
  if (!(s.baseThickness >= 20.0 && s.baseThickness <= 500.0)) return R::failure("A bay window's base is 20 to 500 thick");
  if (!(s.ceilingAbove >= 0.0 && s.ceilingAbove <= 1500.0)) return R::failure("Its ceiling is 0 to 1500 above the opening's head");
  if (!(s.roofRise >= 0.0 && s.roofRise <= 1000.0) || !(s.roofThickness >= 10.0 && s.roofThickness <= 300.0) ||
      !(s.roofOverhang >= 0.0 && s.roofOverhang <= 500.0))
    return R::failure("Its roof rises 0 to 1000, is 10 to 300 thick and hangs over 0 to 500");
  if (seat.width < 300.0) return R::failure("A bay window stands on an opening 300 wide or more");
  if (s.depth <= s.thickness + 50.0) return R::failure("A bay window stands out more than its walls' thickness + 50");
  Layout l;
  const double hw = seat.width / 2, t = s.thickness, d = s.depth, a = hw + t;
  if (s.shape == "box") {
    l.outer = {{-a, 0}, {a, 0}, {a, d}, {-a, d}};
  } else if (s.shape == "trapezoid") {
    const double inset = s.inset > 0.0 ? s.inset : d;
    if (a - inset < 150.0) return R::failure("The sides run in too far: the front would be under 300 wide ('inset')");
    l.outer = {{-a, 0}, {a, 0}, {a - inset, d}, {-a + inset, d}};
  } else {
    l.outer = {{-a, 0}, {a, 0}, {0, d}};
  }
  l.outerWidth = 2 * a;
  l.inner = offsetBayEdges(l.outer, t);
  l.sillZ = seat.bottom;
  l.ceilingZ = seat.bottom + seat.height + s.ceilingAbove;
  l.bottomZ = s.under == "storage" ? std::min(seat.floorLevel, l.sillZ - s.baseThickness) : l.sillZ - s.baseThickness;
  l.topZ = l.ceilingZ + s.roofThickness + (s.roof == "lean_to" ? s.roofRise : 0.0);
  l.roof = offsetBayEdges(l.outer, s.roof == "integrated" ? 0.0 : -s.roofOverhang);
  const std::size_t count = l.outer.size();
  for (std::size_t i = 1; i < count; ++i) {
    Edge e;
    e.face = count == 3 ? (i == 1 ? "right" : "left") : i == 1 ? "right" : i == 2 ? "front" : "left";
    e.p = l.outer[i];
    e.q = l.outer[(i + 1) % count];
    e.length = std::hypot(e.q.u - e.p.u, e.q.n - e.p.n);
    e.dir = (e.q - e.p) * (1.0 / e.length);
    e.inward = {-e.dir.n, e.dir.u};
    e.innerP = l.inner[i];
    e.innerQ = l.inner[(i + 1) % count];
    e.sa = dot(e.innerP - e.p, e.dir);
    e.sb = dot(e.innerQ - e.p, e.dir);
    if (e.sb - e.sa < 100.0) return R::failure("The bay window is too small for its walls' thickness (" + e.face + ")");
    const BayWindowFace& f = e.face == "front" ? s.front : e.face == "left" ? s.left : s.right;
    e.window = e.face == "front" ? f.window : s.sidesGiven ? f.window : s.shape != "box";
    if (e.window) {
      if (f.width < 0.0 || f.height < 0.0 || f.sill < 0.0) return R::failure("A window's width, height and sill are 0 or more");
      const double clear = e.sb - e.sa, w = f.width > 0.0 ? std::min(f.width, clear) : clear;
      e.s0 = (e.sa + e.sb) / 2 - w / 2;
      e.s1 = e.s0 + w;
      e.z0 = l.sillZ + f.sill;
      e.z1 = f.height > 0.0 ? std::min(e.z0 + f.height, l.ceilingZ) : l.ceilingZ;
      if (w < 100.0 || e.z1 - e.z0 < 100.0) return R::failure("A window of the bay is under 100 wide or high (" + e.face + ")");
      e.product = f.product;
    }
    l.edges.push_back(std::move(e));
  }
  if (s.shelf < 0.0 || s.shelf > l.outerWidth - 100.0) return R::failure("'shelf': 0 up to the bay's width less 100");
  return l;
}

TopoDS_Shape prism(std::vector<gp_Pnt> polygon, const gp_Vec& by) {
  if (polygon.size() < 3 || by.Magnitude() < 1e-6) return {};
  BRepBuilderAPI_MakePolygon wire;
  for (const gp_Pnt& p : polygon) wire.Add(p);
  wire.Close();
  if (!wire.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(wire.Wire(), Standard_True);
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism made(face.Face(), by);
  if (!made.IsDone()) return {};
  return made.Shape();
}
TopoDS_Shape upright(const Seat& seat, const std::vector<P2>& plan, double z0, double z1) {
  if (plan.size() < 3 || area(plan) < 1.0 || z1 - z0 < 1e-6) return {};
  std::vector<gp_Pnt> p;
  for (const P2& q : plan) p.push_back(seat.at(q, z0));
  return prism(std::move(p), gp_Vec(0, 0, z1 - z0));
}
// A piece of a wall of the bay: its mitred strip between `sA` and `sB` along the edge, from z0 to z1.
TopoDS_Shape wallPiece(const Seat& seat, const Edge& e, double sA, double sB, double z0, double z1) {
  std::vector<P2> quad{e.p, e.q, e.innerQ, e.innerP};
  const double base = dot(e.p, e.dir);
  quad = clip(quad, e.dir, base + sB);
  quad = clip(quad, e.dir * -1.0, -(base + sA));
  return upright(seat, quad, z0, z1);
}

Result<TopoDS_Shape> solidOf(const BayWindowSpec& s, const Seat& seat, const Layout& l) {
  using R = Result<TopoDS_Shape>;
  std::vector<TopoDS_Shape> parts;
  parts.push_back(upright(seat, l.outer, l.bottomZ, l.sillZ));  // the base (and the cupboard under it)
  for (const Edge& e : l.edges) {
    if (!e.window) {
      parts.push_back(wallPiece(seat, e, -1e6, 1e6, l.sillZ, l.ceilingZ));
      continue;
    }
    if (e.s0 > 0.5) parts.push_back(wallPiece(seat, e, -1e6, e.s0, l.sillZ, l.ceilingZ));
    if (e.length - e.s1 > 0.5) parts.push_back(wallPiece(seat, e, e.s1, 1e6, l.sillZ, l.ceilingZ));
    if (e.z0 - l.sillZ > 0.5) parts.push_back(wallPiece(seat, e, e.s0, e.s1, l.sillZ, e.z0));
    if (l.ceilingZ - e.z1 > 0.5) parts.push_back(wallPiece(seat, e, e.s0, e.s1, e.z1, l.ceilingZ));
  }
  // The roof.
  if (s.roof != "lean_to" || s.roofRise < 1.0) {
    parts.push_back(upright(seat, l.roof, l.ceilingZ, l.ceilingZ + s.roofThickness));
  } else {
    const double reach = s.depth + s.roofOverhang, top = l.topZ;
    const auto slope = [&](double n) { return top - s.roofRise * n / reach; };
    double u0 = 1e300, u1 = -1e300;
    for (const P2& p : l.roof) {
      u0 = std::min(u0, p.u);
      u1 = std::max(u1, p.u);
    }
    if (s.shape == "box") {
      parts.push_back(prism({seat.at({u0, 0}, l.ceilingZ), seat.at({u0, reach}, l.ceilingZ), seat.at({u0, reach}, slope(reach)),
                             seat.at({u0, 0}, top)},
                            seat.along * (u1 - u0)));
    } else {
      // The roof's plan under a sloping plane (a wedge larger than it everywhere but at its top).
      // Lane fuzz2: its foot goes as low as the plane does (the foot stayed and the plane was tilted up instead: the roof
      // stood higher than its top_z and its edge thicker than its thickness).
      const double beyond = reach + 2000.0, lo = std::min(l.ceilingZ - 100.0, slope(beyond) - 10.0);
      const TopoDS_Shape wedge = prism({seat.at({u0 - 100.0, -100.0}, lo), seat.at({u0 - 100.0, beyond}, lo),
                                        seat.at({u0 - 100.0, beyond}, slope(beyond)),
                                        seat.at({u0 - 100.0, -100.0}, slope(-100.0))},
                                       seat.along * (u1 - u0 + 200.0));
      const TopoDS_Shape block = upright(seat, l.roof, l.ceilingZ, top + 50.0);
      if (wedge.IsNull() || block.IsNull()) return R::failure("The bay window's roof could not be built");
      const auto cut = geom::booleanCombine(geom::BooleanOp::Intersect, {block, wedge});
      if (!cut) return R::failure("The bay window's roof could not be built: " + cut.error());
      parts.push_back(cut.value());
    }
  }
  for (const TopoDS_Shape& part : parts)
    if (part.IsNull()) return R::failure("The bay window could not be built");
  const auto all = geom::booleanCombine(geom::BooleanOp::Union, parts);
  if (!all) return R::failure("The bay window could not be built: " + all.error());
  return all.value();
}

json faceJson(const BayWindowFace& f) {
  return {{"window", f.window}, {"width", f.width}, {"height", f.height}, {"sill", f.sill}, {"product", f.product}};
}
json specJson(const BayWindowSpec& s) {
  json j{{"opening", s.opening}, {"shape", s.shape}, {"depth", s.depth}, {"inset", s.inset}, {"thickness", s.thickness},
         {"base_thickness", s.baseThickness}, {"ceiling_above", s.ceilingAbove}, {"roof", s.roof}, {"roof_rise", s.roofRise},
         {"roof_thickness", s.roofThickness}, {"roof_overhang", s.roofOverhang}, {"under", s.under},
         {"shelf", {{"width", s.shelf}, {"side", s.shelfSide}}}, {"front", faceJson(s.front)}, {"left", faceJson(s.left)},
         {"right", faceJson(s.right)}, {"sides_given", s.sidesGiven}};
  if (s.roomCeiling) j["room_ceiling"] = *s.roomCeiling;
  return j;
}

struct Stand {
  Modeler::OpeningInfo opening;
  Seat seat;
};
// Where a bay window on `opening` of `host` stands, as the model is now.
Result<Stand> standOf(const Document& document, const ObjectId& host, const std::string& opening) {
  using R = Result<Stand>;
  const Object* wall = document.find(host);
  if (!wall) return R::failure("The wall is not found");
  if (attributeOf(*wall, "kind") != "wall") return R::failure("A bay window stands on an opening of a wall");
  const auto list = Modeler::openingsIn(document, host);
  if (!list) return R::failure(list.status().message());
  const auto it = std::find_if(list->begin(), list->end(), [&](const Modeler::OpeningInfo& o) {
    return o.id == opening || std::to_string(o.index) == opening;
  });
  if (it == list->end()) return R::failure("No opening '" + opening + "' in this wall");
  if (std::abs(it->normal.Z()) > 1e-6 || it->depth < 1.0) return R::failure("A bay window stands on an opening in a wall");
  if (it->shape().raked()) return R::failure("上の辺が傾いた開口には出窓を付けられません（左右の高さを同じにしてから行います）");  // lane slopewin1
  Stand s;
  s.opening = *it;
  gp_Vec out(it->normal.X(), it->normal.Y(), 0);
  // The wall's outer side when its build-up says so; else the side the opening was cut from (as a canopy).
  if (const auto exterior = Modeler::exteriorWallNormal(document, *wall); exterior && std::abs(exterior->Dot(it->normal)) > 0.99)
    out = gp_Vec(exterior->X(), exterior->Y(), 0);
  out.Normalize();
  const bool cutSide = out.Dot(gp_Vec(it->normal)) > 0;
  s.seat.out = out;
  s.seat.along = gp_Vec(0, 0, 1).Crossed(out);
  s.seat.face = cutSide ? gp_Pnt(it->center.X(), it->center.Y(), 0)
                        : gp_Pnt(it->center.X() + out.X() * it->depth, it->center.Y() + out.Y() * it->depth, 0);
  // Back to the wall's line (壁芯: the line it was drawn on, not always the middle of its thickness).
  s.seat.behind = it->depth / 2;
  if (const auto line = Modeler::wallReferenceLine(document, *wall)) {
    const double back = gp_Vec(gp_Pnt(line->first.X(), line->first.Y(), 0), s.seat.face).Dot(out);
    if (back > -1e-6 && back < it->depth + 1e-6) s.seat.behind = std::max(0.0, back);
  }
  s.seat.width = it->width;
  s.seat.bottom = it->bottom;
  s.seat.height = it->height;
  s.seat.floorLevel = it->bottom - it->sill;  // the wall's foot, unless its level says more
  const std::string base = attributeOf(*wall, "base_level");
  bool found = false;
  for (const FloorLevel& l : document.settings().levels)
    if (!base.empty() && l.id == base) {
      s.seat.floorLevel = l.elevation;
      found = true;
    }
  if (!found) {
    double best = -1e300;
    for (const FloorLevel& l : document.settings().levels)
      if (!isGroundLevelName(l.name) && l.elevation <= it->bottom + 1.0 && l.elevation > best) best = l.elevation;
    if (best > -1e299) s.seat.floorLevel = best;
  }
  return s;
}

std::string bayText(const BayWindowSpec& spec, const Stand& stand, const Layout& l, const TopoDS_Shape& solid) {
  const Bnd_Box box = geom::exactBounds(solid);
  const Seat& s = stand.seat;
  return json{{"spec", specJson(spec)}, {"opening_id", stand.opening.id}, {"face", {s.face.X(), s.face.Y()}},
              {"out", {s.out.X(), s.out.Y()}}, {"behind", s.behind}, {"opening_width", s.width}, {"opening_bottom", s.bottom},
              {"opening_height", s.height}, {"fl", s.floorLevel}, {"top_z", l.topZ}, {"bottom_z", l.bottomZ},
              {"min", {box.CornerMin().X(), box.CornerMin().Y(), box.CornerMin().Z()}},
              {"max", {box.CornerMax().X(), box.CornerMax().Y(), box.CornerMax().Z()}}}
      .dump();
}

bool hasFitting(const Document& document, const ObjectId& host, const std::string& openingId) {
  const Object* wall = document.find(host);
  if (!wall) return false;
  const json fittings = json::parse(attributeOf(*wall, "opening_fittings"), nullptr, false);
  if (!fittings.is_object()) return false;
  const auto it = fittings.find(openingId);
  return it != fittings.end() && it->is_object() && it->value("type", std::string("none")) != "none";
}

// The seat and layout a bay was made with (from its attribute).
struct Made {
  Seat seat;
  Layout layout;
};
std::optional<Made> madeOf(const json& j, const BayWindowSpec& spec) {
  if (!j.contains("face") || !j.contains("out")) return std::nullopt;
  Made m;
  m.seat.face = gp_Pnt(j.at("face")[0].get<double>(), j.at("face")[1].get<double>(), 0);
  m.seat.out = gp_Vec(j.at("out")[0].get<double>(), j.at("out")[1].get<double>(), 0);
  if (m.seat.out.Magnitude() < 1e-9) return std::nullopt;
  m.seat.out.Normalize();
  m.seat.along = gp_Vec(0, 0, 1).Crossed(m.seat.out);
  m.seat.behind = j.value("behind", 0.0);
  m.seat.width = j.value("opening_width", 0.0);
  m.seat.bottom = j.value("opening_bottom", 0.0);
  m.seat.height = j.value("opening_height", 0.0);
  m.seat.floorLevel = j.value("fl", m.seat.bottom);
  const auto l = layoutOf(spec, m.seat);
  if (!l) return std::nullopt;
  m.layout = *l;
  return m;
}
}  // namespace

Result<BayWindowSpec> bayWindowSpecFromJson(const std::string& argsJson, BayWindowSpec s) {
  using R = Result<BayWindowSpec>;
  const json a = json::parse(argsJson, nullptr, false);
  if (!a.is_object()) return R::failure("The bay window's values are not a JSON object");
  try {
    if (a.contains("host")) s.host = a.at("host").get<std::string>();
    if (a.contains("opening")) s.opening = a.at("opening").is_number() ? std::to_string(a.at("opening").get<int>()) : a.at("opening").get<std::string>();
    if (a.contains("shape")) s.shape = a.at("shape").get<std::string>();
    if (a.contains("depth")) s.depth = a.at("depth").get<double>();
    if (a.contains("inset")) s.inset = a.at("inset").get<double>();
    if (a.contains("thickness")) s.thickness = a.at("thickness").get<double>();
    if (a.contains("base_thickness")) s.baseThickness = a.at("base_thickness").get<double>();
    if (a.contains("ceiling_above")) s.ceilingAbove = a.at("ceiling_above").get<double>();
    if (a.contains("roof")) s.roof = a.at("roof").get<std::string>();
    if (a.contains("roof_rise")) s.roofRise = a.at("roof_rise").get<double>();
    if (a.contains("roof_thickness")) s.roofThickness = a.at("roof_thickness").get<double>();
    if (a.contains("roof_overhang")) s.roofOverhang = a.at("roof_overhang").get<double>();
    if (a.contains("under")) s.under = a.at("under").get<std::string>();
    if (a.contains("shelf")) {
      const json& v = a.at("shelf");
      if (v.is_number()) s.shelf = v.get<double>();
      else if (v.is_object()) {
        s.shelf = v.value("width", s.shelf);
        s.shelfSide = v.value("side", s.shelfSide);
      } else if (v.is_null()) s.shelf = 0.0;
      else return R::failure("'shelf': a width, or {width, side}");
    }
    if (a.contains("room_ceiling")) {
      if (a.at("room_ceiling").is_null()) s.roomCeiling.reset();
      else s.roomCeiling = a.at("room_ceiling").get<double>();
    }
    if (a.contains("sides_given")) s.sidesGiven = a.at("sides_given").get<bool>();
    using FaceKey = std::pair<const char*, BayWindowFace*>;
    for (const auto& [key, face] : {FaceKey{"front", &s.front}, FaceKey{"left", &s.left}, FaceKey{"right", &s.right}}) {
      if (!a.contains(key)) continue;
      const json& v = a.at(key);
      if (v.is_boolean()) {
        face->window = v.get<bool>();
      } else if (v.is_object()) {
        face->window = v.value("window", true);
        if (v.contains("width")) face->width = v.at("width").get<double>();
        if (v.contains("height")) face->height = v.at("height").get<double>();
        if (v.contains("sill")) face->sill = v.at("sill").get<double>();
        if (v.contains("product")) face->product = v.at("product").get<std::string>();
      } else {
        return R::failure(std::string("'") + key + "': true / false, or {window, width, height, sill, product}");
      }
      if (std::string(key) != "front" && !a.contains("sides_given")) s.sidesGiven = true;
    }
    if (a.contains("name")) s.name = a.at("name").get<std::string>();
  } catch (const std::exception& e) {
    return R::failure(std::string("The bay window's values cannot be read: ") + e.what());
  }
  if (s.roomCeiling && !(*s.roomCeiling >= 1000.0 && *s.roomCeiling <= 10000.0)) return R::failure("'room_ceiling': 1000 to 10000 above the floor");
  return s;
}

std::optional<BayWindowInfo> bayWindowOf(const Document& document, const Object& o) {
  if (attributeOf(o, "kind") != kKind) return std::nullopt;
  const json j = json::parse(attributeOf(o, kKind), nullptr, false);
  if (!j.is_object()) return std::nullopt;
  const auto spec = bayWindowSpecFromJson(j.value("spec", json::object()).dump());
  if (!spec) return std::nullopt;
  const auto made = madeOf(j, *spec);
  if (!made) return std::nullopt;
  BayWindowInfo b;
  b.id = o.id;
  b.name = o.name;
  b.spec = *spec;
  b.spec.host = attributeOf(o, "host");
  b.openingId = j.value("opening_id", std::string());
  b.spec.opening = b.openingId;
  const Seat& seat = made->seat;
  const Layout& l = made->layout;
  b.face = seat.face;
  b.out = gp_Dir(seat.out);
  b.along = gp_Dir(seat.along);
  b.behind = seat.behind;
  b.openingWidth = seat.width;
  b.floorLevel = seat.floorLevel;
  b.sillZ = l.sillZ;
  b.ceilingZ = l.ceilingZ;
  b.bottomZ = l.bottomZ;
  b.topZ = l.topZ;
  b.outerWidth = l.outerWidth;
  for (const P2& p : l.outer) b.outline.push_back(seat.at(p));
  b.frontDrawnByOpening = hasFitting(document, b.spec.host, b.openingId);
  for (const Edge& e : l.edges) {
    if (!e.window) continue;
    BayWindowPane pane;
    pane.face = e.face;
    pane.a = seat.at(e.p + e.dir * e.s0, e.z0);
    pane.b = seat.at(e.p + e.dir * e.s1, e.z0);
    const gp_Pnt in = seat.at(e.inward);
    pane.inward = gp_Dir(in.X() - seat.face.X(), in.Y() - seat.face.Y(), 0);
    pane.height = e.z1 - e.z0;
    pane.thickness = b.spec.thickness;
    pane.projected = (e.s1 - e.s0) * std::abs(e.dir.u);
    pane.product = e.product;
    b.panes.push_back(std::move(pane));
  }
  if (!document.find(b.spec.host)) {
    b.problems.push_back("出窓の壁がありません（消された）。");
  } else if (const auto stand = standOf(document, b.spec.host, b.openingId); !stand) {
    b.problems.push_back("出窓の開口がありません（消された・壁を作り直した）。出窓を作り直します。");
  } else {
    const Seat& now = stand->seat;
    if (now.face.Distance(seat.face) > 1.0 || now.out.Angle(seat.out) > 1e-3 || std::abs(now.width - seat.width) > 1.0 ||
        std::abs(now.bottom - seat.bottom) > 1.0 || std::abs(now.height - seat.height) > 1.0)
      b.problems.push_back("開口か壁が動いた・大きさが変わった（出窓は前の位置・寸法のまま）。「出窓を直す」で作り直します。");
  }
  if (j.contains("min") && j.contains("max") && !o.shape.IsNull()) {
    const Bnd_Box box = document.worldBounds(o);
    const gp_Pnt lo(j.at("min")[0].get<double>(), j.at("min")[1].get<double>(), j.at("min")[2].get<double>());
    const gp_Pnt hi(j.at("max")[0].get<double>(), j.at("max")[1].get<double>(), j.at("max")[2].get<double>());
    if (!box.IsVoid() && (box.CornerMin().Distance(lo) > 1.0 || box.CornerMax().Distance(hi) > 1.0))
      b.problems.push_back("出窓を手で動かした・形を変えた（判定は作った時の寸法でしています）。");
  }
  return b;
}

std::vector<BayWindowInfo> bayWindowsIn(const Document& document) {
  std::vector<BayWindowInfo> out;
  for (const Object& o : document.objects())
    if (auto b = bayWindowOf(document, o)) out.push_back(std::move(*b));
  return out;
}

namespace {
Result<ObjectId> addBayWindow(Modeler& m, BayWindowSpec spec, const Object* was) {
  using R = Result<ObjectId>;
  const auto stand = standOf(m.document(), spec.host, spec.opening);
  if (!stand) return R::failure(stand.error());
  for (const BayWindowInfo& other : bayWindowsIn(m.document()))
    if (other.spec.host == spec.host && other.openingId == stand->opening.id && (!was || other.id != was->id))
      return R::failure("This opening already has a bay window ('" + other.name + "'): change it (change_bay_window)");
  spec.opening = stand->opening.id;
  const auto layout = layoutOf(spec, stand->seat);
  if (!layout) return R::failure(layout.error());
  const auto solid = solidOf(spec, stand->seat, *layout);
  if (!solid) return R::failure(solid.error());
  Object o;
  if (was) {
    o.attributes = was->attributes;  // what else was put on it (a tag, a material name) stays
    o.layer = was->layer;
    o.name = was->name;
    o.material = was->material;  // lane fuzz2
    o.color = was->color;
    o.visible = was->visible;
  } else {
    o.name = m.freshName(!spec.name.empty() ? spec.name : "出窓");
  }
  o.recipe.base = ImportedShape{*solid, kKind};
  o.attributes["kind"] = kKind;
  o.attributes["host"] = spec.host;
  o.attributes["opening"] = stand->opening.id;
  o.attributes[kKind] = bayText(spec, *stand, *layout, *solid);
  return m.addMadeObject(std::move(o), "Bay Window");
}
}  // namespace

Result<ObjectId> makeBayWindow(Modeler& m, const BayWindowSpec& spec) { return addBayWindow(m, spec, nullptr); }

Result<ObjectId> changeBayWindow(Modeler& m, const ObjectId& id, const BayWindowSpec& spec) {
  using R = Result<ObjectId>;
  const Object* o = m.document().find(id);
  if (!o) return R::failure("Object not found");
  if (attributeOf(*o, "kind") != kKind) return R::failure("It is not a bay window");
  if (o->locked) return R::failure("'" + o->name + "' is locked");
  {  // refused before anything changes
    const auto stand = standOf(m.document(), spec.host, spec.opening);
    if (!stand) return R::failure(stand.error());
    const auto layout = layoutOf(spec, stand->seat);
    if (!layout) return R::failure(layout.error());
    if (const auto solid = solidOf(spec, stand->seat, *layout); !solid) return R::failure(solid.error());
  }
  const Object was = *o;
  const auto made = madeAgain(m, was, [&] { return addBayWindow(m, spec, &was); });
  if (!made) return R::failure(made.error());
  m.history().beginGroup("Change Bay Window");
  Command change;
  change.name = "Change Bay Window";
  change.deltas.push_back({id, was, *made, m.document().indexOf(id)});
  m.history().execute(std::move(change));
  m.history().endGroup();
  return id;
}

// ---- How they count ----

std::vector<BayWindowCount> bayWindowCounts(const Document& document) {
  std::vector<BayWindowCount> out;
  const auto all = bayWindowsIn(document);
  if (all.empty()) return out;
  // The rooms' ceilings (their finish), by the openings they have: read once, when a bay gives none of its own.
  std::optional<RoomOpeningInputs> rooms;
  const auto roomCeilingOf = [&](const BayWindowInfo& b) {
    if (b.spec.roomCeiling) return *b.spec.roomCeiling;
    if (!rooms) rooms = roomOpeningInputs(document);
    for (const RoomOpeningInput& r : rooms->rooms)
      for (const std::size_t i : r.openingIndices)
        if (i < rooms->openings.size() && rooms->openings[i].host == b.spec.host && rooms->openings[i].openingId == b.openingId &&
            r.room.ceilingHeight > 0.0)
          return ceilingUndersideZ(0.0, r.room.floorOffset, r.room.ceilingHeight);  // from the FL, as the bay's
    return 0.0;
  };
  for (const BayWindowInfo& b : all) {
    BayWindowCount c;
    c.id = b.id;
    c.name = b.name;
    c.floorLevel = b.floorLevel;
    c.h = b.sillZ - b.floorLevel;
    c.d = b.spec.depth;
    const double faceWidth = b.outerWidth - b.spec.shelf, faceHeight = b.topZ - b.bottomZ;
    c.faceMm2 = faceWidth * faceHeight;
    for (const BayWindowPane& p : b.panes) c.windowMm2 += p.projected * p.height;
    c.heightOk = c.h >= kMinHeight - 1e-6;
    c.depthOk = c.d < kMaxDepth - 1e-6;
    c.windowOk = c.windowMm2 * 2.0 >= c.faceMm2 - 1e-3;
    c.bayCeiling = b.ceilingZ - b.floorLevel;
    c.roomCeiling = roomCeilingOf(b);
    if (c.roomCeiling > 0.0) c.ceilingOk = c.bayCeiling < c.roomCeiling - 1e-6;
    c.roofOk = b.spec.roof != "integrated";
    c.underOk = b.spec.under != "storage";
    c.counted = !(c.heightOk && c.depthOk && c.windowOk && c.roofOk && c.underOk && c.ceilingOk.value_or(true));
    // On the plan: between the building's wall line and the bay's walls' centre lines.
    Seat seat;
    seat.face = b.face;
    seat.out = gp_Vec(b.out);
    seat.along = gp_Vec(b.along);
    std::vector<P2> outer;
    for (const gp_Pnt& p : b.outline) outer.push_back({gp_Vec(b.face, p).Dot(seat.along), gp_Vec(b.face, p).Dot(seat.out)});
    std::vector<P2> centre = offsetBayEdges(outer, b.spec.thickness / 2);
    centre[0].n = -b.behind;
    centre[1].n = -b.behind;
    const auto world = [&](const std::vector<P2>& poly) {
      std::vector<gp_Pnt> w;
      for (const P2& p : poly) w.push_back(seat.at(p));
      return w;
    };
    if (c.counted) {
      c.floorMm2 = area(centre);
      c.parts.push_back(world(centre));
    } else if (b.spec.shelf > 0.0) {
      const double half = b.outerWidth / 2 - b.spec.thickness / 2;
      const std::vector<P2> part = b.spec.shelfSide == "left" ? clip(centre, {1, 0}, -half + b.spec.shelf)
                                                             : clip(centre, {-1, 0}, -(half - b.spec.shelf));
      c.shelfMm2 = area(part);
      c.floorMm2 = c.shelfMm2;
      if (part.size() >= 3) c.parts.push_back(world(part));
    }
    const std::string mark = "○", cross = "×";
    const double ratio = c.faceMm2 > 0 ? c.windowMm2 / c.faceMm2 : 0.0;
    const std::string i = "イ 台の上面（出窓の下端）" + fl(b.sillZ, b.floorLevel) + "（h = " + mm(c.h) + "）" +
                          (c.heightOk ? " ≧ 300 " + mark : " ＜ 300 " + cross);
    const std::string ro = "ロ 外壁面からの出 d = " + mm(c.d) + (c.depthOk ? " ＜ 500 " + mark : " ≧ 500 " + cross);
    const std::string ha = "ハ 窓 " + m2(c.windowMm2) + " ÷ 見付け " + m2(c.faceMm2) + "（幅 " + mm(faceWidth) + " × 高さ " +
                           mm(faceHeight) + "）= " + percent(ratio) + (c.windowOk ? " ≧ 1/2 " + mark : " ＜ 1/2 " + cross);
    std::string ceiling = "(3) 出窓の天井 " + fl(b.ceilingZ, b.floorLevel);
    if (!c.ceilingOk) ceiling += "、室の天井高は未入力（要確認）";
    else ceiling += *c.ceilingOk ? " ＜ 室の天井 " + mm(c.roomCeiling) + " " + mark : " ≧ 室の天井 " + mm(c.roomCeiling) + " " + cross;
    ceiling += "、屋根：" + roofLabel(b.spec.roof) + " " + (c.roofOk ? mark : cross);
    const std::string shelf = b.spec.shelf > 0.0 ? "(4) 棚等の独立した部分 幅 " + mm(b.spec.shelf) + "（" +
                                                       (b.spec.shelfSide == "left" ? "左" : "右") + "）：その部分を床面積に入れる"
                                                 : "(4) 棚等の独立した部分 なし";
    const std::string under = std::string("(5) 出窓の下の地袋 ") + (c.underOk ? "なし " + mark : "あり " + cross);
    c.text = std::string(kNotice) + "：" + i + "／" + ro + "／" + ha + "\n" + kanagawa(document) + " p34〜35 1-2-10：(1) 下端は出窓の室内側の上面、"
             "(2) 見付け面積は鉛直投影（図1-40）で測った／" + ceiling + "／" + shelf + "／" + under + "\n";
    if (c.counted) {
      c.state = "入れる";
      c.text += "1 つ以上外れるので、床面積と建築面積に入れる " + m2(c.floorMm2) + "（建築面積：" + kanagawa(document) + " p57 2-2-6）。";
      c.note = b.name + "：床面積・建築面積に入れる " + m2(c.floorMm2) + "（住指発第115号 1(10)・神奈川県取扱基準 1-2-10 の条件を外れる：" +
               (c.heightOk ? "" : "h=" + mm(c.h) + "＜300 ") + (c.depthOk ? "" : "d=" + mm(c.d) + "≧500 ") +
               (c.windowOk ? "" : "窓/見付け=" + percent(ratio) + "＜1/2 ") + (c.ceilingOk.value_or(true) ? "" : "天井が室の天井以上 ") +
               (c.roofOk ? "" : "屋根と一体 ") + (c.underOk ? "" : "地袋 ") + "）";
      c.lookAt.push_back("床面積・建築面積に入れる範囲は、建物の壁芯と出窓の壁の中心線で囲んだ（取り方は読んだ資料に無い）。確認検査機関に確かめる。");
    } else {
      const std::string met = "住指発第115号 1(10) イ h=" + mm(c.h) + "≧300、ロ d=" + mm(c.d) + "＜500、ハ 窓/見付け=" + m2(c.windowMm2) +
                              "/" + m2(c.faceMm2) + "=" + percent(ratio) + "≧1/2。神奈川県取扱基準 1-2-10 (1)〜(5)";
      if (b.spec.shelf > 0.0) {
        c.state = "一部入れる";
        c.text += "棚等の部分 " + m2(c.shelfMm2) + " を床面積と建築面積に入れ、残りの出窓は入れない。";
        c.note = b.name + "：棚等の部分 " + m2(c.shelfMm2) + " を床面積・建築面積に入れ、残りは入れない（" + met + "）";
        c.lookAt.push_back("棚等の部分の上の窓は出窓の窓に数えない（見付けの幅から棚の幅を引いた。窓の幅は入力で合わせる）。");
      } else {
        c.state = c.ceilingOk ? "入れない" : "要確認";
        c.text += "イ・ロ・ハを満たし、(3)〜(5) に当たらないので、床面積・建築面積に入れない。";
        c.note = b.name + "：床面積・建築面積に入れない（" + met + "）";
      }
      if (!c.ceilingOk)
        c.lookAt.push_back("室の天井高が未入力：出窓の天井（" + fl(b.ceilingZ, b.floorLevel) +
                           "）が室の天井より低い事を確かめる（神奈川 (3)）。室の仕上げに天井高を入れるか、出窓の「室の天井高」に入れる。");
    }
    c.lookAt.push_back("見付け面積は出窓の外形の鉛直投影（壁際の幅 × 屋根の付け根から台の下端まで。神奈川 図1-40）、窓は枠の外寸の鉛直投影で数えた。"
                       "窓をガラスの寸法で取る等の取扱いは確認検査機関に確かめる。");
    for (const std::string& problem : b.problems) c.lookAt.push_back(problem);
    out.push_back(std::move(c));
  }
  return out;
}

// ---- The permit stages ----

namespace {
struct Surfaces {
  double sideWindows = 0, frontWindow = 0, walls = 0, base = 0, roof = 0;  // mm2
};
Surfaces surfacesOf(const BayWindowInfo& b) {
  Surfaces s;
  double run = 0;
  for (std::size_t i = 1; i < b.outline.size(); ++i) run += b.outline[i].Distance(b.outline[(i + 1) % b.outline.size()]);
  double windows = 0;
  for (const BayWindowPane& p : b.panes) {
    const double a = p.a.Distance(p.b) * p.height;
    windows += a;
    (p.face == "front" ? s.frontWindow : s.sideWindows) += a;
  }
  s.walls = std::max(0.0, run * (b.ceilingZ - b.sillZ) - windows);
  double twice = 0;
  for (std::size_t i = 0; i < b.outline.size(); ++i) {
    const gp_Pnt& p = b.outline[i];
    const gp_Pnt& q = b.outline[(i + 1) % b.outline.size()];
    twice += p.X() * q.Y() - q.X() * p.Y();
  }
  s.base = s.roof = std::abs(twice) / 2;
  return s;
}
std::string summary(const BayWindowInfo& b) {
  std::string s = shapeLabel(b.spec.shape) + "　幅 " + mm(b.outerWidth) + " × 出 " + mm(b.spec.depth) + "　台の上面 " +
                  fl(b.sillZ, b.floorLevel) + "　天井 " + fl(b.ceilingZ, b.floorLevel) + "　屋根：" + roofLabel(b.spec.roof);
  std::string windows;
  for (const BayWindowPane& p : b.panes)
    windows += (windows.empty() ? "" : "、") + faceLabel(p.face) + " " + mm(p.a.Distance(p.b)) + "×" + mm(p.height) +
               (p.product.empty() ? "" : "（" + p.product + "）");
  s += "\n窓：" + (windows.empty() ? std::string("なし") : windows);
  if (b.spec.under == "storage") s += "\n下に地袋";
  if (b.spec.shelf > 0.0) s += "\n棚等の独立した部分 幅 " + mm(b.spec.shelf);
  return s;
}
const BayWindowInfo* infoOf(const std::vector<BayWindowInfo>& all, const ObjectId& id) {
  for (const BayWindowInfo& b : all)
    if (b.id == id) return &b;
  return nullptr;
}
}  // namespace

std::vector<PermitCheck> bayWindowFloorChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto all = bayWindowsIn(document);
  for (const AreaTable::BayWindowArea& c : areaTable(document).bayWindowAreas) {
    const BayWindowInfo* b = infoOf(all, c.id);
    std::string details = (b ? summary(*b) + "\n" : std::string()) + c.text;
    if (!c.level.empty()) details += "\n" + c.level + " の床面積に足した（面積の表・床面積求積図）。";
    else if (c.floorMm2 <= 0.0) details += "\n求積図の注に、満たした値を出す。";
    for (const std::string& l : c.lookAt) details += "\n見る事：" + l;
    out.push_back({c.name + " の床面積", c.state, details, {c.id}, c.state == "要確認" || (b && !b->problems.empty())});
  }
  return out;
}

std::vector<PermitCheck> bayWindowDaylightChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const BayWindowInfo& b : bayWindowsIn(document)) {
    double projected = 0;
    for (const BayWindowPane& p : b.panes) projected += p.projected * p.height;
    const double opening = b.openingWidth * (b.ceilingZ - b.sillZ - b.spec.ceilingAbove);
    std::string details = "採光・換気の表は、壁の開口（出窓の奥の穴。前面の窓の記号・製品・採光補正係数の持ち主）の幅 × 高さ = " + m2(opening) +
                          " で数える。出窓の窓の鉛直投影（壁に平行な面への投影）は " + m2(projected) + "。";
    const bool small = projected < opening * 0.9 - 1.0;
    if (small)
      details += "\n出窓の窓が壁の開口より 1 割以上小さい：採光の面積が大きめに出るので、開口の採光補正係数の根拠に書いて補正するか、"
                 "窓の寸法を見直す。";
    details += "\n見る事：採光補正係数の水平距離 D は「開口部の直上にある建築物の各部分」から隣地境界線等まで（令20条2項1号）。"
               "出窓の窓でどこから測るか（出窓の屋根の先か）の個別の取扱いは読んだ資料に無い（未確定）。このアプリの試算は、"
               "出窓の屋根も直上の部分に入れて一番小さい比を取る。確認検査機関に確かめる。";
    details += "\n見る事：袖の窓（壁に直角の面）は採光の面積に足していない。";
    out.push_back({b.name + "（採光）", small ? "要確認" : "参考", details, {b.id}, small});
  }
  return out;
}

std::vector<PermitCheck> bayWindowRoofChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto all = bayWindowsIn(document);
  for (const AreaTable::BayWindowArea& c : areaTable(document).bayWindowAreas) {
    const BayWindowInfo* b = infoOf(all, c.id);
    std::string details;
    if (b) {
      details = "屋根：" + roofLabel(b->spec.roof);
      if (b->spec.roof == "lean_to")
        details += "（付け根 " + fl(b->topZ, b->floorLevel) + "、立上り " + mm(b->spec.roofRise) + "、厚さ " + mm(b->spec.roofThickness) +
                   "、出 " + mm(b->spec.roofOverhang) + "）";
      else if (b->spec.roof == "flat")
        details += "（上端 " + fl(b->topZ, b->floorLevel) + "、厚さ " + mm(b->spec.roofThickness) + "、出 " + mm(b->spec.roofOverhang) + "）";
      details += "\n";
    }
    details += c.floorMm2 > 0.0
                   ? "建築面積に入れる " + m2(c.floorMm2) + "：床面積に算入される出窓は建築面積に算入する（" + kanagawa(document) + " p57 2-2-6）。"
                   : "建築面積に入れない：床面積に算入しない出窓（" + kanagawa(document) +
                         " p57 2-2-6 の裏）。出が 50 cm 未満なので、令2条1項2号の「1 m 以上突き出た軒等」にも当たらない。";
    details += "\n屋根の寸法（立上り・厚さ・出）は描くための値で、法令の値ではない。防水・雨仕舞いの納まりは描いていない。";
    out.push_back({c.name + " の屋根・建築面積", c.floorMm2 > 0.0 ? "入れる" : "入れない", details, {c.id}});
  }
  return out;
}

std::vector<PermitCheck> bayWindowEnergyChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const BayWindowInfo& b : bayWindowsIn(document)) {
    const Surfaces s = surfacesOf(b);
    std::string details = "外皮の表には、壁の開口（前面の窓の持ち主）が窓として入っている。出窓の面のうち、袖の窓 " + m2(s.sideWindows) +
                          "・出窓の壁 " + m2(s.walls) + "・台（外気に接する床）" + m2(s.base) + "・屋根 " + m2(s.roof) +
                          " は外皮の表に入っていない（未評価）。";
    details += "\n見る事：出窓の袖・台・屋根を外皮の面積に入れるか、製品（出窓ユニット）の熱貫流率で窓として扱うかを、評価の決まりで確かめて手で足す。";
    details += "\n参考：省エネの床面積は、突出 500 mm 未満かつ下端が床から 300 mm 以上の腰出窓は入れない、の要約がある"
               "（一次資料は読んでいない）。";
    out.push_back({b.name + "（外皮）", "未評価", details, {b.id}});
  }
  return out;
}

std::vector<PermitCheck> bayWindowElevationChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const BayWindowInfo& b : bayWindowsIn(document)) {
    std::string details = "立面に出窓の箱と屋根、断面に台の高さ（" + fl(b.sillZ, b.floorLevel) + "）と出（" + mm(b.spec.depth) +
                          "）がそのまま出ます。前面の窓の建具は出窓の前面に描きます。";
    details += "\n延焼のおそれのある部分：出窓も建築物の部分なので、延焼ラインとの距離は出窓の外面で測る（法2条6号の読み。"
               "本文は「建築物の部分」とだけ言う）。延焼ラインの表のこの開口の距離は、出窓の外形から測っている。";
    details += "\n見る事：延焼のおそれのある部分に掛かる時、出窓の壁・台の下面（軒裏に当たる所）・屋根の防火の仕様は、"
               "入力が無くこのアプリは照らしていない（外壁・軒裏の防火の行は建物の壁と軒だけ）。図と仕様で確かめる。";
    details += "\n見る事：外壁の後退距離（法54条）のある敷地では、横浜市は出窓の外面を「外壁又はこれに代わる柱の面」とみなす"
               "（横浜市建築基準法取扱基準集 5-6 1(1)。後退距離に満たない部分の長さの合計 3 m 以下の緩和は令135条の22 第1号）。"
               "工程 10「外壁の後退距離（法54条）」の行で、出窓の外面から境界線までを測って照らしている。";
    out.push_back({b.name + "（立面・延焼・外壁後退）", "参考", details, {b.id}});
  }
  return out;
}

std::string bayWindowsJson(const Document& document) {
  json list = json::array();
  const auto counts = areaTable(document).bayWindowAreas;
  const auto judged = bayWindowCounts(document);
  for (const BayWindowInfo& b : bayWindowsIn(document)) {
    json windows = json::array();
    for (const BayWindowPane& p : b.panes)
      windows.push_back({{"face", p.face}, {"width", p.a.Distance(p.b)}, {"height", p.height}, {"sill", p.a.Z() - b.sillZ},
                         {"projected_width", p.projected}, {"product", p.product},
                         {"drawn_by_opening", p.face == "front" && b.frontDrawnByOpening}});
    const Surfaces s = surfacesOf(b);
    json one{{"id", b.id}, {"name", b.name}, {"host", b.spec.host}, {"opening", b.openingId}, {"shape", b.spec.shape},
             {"shape_label", shapeLabel(b.spec.shape)}, {"depth", b.spec.depth}, {"inset", b.spec.inset},
             {"thickness", b.spec.thickness}, {"base_thickness", b.spec.baseThickness}, {"ceiling_above", b.spec.ceilingAbove},
             {"roof", b.spec.roof}, {"roof_label", roofLabel(b.spec.roof)}, {"roof_rise", b.spec.roofRise},
             {"roof_thickness", b.spec.roofThickness}, {"roof_overhang", b.spec.roofOverhang}, {"under", b.spec.under},
             {"shelf", {{"width", b.spec.shelf}, {"side", b.spec.shelfSide}}}, {"outer_width", b.outerWidth},
             {"opening_width", b.openingWidth}, {"floor_level", b.floorLevel}, {"sill_z", b.sillZ}, {"ceiling_z", b.ceilingZ},
             {"bottom_z", b.bottomZ}, {"top_z", b.topZ}, {"windows", windows},
             {"envelope", {{"side_windows_m2", s.sideWindows / 1e6}, {"walls_m2", s.walls / 1e6}, {"base_m2", s.base / 1e6},
                           {"roof_m2", s.roof / 1e6}, {"in_envelope_table", false}}},
             {"problems", b.problems}};
    if (b.spec.roomCeiling) one["room_ceiling"] = *b.spec.roomCeiling;
    for (const BayWindowCount& c : judged)
      if (c.id == b.id) {
        json j{{"h", c.h}, {"d", c.d}, {"face_m2", c.faceMm2 / 1e6}, {"window_m2", c.windowMm2 / 1e6},
               {"window_ratio", c.faceMm2 > 0 ? c.windowMm2 / c.faceMm2 : 0.0}, {"height_ok", c.heightOk}, {"depth_ok", c.depthOk},
               {"window_ok", c.windowOk}, {"bay_ceiling", c.bayCeiling}, {"room_ceiling", c.roomCeiling}, {"roof_ok", c.roofOk},
               {"under_ok", c.underOk}, {"counted", c.counted}, {"shelf_m2", c.shelfMm2 / 1e6}, {"state", c.state}, {"text", c.text},
               {"note", c.note}};
        if (c.ceilingOk) j["ceiling_ok"] = *c.ceilingOk;
        else j["ceiling_ok"] = nullptr;
        one["judgement"] = j;
        one["look_at"] = c.lookAt;
      }
    for (const AreaTable::BayWindowArea& c : counts)
      if (c.id == b.id) {
        one["floor_area"] = {{"counted_m2", c.floorMm2 / 1e6}, {"level", c.level}, {"state", c.state}};
        one["building_area"] = {{"counted_m2", c.floorMm2 / 1e6}};
      }
    list.push_back(std::move(one));
  }
  return json{{"bay_windows", list},
              {"text", list.empty() ? "出窓はありません（make_bay_window で、窓の開口に付けます）。"
                                    : "判定は面積の表（area_table）と工程 3・4・6・9・10 の行に入っています。根拠：" + std::string(kNotice) + "、" +
                                          kanagawa(document) + " p34〜35 1-2-10・p57 2-2-6。"}}
      .dump();
}

// ---- The drawings ----

std::vector<draw::Item> bayWindowItems(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                                       std::vector<draw::View::BracingMark>& marks) {
  std::vector<draw::Item> out;
  const bool plan = spec.kind == draw::ViewKind::Plan && storeyPlan(spec) && spec.bracingFloor.empty() && !spec.insulation;
  if (!plan) return out;
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt l = p.Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  const double cutZ = spec.frame.Location().Z();
  for (const BayWindowInfo& b : bayWindowsIn(document)) {
    if (!document.isVisible(b.id)) continue;
    double next = 1e300;
    for (const FloorLevel& l : document.settings().levels)
      if (!isGroundLevelName(l.name) && l.elevation > b.floorLevel + 1.0) next = std::min(next, l.elevation);
    if (cutZ <= b.floorLevel || cutZ >= next - 1.0) continue;
    // The glass of the windows the wall opening's fitting does not draw, where the cut passes through them.
    for (const BayWindowPane& p : b.panes) {
      if (p.face == "front" && b.frontDrawnByOpening) continue;
      if (!(p.a.Z() < cutZ && cutZ < p.a.Z() + p.height)) continue;
      for (const double depth : {p.thickness / 2 - kGlassLines, p.thickness / 2 + kGlassLines}) {
        const gp_Vec in = gp_Vec(p.inward) * depth;
        draw::Item line;
        line.kind = draw::Item::Kind::Line;
        line.pen = draw::Pen::Visible;
        line.points = {uv(gp_Pnt(p.a.X(), p.a.Y(), cutZ).Translated(in)), uv(gp_Pnt(p.b.X(), p.b.Y(), cutZ).Translated(in))};
        out.push_back(line);
      }
    }
    // Its words beside it: what it is, how far it stands out, its base's height.
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    gp_XYZ mid(0, 0, 0);
    for (const gp_Pnt& q : b.outline) {
      const gp_Pnt2d a = uv(gp_Pnt(q.X(), q.Y(), cutZ));
      u0 = std::min(u0, a.X());
      v0 = std::min(v0, a.Y());
      u1 = std::max(u1, a.X());
      v1 = std::max(v1, a.Y());
      mid += q.XYZ();
    }
    mid /= static_cast<double>(b.outline.size());
    std::string words = "出窓 出" + mm(b.spec.depth) + " 台" + fl(b.sillZ, b.floorLevel);
    for (std::size_t at; (at = words.find("−")) != std::string::npos;) words.replace(at, std::string("−").size(), "-");  // DXF / JWW
    draw::View::BracingMark m{uv(gp_Pnt(mid.X(), mid.Y(), cutZ)), words, 2.5};
    m.beside = true;
    m.lo = gp_Pnt2d(u0, v0);
    m.hi = gp_Pnt2d(u1, v1);
    marks.push_back(m);
  }
  return out;
}

std::string bayWindowInsulationNote(const Document& document, double floorLevel, bool plan) {
  std::string names;
  std::vector<OpeningRow> rows;
  for (const BayWindowInfo& b : bayWindowsIn(document)) {
    if (!document.isVisible(b.id) || (!std::isnan(floorLevel) && std::abs(b.floorLevel - floorLevel) > 600.0)) continue;
    if (rows.empty()) rows = openingSchedule(document).rows;
    std::string mark;
    for (const OpeningRow& r : rows)
      if (r.host == b.spec.host && r.openingId == b.openingId) mark = r.mark;
    names += (names.empty() ? "" : "・") + b.name + (mark.empty() ? "" : "（" + mark + "）");
  }
  if (names.empty()) return {};
  return names + "：出窓の床・天井・袖壁の断熱は未入力" +
         (plan ? "。断熱ラインは外壁の通りに描いています（出窓の外へは回していません）。" : "（この表に入っていません）。");
}

// ---- For the openings' symbols, the fittings' solids and the 延焼ライン ----

BayWindowFronts bayWindowFronts(const Document& document) {
  BayWindowFronts out;
  for (const BayWindowInfo& b : bayWindowsIn(document)) {
    BayWindowFronts::Front f;
    f.out = b.out;
    f.thickness = b.spec.thickness;
    for (const BayWindowPane& p : b.panes) {
      if (p.face != "front") continue;
      f.drawn = true;
      f.outer = gp_Pnt((p.a.X() + p.b.X()) / 2, (p.a.Y() + p.b.Y()) / 2, 0);
      f.width = p.a.Distance(p.b);
      f.height = p.height;
      f.bottom = p.a.Z();
    }
    out.fronts[{b.spec.host, b.openingId}] = f;
  }
  return out;
}

bool BayWindowFronts::adjust(const ObjectId& host, Modeler::OpeningInfo& o) const {
  if (fronts.empty()) return true;
  const auto it = fronts.find({host, o.id});
  if (it == fronts.end()) return true;
  const Front& f = it->second;
  if (!f.drawn) return false;
  // On the bay's front: its outer face when the opening was cut from outside, else its inner face.
  const bool cutSide = gp_Vec(f.out).Dot(gp_Vec(o.normal)) > 0;
  const gp_Vec back = gp_Vec(f.out) * (cutSide ? 0.0 : -f.thickness);
  o.center = gp_Pnt(f.outer.X() + back.X(), f.outer.Y() + back.Y(), f.bottom + f.height / 2);
  o.sill += f.bottom - o.bottom;
  o.bottom = f.bottom;
  o.width = f.width;
  o.height = f.height;
  o.depth = f.thickness;
  return true;
}

std::vector<draw::FittingSolid> bayWindowFittings(const Document& document, const std::set<std::string>* only, draw::FittingUse use) {
  std::vector<draw::FittingSolid> out;
  for (const BayWindowInfo& b : bayWindowsIn(document)) {
    if (only ? !(only->count(b.spec.host) || only->count(b.id)) : !document.isVisible(b.id)) continue;
    if (!document.isVisible(b.id)) continue;
    for (const BayWindowPane& p : b.panes) {
      if (p.face == "front" && b.frontDrawnByOpening) continue;
      const double w = p.a.Distance(p.b), h = p.height, t = p.thickness, z0 = p.a.Z();
      if (w <= 2 * kFrame + 10 || h <= 2 * kFrame + 10) continue;
      const gp_Vec dir = gp_Vec(p.a, p.b).Normalized(), in(p.inward);
      // Lane sashmodel1: a FIX put together from the sash's section, as the walls' windows are; too small for one: boxes.
      SashSolidsAsk ask;
      ask.sash.way = SashWay::Fixed, ask.sash.W = w, ask.sash.H = h;
      const double fin = std::min(34.0, t / 4), room = t - fin - draw::kSashFin;
      ask.wallFace = draw::kSashFin + fin, ask.trimInto = room > 5.0 ? room + 10.0 : 0.0;
      draw::sashFor(use, ask);
      const gp_Vec right = gp_Vec(0, 0, 1).Crossed(in);  // as seen from the room
      if (draw::putSash(ask, (right.Dot(dir) > 0 ? p.a : p.b).Translated(in * (fin + draw::kSashFin)), right, b.spec.host, b.openingId, out)) continue;
      const auto box = [&](double s0, double s1, double za, double zb, double d0, double d1) {
        std::vector<gp_Pnt> q;
        for (const auto& [s, d] : {std::pair{s0, d0}, std::pair{s1, d0}, std::pair{s1, d1}, std::pair{s0, d1}}) {
          const gp_Pnt at = p.a.Translated(dir * s + in * d);
          q.push_back(gp_Pnt(at.X(), at.Y(), za));
        }
        return prism(std::move(q), gp_Vec(0, 0, zb - za));
      };
      const auto add = [&](const TopoDS_Shape& shape, const char* part) {
        if (!shape.IsNull()) out.push_back({shape, part, b.spec.host, b.openingId});
      };
      add(box(0, kFrame, z0, z0 + h, 0, t), "frame");
      add(box(w - kFrame, w, z0, z0 + h, 0, t), "frame");
      add(box(kFrame, w - kFrame, z0, z0 + kFrame, 0, t), "frame");
      add(box(kFrame, w - kFrame, z0 + h - kFrame, z0 + h, 0, t), "frame");
      add(box(kFrame, w - kFrame, z0 + kFrame, z0 + h - kFrame, t / 2 - kGlass / 2, t / 2 + kGlass / 2), "glass");
    }
  }
  return out;
}

std::vector<gp_Pnt> bayWindowOutlineAt(const Document& document, const ObjectId& host, const std::string& openingId) {
  for (const Object& o : document.objects()) {
    if (attributeOf(o, "kind") != kKind || attributeOf(o, "host") != host || attributeOf(o, "opening") != openingId) continue;
    if (const auto b = bayWindowOf(document, o)) return b->outline;
  }
  return {};
}
}  // namespace sbr::doc
