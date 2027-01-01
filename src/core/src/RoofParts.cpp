// The parts on a roof (RoofParts.h, docs/lanes/roofparts1.md).
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/RoofPartsJson.h"

#include <algorithm>
#include <cmath>
#include <map>

#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepLib.hxx>
#include <BRep_Builder.hxx>
#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <TopTools_ListOfShape.hxx>
#include <gp_Lin.hxx>
#include <gp_Pln.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofPlan.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
using Ring = std::vector<gp_Pnt>;

constexpr double kDrop = 20.0;  // a gutter's rim below the roof's upper edge

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%g", std::round(v * 10.0) / 10.0);
  return text;
}
std::string metres(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.1f m", v / 1000.0);
  return text;
}
double tidy(double v) {  // (a shape made again gives the same text)
  const double r = std::round(v * 1000.0) / 1000.0;
  return r == 0.0 ? 0.0 : r;
}
json pointJson(const gp_Pnt& p) { return json::array({tidy(p.X()), tidy(p.Y()), tidy(p.Z())}); }
std::optional<gp_Pnt> pointFrom(const json& j) {
  if (!j.is_array() || j.size() < 2 || !j[0].is_number() || !j[1].is_number()) return std::nullopt;
  return gp_Pnt(j[0].get<double>(), j[1].get<double>(), j.size() > 2 && j[2].is_number() ? j[2].get<double>() : 0.0);
}

// --- the roof as read ------------------------------------------------------------------------------------------------
struct Run {  // a straight line of the roof, once over its length
  RoofLineKind kind;
  gp_Pnt a, b;
  gp_XY u, out;  // along it; its way out in plan (a ridge: across it)
  double length = 0;
};
gp_XY plan(const gp_Pnt& p) { return gp_XY(p.X(), p.Y()); }
bool inLoop(const std::vector<gp_XY>& loop, const gp_XY& p) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].Y() > p.Y()) != (loop[j].Y() > p.Y()) &&
        p.X() < (loop[j].X() - loop[i].X()) * (p.Y() - loop[i].Y()) / (loop[j].Y() - loop[i].Y()) + loop[i].X())
      in = !in;
  return in;
}
bool covers(const RoofSlope& s, const gp_XY& p) {
  if (s.loops.empty() || !inLoop(s.loops.front(), p)) return false;
  for (std::size_t i = 1; i < s.loops.size(); ++i)
    if (inLoop(s.loops[i], p)) return false;
  return true;
}
double zOf(const RoofSlope& s, const gp_XY& p) { return s.a * p.X() + s.b * p.Y() + s.c; }
bool samePlane(const RoofSlope& s, const RoofSlope& t) {
  return std::abs(s.a - t.a) < 1e-4 && std::abs(s.b - t.b) < 1e-4 && std::abs(zOf(s, s.loops.front().front()) - zOf(t, s.loops.front().front())) < 1.0;
}
struct Read {
  std::vector<Run> runs;
  std::vector<RoofSlope> own, others;
  const RoofSlope* at(const gp_XY& p) const {
    for (const RoofSlope& s : own)
      if (covers(s, p)) return &s;
    return nullptr;
  }
  bool inPlaneOf(const RoofSlope& s, const gp_XY& p) const {
    return std::any_of(own.begin(), own.end(), [&](const RoofSlope& t) { return samePlane(s, t) && covers(t, p); });
  }
  bool under(const gp_XY& p, double z) const {
    return std::any_of(others.begin(), others.end(), [&](const RoofSlope& s) { return covers(s, p) && zOf(s, p) > z + 5.0; });
  }
};
Read readRoof(const Document& document, const ObjectId& roof) {
  Read out;
  RoofReading all = roofReading(document, roof);
  for (RoofSlope& s : all.slopes) (s.roof == roof ? out.own : out.others).push_back(std::move(s));
  for (const RoofLine& l : all.lines) {
    if (l.roof != roof || (l.kind != RoofLineKind::Eave && l.kind != RoofLineKind::High && l.kind != RoofLineKind::Ridge)) continue;
    Run r{l.kind, l.a, l.b, plan(l.b) - plan(l.a), {}, 0};
    r.length = r.u.Modulus();
    if (r.length < 50.0) continue;
    r.u /= r.length;
    // Pieces side by side on one line (part of it under a higher roof): one run.
    bool joined = false;
    for (Run& q : out.runs) {
      if (q.kind != r.kind || std::abs(q.u.Crossed(r.u)) > 1e-4 || std::abs(q.a.Z() - r.a.Z()) > 1.0) continue;
      const gp_XY from = plan(q.a);
      if (std::abs(q.u.Crossed(plan(r.a) - from)) > 1.0) continue;
      double s = q.u.Dot(plan(r.a) - from), t = q.u.Dot(plan(r.b) - from);
      if (s > t) std::swap(s, t);
      if (s > q.length + 1.0 || t < -1.0) continue;
      const double lo = std::min(0.0, s), hi = std::max(q.length, t);
      const gp_XY a = from + q.u * lo, b = from + q.u * hi;
      q.a = gp_Pnt(a.X(), a.Y(), q.a.Z());
      q.b = gp_Pnt(b.X(), b.Y(), q.a.Z());
      q.length = hi - lo;
      joined = true;
      break;
    }
    if (!joined) out.runs.push_back(r);
  }
  for (Run& r : out.runs) {
    r.out = gp_XY(r.u.Y(), -r.u.X());
    const gp_XY mid = (plan(r.a) + plan(r.b)) / 2;
    if (r.kind != RoofLineKind::Ridge) {
      // (an eave's middle may be where nothing is: any place along it that has the slope on one side)
      for (const double t : {0.5, 0.25, 0.75, 0.1, 0.9}) {
        const gp_XY p = plan(r.a) + r.u * (t * r.length);
        const bool one = out.at(p + r.out * 5.0) != nullptr, other = out.at(p - r.out * 5.0) != nullptr;
        if (one == other) continue;
        if (one) r.out.Reverse();
        break;
      }
    }
    (void)mid;
  }
  return out;
}

const char* lineName(RoofLineKind k) { return k == RoofLineKind::Eave ? "eave" : k == RoofLineKind::High ? "high" : "ridge"; }
bool lineSuits(const std::string& kind, RoofLineKind k) {
  if (kind == "ridge_vent") return k == RoofLineKind::Ridge || k == RoofLineKind::High;
  if (kind == "skylight") return false;
  return k == RoofLineKind::Eave;
}

// The run a part is along: the nearest of its kind and way; `free`: any that suits the part (it was moved there).
const Run* runFor(const Read& roof, const RoofPartSpec& s, const gp_XY& at, const gp_XY& way, bool free) {
  const Run* best = nullptr;
  double near = 1e300;
  for (const Run& r : roof.runs) {
    if (!lineSuits(s.kind, r.kind)) continue;
    if (!free) {
      if (s.line != lineName(r.kind)) continue;
      const bool ridge = r.kind == RoofLineKind::Ridge;
      const double same = ridge ? std::abs(way.Dot(r.u)) : way.Dot(r.out);
      if (same < 0.9998) continue;  // about 1°
    }
    const double t = std::clamp(r.u.Dot(at - plan(r.a)), 0.0, r.length);
    const double d = (plan(r.a) + r.u * t - at).Modulus();
    if (d < near) near = d, best = &r;
  }
  return best;
}

// --- solids ----------------------------------------------------------------------------------------------------------
TopoDS_Face polygon(const Ring& ring) {
  BRepBuilderAPI_MakePolygon wire;
  for (const gp_Pnt& p : ring) wire.Add(p);
  wire.Close();
  BRepBuilderAPI_MakeFace face(wire.Wire(), Standard_True);
  return face.IsDone() ? face.Face() : TopoDS_Face();
}
// Rings of the same number of points joined one to the next, the ends closed.
TopoDS_Shape tube(const std::vector<Ring>& rings) {
  BRepBuilderAPI_Sewing sew(1e-4);
  const auto add = [&](const Ring& r) {
    const TopoDS_Face f = polygon(r);
    if (!f.IsNull()) sew.Add(f);
    return !f.IsNull();
  };
  if (!add(rings.front()) || !add(rings.back())) return {};
  for (std::size_t k = 0; k + 1 < rings.size(); ++k)
    for (std::size_t i = 0; i < rings[k].size(); ++i) {
      const std::size_t j = (i + 1) % rings[k].size();
      if (!add({rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]})) return {};
    }
  sew.Perform();
  TopExp_Explorer shell(sew.SewedShape(), TopAbs_SHELL);
  if (!shell.More()) return {};
  BRepBuilderAPI_MakeSolid made(TopoDS::Shell(shell.Current()));
  if (!made.IsDone()) return {};
  TopoDS_Solid solid = made.Solid();
  if (!BRepLib::OrientClosedSolid(solid)) return {};
  return solid;
}
TopoDS_Shape together(const std::vector<TopoDS_Shape>& all) {
  if (all.size() == 1) return all.front();
  TopoDS_Compound c;
  BRep_Builder b;
  b.MakeCompound(c);
  for (const TopoDS_Shape& s : all) b.Add(c, s);
  return c;
}
// A box about `c`: half sizes along x, y and from z0 to z1 along z.
TopoDS_Shape block(const gp_Pnt& c, const gp_Vec& x, const gp_Vec& y, const gp_Vec& z, double hx, double hy, double z0, double z1) {
  const auto ring = [&](double h) {
    return Ring{c.Translated(x * -hx + y * -hy + z * h), c.Translated(x * hx + y * -hy + z * h), c.Translated(x * hx + y * hy + z * h),
                c.Translated(x * -hx + y * hy + z * h)};
  };
  return tube({ring(z0), ring(z1)});
}

struct Made {
  TopoDS_Shape shape;
  std::vector<std::pair<Ring, bool>> plan;
  double length = 0;
  int count = 0;
  std::optional<gp_Pnt> foot;
  bool ground = false;
  std::string lost;  // why it cannot be made
};
gp_Pnt on(const gp_XY& p, double z) { return gp_Pnt(p.X(), p.Y(), z); }

// --- 軒樋 ------------------------------------------------------------------------------------------------------------
// (out from the eave's edge, up from the rim)
std::vector<std::array<double, 2>> gutterSection(const RoofPartSpec& s) {
  std::vector<std::array<double, 2>> out;
  const double wall = 3.0;
  if (s.shape == "box") {
    const double w = s.width, h = s.height;
    return {{0, 0}, {0, -h}, {w, -h}, {w, 0}, {w - wall, 0}, {w - wall, -h + wall}, {wall, -h + wall}, {wall, 0}};
  }
  const double r = s.width / 2;
  for (int i = 0; i <= 8; ++i) out.push_back({r - r * std::cos(M_PI * i / 8), -r * std::sin(M_PI * i / 8)});
  for (int i = 8; i >= 0; --i) out.push_back({r - (r - wall) * std::cos(M_PI * i / 8), -(r - wall) * std::sin(M_PI * i / 8)});
  return out;
}
double gutterDepth(const RoofPartSpec& s) { return s.shape == "box" ? s.height : s.width / 2; }

struct Gutter {
  const Run* run;
  const RoofPartSpec* spec;
};
// How far each end goes on, by the way out, to meet the gutter round the corner in one mitre (0: square).
double mitre(const Gutter& g, bool atEnd, const std::vector<Gutter>& all) {
  if ((atEnd ? g.spec->end : g.spec->start) > 0.0) return 0.0;
  const gp_Pnt& corner = atEnd ? g.run->b : g.run->a;
  const gp_XY e = g.run->u * (atEnd ? 1.0 : -1.0);
  for (const Gutter& o : all) {
    if (o.run == g.run) continue;
    const bool there = o.run->a.Distance(corner) < 5.0 && o.spec->start <= 0.0, end = o.run->b.Distance(corner) < 5.0 && o.spec->end <= 0.0;
    if (!there && !end) continue;
    const double across = e.Dot(o.run->out);
    if (std::abs(across) < 0.05) continue;
    return (1.0 - g.run->out.Dot(o.run->out)) / across;
  }
  return 0.0;
}
Made makeGutter(const Gutter& g, const std::vector<Gutter>& all) {
  Made m;
  const RoofPartSpec& s = *g.spec;
  const double from = std::max(0.0, s.start), to = g.run->length - std::max(0.0, s.end);
  if (to - from < 50.0) {
    m.lost = "軒先の長さより、両端から離す長さが大きい";
    return m;
  }
  const double z = g.run->a.Z() - kDrop, k0 = mitre(g, false, all), k1 = mitre(g, true, all);
  Ring a, b;
  for (const auto& p : gutterSection(s)) {
    a.push_back(on(plan(g.run->a) + g.run->u * (from - p[0] * k0) + g.run->out * p[0], z + p[1]));
    b.push_back(on(plan(g.run->a) + g.run->u * (to + p[0] * k1) + g.run->out * p[0], z + p[1]));
  }
  m.shape = tube({a, b});
  const double w = s.width;
  const auto edge = [&](double t, double d) { return on(plan(g.run->a) + g.run->u * t + g.run->out * d, z); };
  m.plan.push_back({{edge(from, 0), edge(to, 0), edge(to + w * k1, w), edge(from - w * k0, w)}, true});
  m.length = to - from;
  return m;
}

// --- 竪樋 ------------------------------------------------------------------------------------------------------------
double groundZ(const Document& document) {
  for (const FloorLevel& l : document.settings().levels)
    if (isGroundLevelName(l.name)) return l.elevation;
  return 0.0;
}
struct Walls {  // to find the wall's face in from an eave
  std::vector<std::pair<Bnd_Box, TopoDS_Shape>> all;
  explicit Walls(const Document& document) {
    for (const Object& o : document.objects()) {
      if (attr(o, "kind") != "wall" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
      Bnd_Box box = document.worldBounds(o);
      if (!box.IsVoid()) all.emplace_back(box, document.worldShape(o));
    }
  }
  std::optional<double> hit(const gp_Pnt& from, const gp_XY& way, double most) const {
    std::optional<double> best;
    const gp_Lin ray(from, gp_Dir(way.X(), way.Y(), 0));
    for (const auto& [box, shape] : all) {
      if (box.IsOut(ray)) continue;
      IntCurvesFace_ShapeIntersector cross;
      cross.Load(shape, 1e-6);
      cross.Perform(ray, 0.0, best.value_or(most));
      for (int i = 1; cross.IsDone() && i <= cross.NbPnt(); ++i) best = std::min(best.value_or(most), cross.WParameter(i));
    }
    return best;
  }
};
Made makeDownspout(const Document& document, const Read& roof, const Run& run, const RoofPartSpec& s, const gp_XY& at, const std::vector<Gutter>& gutters,
                   const Walls& walls) {
  Made m;
  const double r = s.width / 2;
  const double t = std::clamp(run.u.Dot(at - plan(run.a)), std::min(r + 10.0, run.length / 2), std::max(run.length - r - 10.0, run.length / 2));
  const gp_XY edge = plan(run.a) + run.u * t;
  double out = r + 10.0, top = run.a.Z() - kDrop;
  for (const Gutter& g : gutters)
    if (g.run == &run) out = g.spec->width / 2, top -= gutterDepth(*g.spec) - 1.0;
  const double ground = groundZ(document);
  if (top - ground < 300.0) {
    m.lost = "軒が地面（GL）より 300 mm 以上高くない";
    return m;
  }
  // What is under a place: a lower roof, or the ground.
  const auto below = [&](const gp_XY& p) {
    double z = ground;
    bool onGround = true;
    for (const RoofSlope& o : roof.others)
      if (covers(o, p) && zOf(o, p) < top - 300.0 && zOf(o, p) > z) z = zOf(o, p) + 30.0, onGround = false;
    return std::make_pair(z, onGround);
  };
  double in = -out;  // from the edge in to the pipe's centre
  if (s.offset) {
    in = *s.offset;
  } else {
    // The wall's face in from the edge: near the eave first; then the nearest over the height the pipe comes down.
    const double reach = 3000.0;
    std::optional<double> wall;
    const auto look = [&](double z) {
      if (const auto d = walls.hit(on(edge, z), run.out * -1.0, wall.value_or(reach))) wall = std::min(wall.value_or(reach), *d);
    };
    for (const double d : {300.0, 700.0, 1200.0})
      if (top - d > ground + 50.0) look(top - d);
    const auto centre = [&] { return wall ? *wall - r - 30.0 : -out; };
    const double z0 = below(edge - run.out * centre()).first;
    for (int i = 1; i <= 5; ++i) look(z0 + (top - 200.0 - z0) * i / 6.0);
    in = centre();
  }
  const gp_XY foot = edge - run.out * in;
  const auto [z, onGround] = below(foot);
  const gp_Pnt p0 = on(edge + run.out * out, top);
  std::vector<gp_Pnt> path{p0};
  const double across = std::abs(in + out);
  if (across > 5.0) {
    const double drop = 80.0, slant = std::min(across * 0.6, std::max(20.0, (top - drop - z) / 2));
    path.push_back(p0.Translated(gp_Vec(0, 0, -drop)));
    path.push_back(on(foot, top - drop - slant));
  }
  path.push_back(on(across > 5.0 ? foot : plan(p0), z));
  if (path[path.size() - 2].Z() - path.back().Z() < 50.0) {
    m.lost = "下の屋根や地面までの高さが足りない";
    return m;
  }
  // The pipe: its section at each end square, at each turn on the plane half way.
  const gp_Vec side(run.u.X(), run.u.Y(), 0);  // every turn is in the plane across this
  const int n = s.shape == "square" ? 4 : 12;
  std::vector<Ring> rings;
  for (std::size_t i = 0; i < path.size(); ++i) {
    const gp_Vec before = i ? gp_Vec(gp_Dir(gp_Vec(path[i - 1], path[i]))) : gp_Vec(0, 0, -1);
    const gp_Vec after = i + 1 < path.size() ? gp_Vec(gp_Dir(gp_Vec(path[i], path[i + 1]))) : before;
    const gp_Vec half = i ? before + after : after;
    const gp_Vec normal = side.Crossed(before);
    Ring ring;
    for (int k = 0; k < n; ++k) {
      const double angle = 2 * M_PI * k / n + (n == 4 ? M_PI / 4 : 0.0), size = n == 4 ? r * std::sqrt(2.0) : r;
      const gp_Vec v = side * (size * std::cos(angle)) + normal * (size * std::sin(angle));
      ring.push_back(path[i].Translated(v - before * (v.Dot(half) / before.Dot(half))));
    }
    rings.push_back(std::move(ring));
  }
  m.shape = tube(rings);
  for (std::size_t i = 1; i < path.size(); ++i) m.length += path[i - 1].Distance(path[i]);
  m.foot = path.back();
  m.ground = onGround;
  const gp_XY c = plan(path.back()), x = run.u * r, y = run.out * r;
  m.plan.push_back({{on(c - x - y, z), on(c + x - y, z), on(c + x + y, z), on(c - x + y, z)}, true});
  if (across > 5.0) m.plan.push_back({{p0, path.back()}, false});
  return m;
}

// --- トップライト ----------------------------------------------------------------------------------------------------
struct Opening {
  gp_Pnt c;          // on the roof's upper surface
  gp_Vec x, y, z;    // across the fall, up the slope, out of it
  double hx = 0, hy = 0;
  Ring corners() const {
    return {c.Translated(x * -hx + y * -hy), c.Translated(x * hx + y * -hy), c.Translated(x * hx + y * hy), c.Translated(x * -hx + y * hy)};
  }
  bool holds(const gp_XY& p, double more) const {
    const gp_XY d = p - plan(c);
    const gp_XY u(x.X(), x.Y()), v(y.X(), y.Y());
    return std::abs(d.Dot(u)) < hx + more && std::abs(d.Dot(v)) / v.SquareModulus() < hy + more;
  }
};
Opening openingAt(const RoofSlope& s, const RoofPartSpec& p, const gp_XY& at, const gp_Vec& levelWay) {
  Opening o;
  o.c = on(at, zOf(s, at));
  o.z = gp_Vec(gp_Dir(-s.a, -s.b, 1.0));
  const double pitch = std::hypot(s.a, s.b);
  o.x = pitch < 1e-3 ? levelWay : gp_Vec(gp_Dir(-s.b, s.a, 0.0)) * -1.0;
  o.y = o.z.Crossed(o.x);
  o.hx = p.width / 2;
  o.hy = p.length / 2;
  return o;
}
constexpr double kClear = 50.0;  // of roof left round an opening
Made makeSkylight(const Opening& o, double thickness, const RoofPartSpec& s) {
  Made m;
  const double wall = 45.0, inner = 20.0;
  // The frame through the roof and above it, with the pane in its top.
  const gp_Vec x = o.x, y = o.y, z = o.z;
  std::vector<TopoDS_Shape> parts;
  // Lane sashshape3 (docs/lanes/sashshape3.md): by its usual parts, where the curb is high enough for them, in the same outline and with
  // the same clear opening: the curb (立上り枠), a ledge on it for the glass, the two panes with the spacer between, the metal that
  // holds them down. What laps onto the roofing (水切り) is the product's: not drawn.
  if (s.height >= 60.0 && o.hx > 120.0 && o.hy > 120.0) {
    const auto ring = [&](double out, double in, double low, double high) {  // `out`, `in`: from the opening's edges
      const double t = (in - out) / 2;
      for (const double side : {-1.0, 1.0}) {
        parts.push_back(block(o.c.Translated(y * (side * (o.hy - out - t))), x, y, z, o.hx - out, t, low, high));
        parts.push_back(block(o.c.Translated(x * (side * (o.hx - out - t))), x, y, z, t, o.hy - in, low, high));
      }
    };
    const double top = s.height, curb = 30.0, cap = 6.0, pane = 6.0, air = 12.0, glass = top - cap;
    ring(0.0, curb, -thickness, glass), ring(curb, wall, glass - 2 * pane - air - 12.0, glass - 2 * pane - air);
    ring(0.0, wall, glass, top);
    for (const double up : {glass - 2 * pane - air, glass - pane}) parts.push_back(block(o.c, x, y, z, o.hx - curb, o.hy - curb, up, up + pane));
    ring(curb + 3.0, curb + 11.0, glass - pane - air, glass - pane);
    for (const TopoDS_Shape& p : parts)
      if (p.IsNull()) return m;
    m.shape = together(parts);
    m.plan.push_back({o.corners(), true});
    m.count = 1;
    return m;
  }
  parts.push_back(block(o.c.Translated(y * (-o.hy + wall / 2)), x, y, z, o.hx, wall / 2, -thickness, s.height));
  parts.push_back(block(o.c.Translated(y * (o.hy - wall / 2)), x, y, z, o.hx, wall / 2, -thickness, s.height));
  parts.push_back(block(o.c.Translated(x * (-o.hx + wall / 2)), x, y, z, wall / 2, o.hy - wall, -thickness, s.height));
  parts.push_back(block(o.c.Translated(x * (o.hx - wall / 2)), x, y, z, wall / 2, o.hy - wall, -thickness, s.height));
  parts.push_back(block(o.c, x, y, z, o.hx - wall, o.hy - wall, s.height - inner, s.height));
  for (const TopoDS_Shape& p : parts)
    if (p.IsNull()) return m;
  m.shape = together(parts);
  m.plan.push_back({o.corners(), true});
  m.count = 1;
  return m;
}

// --- 雪止め ----------------------------------------------------------------------------------------------------------
// Where a line on a slope is on the roof (and off its openings), from `from` to `to` along it.
std::vector<std::array<double, 2>> partsOnSlope(const Read& roof, const RoofSlope& slope, const std::vector<Opening>& openings, const gp_XY& at,
                                                const gp_XY& u, double from, double to) {
  std::vector<double> cuts{from, to};
  const auto cross = [&](const gp_XY& p, const gp_XY& q) {
    const gp_XY e = q - p;
    const double c = u.Crossed(e);
    if (std::abs(c) < 1e-9) return;
    const double t = (p - at).Crossed(e) / c, w = (p - at).Crossed(u) / c;
    if (t > from && t < to && w >= -1e-9 && w <= 1 + 1e-9) cuts.push_back(t);
  };
  for (const RoofSlope& s : roof.own)
    if (samePlane(slope, s))
      for (const auto& loop : s.loops)
        for (std::size_t i = 0; i < loop.size(); ++i) cross(loop[i], loop[(i + 1) % loop.size()]);
  for (const Opening& o : openings) {
    const Ring c = o.corners();
    for (std::size_t i = 0; i < 4; ++i) cross(plan(c[i]), plan(c[(i + 1) % 4]));
  }
  std::sort(cuts.begin(), cuts.end());
  std::vector<std::array<double, 2>> out;
  for (std::size_t i = 0; i + 1 < cuts.size(); ++i) {
    if (cuts[i + 1] - cuts[i] < 0.5) continue;
    const gp_XY mid = at + u * ((cuts[i] + cuts[i + 1]) / 2);
    if (!roof.inPlaneOf(slope, mid) || std::any_of(openings.begin(), openings.end(), [&](const Opening& o) { return o.holds(mid, 0.0); })) continue;
    if (!out.empty() && cuts[i] - out.back()[1] < 1.0) out.back()[1] = cuts[i + 1];
    else out.push_back({cuts[i], cuts[i + 1]});
  }
  return out;
}
Made makeSnowGuard(const Read& roof, const Run& run, const RoofPartSpec& s, const std::vector<Opening>& openings) {
  Made m;
  const RoofSlope* slope = nullptr;
  for (const double t : {0.5, 0.25, 0.75, 0.1, 0.9})
    if (!slope) slope = roof.at(plan(run.a) + run.u * (t * run.length) - run.out * 5.0);
  if (!slope) {
    m.lost = "軒先の屋根面が読めない";
    return m;
  }
  const double pitch = std::hypot(slope->a, slope->b), cosine = 1.0 / std::hypot(1.0, pitch);
  const gp_Vec x(run.u.X(), run.u.Y(), 0), z(gp_Dir(-slope->a, -slope->b, 1.0));
  gp_Vec y = z.Crossed(x);
  if (y.X() * run.out.X() + y.Y() * run.out.Y() > 0) y.Reverse();  // up the slope
  std::vector<TopoDS_Shape> parts;
  for (int row = 0; row < s.rows; ++row) {
    const gp_XY at = plan(run.a) - run.out * ((s.up + row * s.rowPitch) * cosine);
    for (const auto& piece : partsOnSlope(roof, *slope, openings, at, run.u, std::max(0.0, s.start), run.length - std::max(0.0, s.end))) {
      const double l = piece[1] - piece[0];
      if (l < 100.0) continue;
      const auto place = [&](double t) { return on(at + run.u * t, zOf(*slope, at + run.u * t)); };
      if (s.shape == "clip") {
        // Clips at even steps, the ends of the row half a step off.
        const int n = std::max(1, static_cast<int>(std::floor(l / s.spacing + 1e-6)));
        for (int i = 0; i < n; ++i) {
          const gp_Pnt c = place((piece[0] + piece[1]) / 2 + (i - (n - 1) / 2.0) * s.spacing);
          parts.push_back(block(c, x, y, z, s.width / 2, 20.0, 0.0, s.height));
          const gp_Pnt a = c.Translated(x * (-s.width / 2)), b = c.Translated(x * (s.width / 2));
          m.plan.push_back({{a, b}, false});
          ++m.count;
        }
      } else {
        const double wall = 4.0, h = s.height, w = s.width;
        const std::array<std::array<double, 2>, 6> section{{{0, 0}, {w, 0}, {w, wall}, {wall, wall}, {wall, h}, {0, h}}};
        Ring a, b;
        for (const auto& p : section) {
          a.push_back(place(piece[0]).Translated(y * p[0] + z * p[1]));
          b.push_back(place(piece[1]).Translated(y * p[0] + z * p[1]));
        }
        parts.push_back(tube({a, b}));
        m.plan.push_back({{place(piece[0]), place(piece[1])}, false});
        ++m.count;
      }
      m.length += l;
    }
  }
  if (parts.empty() || std::any_of(parts.begin(), parts.end(), [](const TopoDS_Shape& p) { return p.IsNull(); })) {
    m.lost = "軒先から " + mm(s.up) + " mm 上がった所に屋根の面が無い";
    m.plan.clear();
    return m;
  }
  m.shape = together(parts);
  return m;
}

// --- 換気棟 ----------------------------------------------------------------------------------------------------------
Made makeRidgeVent(const Read& roof, const Run& run, const RoofPartSpec& s, const gp_XY& at) {
  Made m;
  const double l = s.length > 0 ? std::min(s.length, run.length) : run.length;
  const double c = std::clamp(run.u.Dot(at - plan(run.a)), l / 2, run.length - l / 2);
  const gp_XY mid = plan(run.a) + run.u * c;
  const double z = run.a.Z() + (run.b.Z() - run.a.Z()) * c / run.length;
  // Down each side that has a slope, as steep as it.
  std::vector<std::array<double, 2>> under, over;
  const RoofSlope* left = roof.at(mid - run.out * 5.0);
  const RoofSlope* right = roof.at(mid + run.out * 5.0);
  if (left) under.push_back({-s.width, zOf(*left, mid - run.out * s.width) - z});
  under.push_back({0, 0});
  if (right) under.push_back({s.width, zOf(*right, mid + run.out * s.width) - z});
  if (under.size() < 2) {
    m.lost = "棟の両側の屋根面が読めない";
    return m;
  }
  for (auto it = under.rbegin(); it != under.rend(); ++it) over.push_back({(*it)[0], (*it)[1] + s.height});
  under.insert(under.end(), over.begin(), over.end());
  Ring a, b;
  for (const auto& p : under) {
    a.push_back(on(mid - run.u * (l / 2) + run.out * p[0], z + p[1]));
    b.push_back(on(mid + run.u * (l / 2) + run.out * p[0], z + p[1]));
  }
  m.shape = tube({a, b});
  const double d0 = left ? -s.width : 0.0, d1 = right ? s.width : 0.0;
  const auto corner = [&](double t, double d) { return on(mid + run.u * t + run.out * d, z); };
  m.plan.push_back({{corner(-l / 2, d0), corner(l / 2, d0), corner(l / 2, d1), corner(-l / 2, d1)}, true});
  m.length = l;
  return m;
}

// The spec as kept on an object.
std::optional<RoofPartSpec> storedSpec(const Object& o) {
  if (!o.attributes.count(kRoofPart)) return std::nullopt;
  const json j = json::parse(attr(o, kRoofPart), nullptr, false);
  if (!j.is_object()) return std::nullopt;
  const std::string kind = j.value("kind", std::string());
  if (!isRoofPartKind(kind)) return std::nullopt;
  const auto spec = roofPartFrom(j, roofPartDefaults(kind));
  if (!spec) return std::nullopt;
  return *spec;
}
std::array<double, 2> xy(const gp_XY& p) { return {tidy(p.X()), tidy(p.Y())}; }
}  // namespace

const std::vector<std::string>& roofPartKinds() {
  static const std::vector<std::string> kinds{"roof_gutter", "downspout", "snow_guard", "skylight", "ridge_vent"};
  return kinds;
}
bool isRoofPartKind(const std::string& kind) {
  const auto& all = roofPartKinds();
  return std::find(all.begin(), all.end(), kind) != all.end();
}
const char* roofPartWord(const std::string& kind) {
  return kind == "roof_gutter" ? "軒樋" : kind == "downspout" ? "竪樋" : kind == "snow_guard" ? "雪止め" : kind == "skylight" ? "トップライト"
       : kind == "ridge_vent" ? "換気棟" : "屋根の部品";
}

RoofPartSpec roofPartDefaults(const std::string& kind) {
  RoofPartSpec s;
  s.kind = kind;
  if (kind == "roof_gutter") s.shape = "half", s.width = 105, s.height = 90;
  if (kind == "downspout") s.shape = "round", s.width = 60;
  if (kind == "snow_guard") s.shape = "angle", s.width = 50, s.height = 50, s.up = 400, s.rowPitch = 1000, s.spacing = 455;
  if (kind == "skylight") s.width = 780, s.length = 980, s.height = 80;
  if (kind == "ridge_vent") s.width = 150, s.height = 60, s.length = 1820;
  return s;
}

json roofPartJson(const RoofPartSpec& s) {
  json j{{"kind", s.kind}, {"at", {s.at[0], s.at[1]}}, {"width", s.width}};
  if (s.kind != "skylight") {
    j["line"] = s.line;
    j["way"] = {s.way[0], s.way[1]};
  }
  if (!s.shape.empty()) j["shape"] = s.shape;
  if (s.kind != "downspout") j["height"] = s.height;
  if (s.kind == "skylight" || s.kind == "ridge_vent") j["length"] = s.length;
  if (s.kind == "roof_gutter" || s.kind == "snow_guard") j["start"] = s.start, j["end"] = s.end;
  if (s.kind == "snow_guard") j["up"] = s.up, j["rows"] = s.rows, j["row_pitch"] = s.rowPitch, j["spacing"] = s.spacing;
  if (s.offset) j["offset"] = *s.offset;
  if (!s.mark.empty()) j["mark"] = s.mark;
  if (!s.product.empty()) j["product"] = s.product;
  if (!s.note.empty()) j["note"] = s.note;
  if (!s.room.empty()) j["room"] = s.room;
  if (s.daylightFactor) j["daylight_factor"] = *s.daylightFactor;
  if (s.ventArea) j["vent_area_cm2"] = *s.ventArea;
  return j;
}

Result<RoofPartSpec> roofPartFrom(const json& given, const RoofPartSpec& base) {
  using R = Result<RoofPartSpec>;
  RoofPartSpec s = base;
  if (!given.is_object()) return R::failure("屋根の部品は {kind, at, …} の形で入れます");
  if (given.contains("kind") && given.at("kind") != s.kind) return R::failure("部品の種類は変えられません（消して置き直します）");
  const std::string& k = s.kind;
  const bool gutter = k == "roof_gutter", spout = k == "downspout", guard = k == "snow_guard", light = k == "skylight", vent = k == "ridge_vent";
  const std::string name = roofPartWord(k);
  struct Size {
    const char* key;
    double* to;
    double low, high;
    bool has;
    const char* word;
  };
  double rows = s.rows;
  const Size sizes[] = {
      {"width", &s.width, light ? 200.0 : 20.0, light ? 5000.0 : 600.0, true, light ? "幅" : vent ? "片側の幅" : "幅（径）"},
      {"height", &s.height, light ? 0.0 : 5.0, 500.0, !spout, light ? "立上り" : "高さ"},
      {"length", &s.length, light ? 200.0 : 0.0, light ? 5000.0 : 100000.0, light || vent, light ? "勾配方向の長さ" : "長さ"},
      {"start", &s.start, 0.0, 100000.0, gutter || guard, "始めの端から離す長さ"},
      {"end", &s.end, 0.0, 100000.0, gutter || guard, "終わりの端から離す長さ"},
      {"up", &s.up, 0.0, 20000.0, guard, "軒先からの距離"},
      {"rows", &rows, 1.0, 20.0, guard, "段の数"},
      {"row_pitch", &s.rowPitch, 100.0, 10000.0, guard, "段の間隔"},
      {"spacing", &s.spacing, 60.0, 5000.0, guard, "金具の間隔"},
  };
  std::set<std::string> known{"kind", "at", "mark", "product", "note"};
  if (!light) known.insert({"line", "way"});
  if (gutter || spout || guard) known.insert("shape");
  if (spout) known.insert("offset");
  if (light) known.insert({"room", "daylight_factor"});
  if (vent) known.insert("vent_area_cm2");
  for (const Size& z : sizes)
    if (z.has) known.insert(z.key);
  for (const auto& [key, value] : given.items())
    if (!known.count(key)) return R::failure(name + "に " + key + " はありません");
  for (const Size& z : sizes) {
    if (!z.has || !given.contains(z.key)) continue;
    if (!given.at(z.key).is_number()) return R::failure(name + "の" + z.word + "（" + z.key + "）は数で入れます");
    *z.to = given.at(z.key).get<double>();
    if (!(*z.to >= z.low && *z.to <= z.high)) return R::failure(name + "の" + z.word + "（" + z.key + "）は " + mm(z.low) + "〜" + mm(z.high) + " です");
  }
  s.rows = static_cast<int>(std::lround(rows));
  if (gutter && s.width < 40.0) return R::failure("軒樋の幅（径）は 40 mm 以上です");
  if (given.contains("at")) {
    const auto p = pointFrom(given.at("at"));
    if (!p) return R::failure("位置 at は [x, y]（mm）で入れます");
    s.at = {p->X(), p->Y()};
  }
  if (given.contains("way")) {
    const auto p = pointFrom(given.at("way"));
    if (!p) return R::failure("way は [x, y] で入れます");
    s.way = {p->X(), p->Y()};
  }
  if (given.contains("line")) {
    const json& line = given.at("line");
    if (!line.is_string() || (line != "" && line != "eave" && line != "high" && line != "ridge")) return R::failure("line は eave（軒先）・high（水上）・ridge（棟）です");
    s.line = line.get<std::string>();
  }
  if (given.contains("shape")) {
    const std::string shape = given.at("shape").is_string() ? given.at("shape").get<std::string>() : std::string();
    const bool good = gutter ? shape == "half" || shape == "box" : spout ? shape == "round" || shape == "square" : shape == "angle" || shape == "clip";
    if (!good)
      return R::failure(gutter ? "軒樋の形は half（半丸）・box（角）です" : spout ? "竪樋の形は round（丸）・square（角）です" : "雪止めの形は angle（アングル）・clip（金具）です");
    s.shape = shape;
  }
  if (guard && s.shape == "clip" && s.spacing < s.width) return R::failure("雪止めの金具の間隔は、金具の幅より大きくします");
  for (const auto& [key, to] : {std::pair<const char*, std::string*>{"mark", &s.mark}, {"product", &s.product}, {"note", &s.note}, {"room", &s.room}}) {
    if (!given.contains(key)) continue;
    if (given.at(key).is_null()) {
      to->clear();
      continue;
    }
    if (!given.at(key).is_string()) return R::failure(std::string(key) + " は文字で入れます");
    *to = given.at(key).get<std::string>();
    if (to->size() > 300 || to->find_first_of("\r\n\t") != std::string::npos) return R::failure(name + "の " + key + " は1行、100 字までです");
  }
  const auto optional = [&](const char* key, std::optional<double>& to, double low, double high, const std::string& why) -> Status {
    if (!given.contains(key)) return Status::success();
    if (given.at(key).is_null()) {
      to.reset();
      return Status::success();
    }
    if (!given.at(key).is_number() || given.at(key).get<double>() < low || given.at(key).get<double>() > high) return Status::failure(why);
    to = given.at(key).get<double>();
    return Status::success();
  };
  if (const auto done = optional("offset", s.offset, -500.0, 10000.0, "竪樋の軒先からの入り（offset）は −500〜10000 です（null で壁に合わせます）"); !done)
    return R::failure(done.message());
  // 令第20条第2項ただし書: 採光補正係数 is 3.0 at most.
  if (const auto done = optional("daylight_factor", s.daylightFactor, 0.0, 3.0, "採光補正係数は 0〜3.0 です（施行令第20条第2項）"); !done) return R::failure(done.message());
  if (const auto done = optional("vent_area_cm2", s.ventArea, 0.0, 100000.0, "換気棟の有効開口面積は 0〜100000 cm2 です"); !done) return R::failure(done.message());
  return s;
}

std::string PlacedRoofPart::words() const {
  std::string out;
  const auto add = [&](const std::string& text) {
    if (!text.empty()) out += (out.empty() ? "" : "・") + text;
  };
  const RoofPartSpec& s = spec;
  if (s.kind == "roof_gutter") {
    add(s.shape == "box" ? "角 " + mm(s.width) + "×" + mm(s.height) : "半丸 " + mm(s.width));
    if (lost.empty()) add("長さ " + metres(length));
  } else if (s.kind == "downspout") {
    add(s.shape == "square" ? mm(s.width) + " 角" : "φ" + mm(s.width));
    if (lost.empty() && !ground) add("下の屋根へ");
  } else if (s.kind == "snow_guard") {
    add(s.shape == "clip" ? "金具 @" + mm(s.spacing) : "アングル " + mm(s.width) + "×" + mm(s.height));
    add("軒先から " + mm(s.up) + (s.rows > 1 ? "、" + std::to_string(s.rows) + " 段（間隔 " + mm(s.rowPitch) + "）" : ""));
  } else if (s.kind == "skylight") {
    add(mm(s.width) + "×" + mm(s.length));
  } else if (s.kind == "ridge_vent") {
    if (lost.empty()) add("長さ " + mm(length));
    if (s.ventArea) add("有効開口 " + mm(*s.ventArea) + " cm2");
  }
  add(s.product);
  add(s.note);
  return out;
}

std::optional<PlacedRoofPart> roofPartOf(const Document& document, const Object& o) {
  const auto spec = storedSpec(o);
  if (!spec) return std::nullopt;
  PlacedRoofPart p;
  p.id = o.id;
  p.roof = attr(o, kRoofPartOf);
  p.name = o.name;
  p.spec = *spec;
  p.lost = attr(o, kRoofPartLost);
  const gp_Trsf world = document.worldTransform(o);
  const gp_Pnt at = gp_Pnt(spec->at[0], spec->at[1], 0).Transformed(world);
  const gp_Vec way = gp_Vec(spec->way[0], spec->way[1], 0).Transformed(world);
  p.spec.at = xy(plan(at));
  p.spec.way = {way.X(), way.Y()};
  const json made = json::parse(attr(o, kRoofPartMade), nullptr, false);
  if (made.is_object()) {
    p.length = made.value("length", 0.0);
    p.count = made.value("count", 0);
    p.ground = made.value("ground", false);
    if (made.contains("foot"))
      if (const auto foot = pointFrom(made.at("foot"))) p.foot = foot->Transformed(world);
    for (const json& one : made.value("plan", json::array())) {
      PlacedRoofPart::Plan line;
      line.closed = one.value("closed", false);
      for (const json& q : one.value("points", json::array()))
        if (const auto point = pointFrom(q)) line.points.push_back(point->Transformed(world));
      p.plan.push_back(std::move(line));
    }
  }
  return p;
}

std::vector<PlacedRoofPart> roofParts(const Document& document, bool all) {
  std::vector<PlacedRoofPart> out;
  for (const Object& o : document.objects()) {
    if (!o.attributes.count(kRoofPart) || (!all && !document.isVisible(o.id))) continue;
    if (auto p = roofPartOf(document, o)) out.push_back(std::move(*p));
  }
  return out;
}

std::vector<RoofPartLine> roofPartLines(const Document& document, const ObjectId& roof, const std::string& kind) {
  std::vector<RoofPartLine> out;
  if (!document.find(roof)) return out;
  for (const Run& r : readRoof(document, roof).runs)
    if (lineSuits(kind, r.kind)) out.push_back({lineName(r.kind), r.a, r.b, xy(r.kind == RoofLineKind::Ridge ? r.u : r.out)});
  return out;
}

RoofPartsFit fitRoofParts(const Document& document, const ObjectId& roofId, const std::set<ObjectId>& moved) {
  RoofPartsFit fit;
  const Object* roof = document.find(roofId);
  if (!roof) return fit;
  const gp_Trsf world = document.worldTransform(*roof), local = world.Inverted();
  const Read read = readRoof(document, roofId);
  struct Part {
    Object object;
    RoofPartSpec spec;
    gp_XY at, way;
    const Run* run = nullptr;
    std::string lost;
  };
  std::vector<Part> parts;
  bool downspouts = false;
  for (const Object& o : document.objects()) {
    if (attr(o, kRoofPartOf) != roofId || o.id == roofId) continue;
    const auto spec = storedSpec(o);
    if (!spec) continue;
    Part p{o, *spec, {}, {}, nullptr, ""};
    gp_Pnt at(spec->at[0], spec->at[1], 0);
    // Its place by hand: how far it stands from where its roof has it.
    bool free = spec->line.empty();
    if (moved.count(o.id) && !o.locked) {
      const gp_Pnt there = at.Transformed(local * document.worldTransform(o));
      if (std::hypot(there.X() - at.X(), there.Y() - at.Y()) > 0.01) free = true;
      at = gp_Pnt(there.X(), there.Y(), 0);
    }
    p.at = plan(at.Transformed(world));
    const gp_Vec way = gp_Vec(spec->way[0], spec->way[1], 0).Transformed(world);
    p.way = gp_XY(way.X(), way.Y());
    if (spec->kind == "skylight") {
      p.lost.clear();
    } else if ((p.run = runFor(read, p.spec, p.at, p.way, free))) {
      p.spec.line = lineName(p.run->kind);
      p.way = p.run->kind == RoofLineKind::Ridge ? p.run->u : p.run->out;
      p.at = plan(p.run->a) + p.run->u * p.run->u.Dot(p.at - plan(p.run->a));
    } else {
      p.lost = std::string("屋根に、この部品が付く") + (spec->line == "ridge" ? "棟" : spec->line == "high" ? "水上の端" : "軒先") + "が無い";
    }
    downspouts |= spec->kind == "downspout";
    parts.push_back(std::move(p));
  }
  // The openings first: the guards keep off them.
  double thickness = 100.0;
  if (const auto spec = json::parse(attr(*roof, "roof_spec"), nullptr, false); spec.is_object()) thickness = spec.value("thickness", 100.0);
  const bool cuttable = std::holds_alternative<ImportedShape>(roof->recipe.base) && roof->recipe.modifiers.empty() && roof->attributes.count("roof_spec");
  const gp_Vec levelWay = gp_Vec(gp_Dir(1, 0, 0).Transformed(world));
  std::vector<Opening> openings;
  std::map<ObjectId, Opening> openingOf;
  for (Part& p : parts) {
    if (p.spec.kind != "skylight") continue;
    const RoofSlope* slope = read.at(p.at);
    if (!cuttable) {
      p.lost = "形を直接直した屋根なので、開口を抜けない";
      continue;
    }
    if (!slope) {
      p.lost = "この位置に屋根の面が無い";
      continue;
    }
    const Opening o = openingAt(*slope, p.spec, p.at, levelWay);
    // All of it on one slope, with some roof left round it (the roof is cut square to the slope: its underside is up the slope).
    const double sine = std::hypot(slope->a, slope->b) / std::hypot(1.0, std::hypot(slope->a, slope->b));
    bool fits = true;
    for (const double i : {-1.0, 0.0, 1.0})
      for (const double j : {-1.0, 0.0, 1.0}) {
        const gp_Vec more = j > 0 ? gp_Vec(o.y.X(), o.y.Y(), 0) * (thickness * sine + kClear) : o.y * (j * kClear);
        const gp_Pnt q = o.c.Translated(o.x * (i * (o.hx + kClear)) + o.y * (j * o.hy) + more);
        fits = fits && read.inPlaneOf(*slope, plan(q));
      }
    if (!fits) p.lost = "屋根の一つの面の中（端・棟から 50 mm 以上内側）に納まらない";
    else if (read.under(p.at, o.c.Z())) p.lost = "上の屋根の下になる";
    else
      for (const auto& [id, other] : openingOf) {
        const gp_Vec d(other.c, o.c);
        if (std::abs(d.Dot(o.z)) < 1.0 && std::abs(d.Dot(o.x)) < o.hx + other.hx + kClear && std::abs(d.Dot(o.y)) < o.hy + other.hy + kClear) {
          p.lost = "ほかのトップライトと重なる";
          break;
        }
      }
    if (!p.lost.empty()) continue;
    openings.push_back(o);
    openingOf.emplace(p.object.id, o);
  }
  std::vector<Gutter> gutters;
  for (const Part& p : parts)
    if (p.run && p.spec.kind == "roof_gutter") gutters.push_back({p.run, &p.spec});
  std::optional<Walls> walls;
  if (downspouts) walls.emplace(document);
  std::set<const Run*> guttered;
  for (Part& p : parts) {
    if (p.object.locked) continue;
    Made made;
    if (p.lost.empty()) {
      const std::string& k = p.spec.kind;
      if (k == "roof_gutter") {
        if (!guttered.insert(p.run).second) made.lost = "この軒先には、もう軒樋がある";
        else made = makeGutter({p.run, &p.spec}, gutters);
      } else if (k == "downspout") {
        made = makeDownspout(document, read, *p.run, p.spec, p.at, gutters, *walls);
      } else if (k == "snow_guard") {
        made = makeSnowGuard(read, *p.run, p.spec, openings);
      } else if (k == "skylight") {
        made = makeSkylight(openingOf.at(p.object.id), thickness, p.spec);
      } else {
        made = makeRidgeVent(read, *p.run, p.spec, p.at);
      }
      if (made.shape.IsNull() && made.lost.empty()) made.lost = "この寸法では形が作れない";
      p.lost = made.lost;
    }
    Object o = p.object;
    const gp_Pnt at = on(p.at, 0).Transformed(local);
    const gp_Vec way = gp_Vec(p.way.X(), p.way.Y(), 0).Transformed(local);
    p.spec.at = xy(plan(at));
    if (p.spec.kind != "skylight") {
      const auto six = [](double v) { return std::abs(v) < 5e-7 ? 0.0 : std::round(v * 1e6) / 1e6; };
      p.spec.way = {six(way.X()), six(way.Y())};
    }
    o.attributes["kind"] = p.spec.kind;
    o.attributes[kRoofPart] = roofPartJson(p.spec).dump();
    o.parent = roof->parent;
    o.transform = roof->transform;
    if (p.lost.empty()) {
      const TopoDS_Shape shape = BRepBuilderAPI_Transform(made.shape, local, Standard_True).Shape();
      json rows = json::array();
      Bnd_Box box;
      for (const auto& [ring, closed] : made.plan) {
        json points = json::array();
        for (const gp_Pnt& q : ring) points.push_back(pointJson(q.Transformed(local))), box.Add(q.Transformed(local));
        rows.push_back({{"points", std::move(points)}, {"closed", closed}});
      }
      json j{{"plan", std::move(rows)}, {"length", tidy(made.length)}, {"count", made.count}};
      if (made.foot) j["foot"] = pointJson(made.foot->Transformed(local)), j["ground"] = made.ground;
      o.attributes[kRoofPartMade] = j.dump();
      o.attributes.erase(kRoofPartLost);
      o.recipe = Recipe{};
      o.recipe.base = ImportedShape{shape, "roof_part"};
      o.hiddenEdges.clear();
    } else {
      // Kept as it was, where its roof is, with the reason.
      o.attributes[kRoofPartLost] = p.lost;
    }
    fit.parts.push_back(std::move(o));
  }
  json plans = json::array();
  for (const Opening& o : openings) {
    json one = json::array();
    for (const gp_Pnt& q : o.corners()) one.push_back(pointJson(q.Transformed(local)));
    plans.push_back(std::move(one));
  }
  if (!openings.empty()) fit.openings = plans.dump();
  fit.cut = [openings, thickness, local](const TopoDS_Shape& solid) -> TopoDS_Shape {
    if (openings.empty()) return solid;
    TopTools_ListOfShape body, tools;
    body.Append(solid);
    for (const Opening& o : openings) {
      const TopoDS_Shape box = block(o.c, o.x, o.y, o.z, o.hx, o.hy, -thickness - 20.0, 20.0);
      if (box.IsNull()) return {};
      tools.Append(BRepBuilderAPI_Transform(box, local, Standard_True).Shape());
    }
    BRepAlgoAPI_Cut cut;
    cut.SetArguments(body);
    cut.SetTools(tools);
    cut.SetNonDestructive(Standard_True);
    cut.Build();
    if (!cut.IsDone() || cut.Shape().IsNull()) return {};
    TopExp_Explorer first(cut.Shape(), TopAbs_SOLID);
    if (!first.More()) return {};
    const TopoDS_Shape one = first.Current();
    first.Next();
    return first.More() ? cut.Shape() : one;
  };
  return fit;
}

std::pair<double, double> roofOpeningAreas(const Object& roof) {
  double slope = 0, flat = 0;
  const json plans = json::parse(attr(roof, kRoofOpenings), nullptr, false);
  if (plans.is_array())
    for (const json& one : plans) {
      if (!one.is_array() || one.size() != 4) continue;
      std::vector<gp_Pnt> p;
      for (const json& q : one)
        if (const auto point = pointFrom(q)) p.push_back(*point);
      if (p.size() != 4) continue;
      const gp_Vec area = gp_Vec(p[0], p[1]).Crossed(gp_Vec(p[1], p[2]));
      slope += area.Magnitude();
      flat += std::abs(area.Z());
    }
  return {slope, flat};
}

bool roofOpeningSide(const Object& roof, const TopoDS_Face& face, const gp_Trsf& world) {
  if (!roof.attributes.count(kRoofOpenings)) return false;
  const BRepAdaptor_Surface surface(face);
  if (surface.GetType() != GeomAbs_Plane) return false;
  const gp_Pln plane = surface.Plane();
  const json plans = json::parse(attr(roof, kRoofOpenings), nullptr, false);
  if (!plans.is_array()) return false;
  for (const json& one : plans) {
    std::vector<gp_Pnt> p;
    if (one.is_array())
      for (const json& q : one)
        if (const auto point = pointFrom(q)) p.push_back(point->Transformed(world));
    if (p.size() != 4) continue;
    const gp_Vec up = gp_Vec(p[0], p[1]).Crossed(gp_Vec(p[1], p[2]));
    if (up.Magnitude() < 1.0 || std::abs(gp_Dir(up).Dot(plane.Axis().Direction())) > 0.01) continue;
    for (std::size_t i = 0; i < 4; ++i)
      if (plane.Distance(p[i]) < 0.5 && plane.Distance(p[(i + 1) % 4]) < 0.5) return true;
  }
  return false;
}

std::vector<PlacedRoofPart> skylightsOf(const Document& document, const ObjectId& room, const std::string& name) {
  std::vector<PlacedRoofPart> out;
  std::optional<bool> alone;  // only one room has the name
  for (PlacedRoofPart& p : roofParts(document)) {
    if (p.spec.kind != "skylight" || p.spec.room.empty() || !p.lost.empty()) continue;
    if (p.spec.room != room) {
      if (p.spec.room != name) continue;
      if (!alone) {
        const auto rooms = Modeler::roomsIn(document);
        alone = std::count_if(rooms.begin(), rooms.end(), [&](const RoomInfo& r) { return r.name == name; }) == 1;
      }
      if (!*alone) continue;
    }
    out.push_back(std::move(p));
  }
  return out;
}

double skylightDaylight(const Document& document, const ObjectId& room, const std::string& name) {
  double area = 0;
  for (const PlacedRoofPart& p : skylightsOf(document, room, name))
    if (p.spec.daylightFactor) area += p.spec.width * p.spec.length * *p.spec.daylightFactor;
  return area;
}
}  // namespace sbr::doc
