// 屋根伏図 (RoofPlan.h).
#include "MarkPlacing.h"
#include "sbr/ConstructionRoofParts.h"  // lane roofmat1
#include "sbr/doc/HouseWords.h"  // lane housefix2
#include "sbr/doc/RoofPlan.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <numeric>
#include <optional>
#include <set>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Pln.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/draw/SheetCheck.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using draw::View;

constexpr double kLevel = 1e-3;  // rise over run under which a line or a slope is level

std::string kindOf(const Object& o) {
  const auto k = o.attributes.find("kind");
  return k == o.attributes.end() ? std::string() : k->second;
}
bool isRoof(const Document& document, const Object& o) {
  const std::string k = kindOf(o);
  return (k == "roof" || k == "canopy") && !o.shape.IsNull() && document.isVisible(o.id);
}
std::string thousands(double v) {
  std::string s = std::to_string(std::llround(v));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return s;
}

using Loop = std::vector<gp_XY>;
bool inLoop(const Loop& loop, const gp_XY& p) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].Y() > p.Y()) != (loop[j].Y() > p.Y()) &&
        p.X() < (loop[j].X() - loop[i].X()) * (p.Y() - loop[i].Y()) / (loop[j].Y() - loop[i].Y()) + loop[i].X())
      in = !in;
  return in;
}

// An upper face: its plan, and its height z = a x + b y + c.
struct Slope {
  std::size_t roof = 0;
  std::vector<Loop> loops;  // the outer one, then the holes
  double a = 0, b = 0, c = 0;
  std::size_t group = 0;  // the first of the faces lying in one plane side by side
  double zAt(const gp_XY& p) const { return a * p.X() + b * p.Y() + c; }
  double rise(const gp_XY& way) const { return a * way.X() + b * way.Y(); }
  bool covers(const gp_XY& p) const {
    if (loops.empty() || !inLoop(loops.front(), p)) return false;
    for (std::size_t i = 1; i < loops.size(); ++i)
      if (inLoop(loops[i], p)) return false;
    return true;
  }
  double area() const {
    double sum = 0;
    for (std::size_t k = 0; k < loops.size(); ++k) {
      double s = 0;
      for (std::size_t i = 0, j = loops[k].size() - 1; i < loops[k].size(); j = i++) s += loops[k][j].Crossed(loops[k][i]);
      sum += (k == 0 ? 1 : -1) * std::abs(s) / 2;
    }
    return sum;
  }
};
struct Roof {
  const Object* object = nullptr;
  std::optional<geom::RoofSpec> spec;
  bool canopy = false;
  std::string joined;  // the ids of the roofs it is joined to (Modeler::joinRoofs), as kept on it
};
struct Line {
  RoofLineKind kind;
  std::size_t roof;
  gp_Pnt a, b;
};
struct Roofs {
  std::vector<Roof> roofs;
  std::vector<Slope> slopes;
  std::vector<Line> lines;
  bool curved = false;  // some upper face is not a plane: its slope is not read
};

std::vector<gp_Pnt> pointsOf(const TopoDS_Edge& edge) {
  const BRepAdaptor_Curve curve(edge);
  const int n = curve.GetType() == GeomAbs_Line ? 1 : 24;
  std::vector<gp_Pnt> out;
  for (int i = 0; i <= n; ++i) out.push_back(curve.Value(curve.FirstParameter() + (curve.LastParameter() - curve.FirstParameter()) * i / n));
  return out;
}

std::optional<Slope> slopeOf(const TopoDS_Face& face, bool& curved) {
  const BRepAdaptor_Surface surface(face);
  if (surface.GetType() != GeomAbs_Plane) {
    curved = true;
    return std::nullopt;
  }
  const gp_Pln plane = surface.Plane();
  gp_Dir n = plane.Axis().Direction();
  if (!plane.Direct()) n.Reverse();
  if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
  if (n.Z() < 0.02) return std::nullopt;
  Slope s;
  s.a = -n.X() / n.Z();
  s.b = -n.Y() / n.Z();
  const gp_Pnt at = plane.Location();
  s.c = at.Z() - s.a * at.X() - s.b * at.Y();
  const auto read = [&](const TopoDS_Wire& wire) {
    Loop loop;
    for (BRepTools_WireExplorer e(wire, face); e.More(); e.Next()) {
      std::vector<gp_Pnt> p = pointsOf(e.Current());
      const gp_Pnt from = BRep_Tool::Pnt(e.CurrentVertex());
      if (p.back().Distance(from) < p.front().Distance(from)) std::reverse(p.begin(), p.end());
      for (std::size_t i = 0; i + 1 < p.size(); ++i) loop.push_back(gp_XY(p[i].X(), p[i].Y()));
    }
    return loop;
  };
  const TopoDS_Wire outer = BRepTools::OuterWire(face);
  if (outer.IsNull()) return std::nullopt;
  s.loops.push_back(read(outer));
  for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next())
    if (!w.Current().IsSame(outer)) s.loops.push_back(read(TopoDS::Wire(w.Current())));
  if (s.loops.front().size() < 3 || s.area() < 1.0) return std::nullopt;
  return s;
}

// What the line between two slopes is: `out` the way from the first into the second.
std::optional<RoofLineKind> between(double rise1, double rise2, bool level) {
  if (std::abs(rise1 - rise2) < kLevel) return std::nullopt;  // one plane
  if (rise2 < rise1) return !level ? RoofLineKind::Hip : rise1 > kLevel && rise2 < -kLevel ? RoofLineKind::Ridge : RoofLineKind::Break;
  return !level || (rise1 < -kLevel && rise2 > kLevel) ? RoofLineKind::Valley : RoofLineKind::Break;
}

bool ofTwoSlopes(RoofLineKind k) {
  return k == RoofLineKind::Ridge || k == RoofLineKind::Hip || k == RoofLineKind::Valley || k == RoofLineKind::Break;
}

bool onSegment(const gp_XY& p, const gp_Pnt& a, const gp_Pnt& b, double near) {
  const gp_XY u(b.X() - a.X(), b.Y() - a.Y()), v(p.X() - a.X(), p.Y() - a.Y());
  const double l = u.Modulus();
  if (l < 1e-6) return false;
  const double t = u.Dot(v) / l;
  return std::abs(u.Crossed(v)) / l < near && t > -near && t < l + near;
}

// The runs of one kind on one straight line made one.
void joinRuns(std::vector<Line>& lines) {
  for (bool again = true; again;) {
    again = false;
    for (std::size_t i = 0; i < lines.size() && !again; ++i)
      for (std::size_t j = i + 1; j < lines.size(); ++j) {
        Line& p = lines[i];
        const Line& q = lines[j];
        if (p.kind != q.kind || (p.roof != q.roof && !ofTwoSlopes(p.kind))) continue;
        const gp_Vec along(p.a, p.b);
        const double l = along.Magnitude();
        const auto off = [&](const gp_Pnt& x) { return along.Crossed(gp_Vec(p.a, x)).Magnitude() / l; };
        if (off(q.a) > 1.0 || off(q.b) > 1.0) continue;
        double t0 = along.Dot(gp_Vec(p.a, q.a)) / l, t1 = along.Dot(gp_Vec(p.a, q.b)) / l;
        if (t0 > t1) std::swap(t0, t1);
        if (t0 > l + 1.0 || t1 < -1.0) continue;
        const gp_Vec d = along / l;
        const gp_Pnt from = p.a;
        p.a = from.Translated(d * std::min(0.0, t0));
        p.b = from.Translated(d * std::max(l, t1));
        lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(j));
        again = true;
        break;
      }
  }
}

// The plans of the openings cut in a roof for its skylights (RoofParts.h), in the world.
std::vector<Loop> openingsOf(const Document& document, const Object& o) {
  std::vector<Loop> out;
  const auto kept = o.attributes.find(kRoofOpenings);
  if (kept == o.attributes.end()) return out;
  const nlohmann::json all = nlohmann::json::parse(kept->second, nullptr, false);
  if (!all.is_array()) return out;
  const gp_Trsf world = document.worldTransform(o);
  for (const auto& one : all) {
    Loop loop;
    for (const auto& p : one) {
      const gp_Pnt q = gp_Pnt(p.at(0).get<double>(), p.at(1).get<double>(), p.at(2).get<double>()).Transformed(world);
      loop.push_back(gp_XY(q.X(), q.Y()));
    }
    if (loop.size() > 2) out.push_back(std::move(loop));
  }
  return out;
}
bool onLoop(const Loop& loop, const gp_XY& p) {
  for (std::size_t i = 0; i < loop.size(); ++i) {
    const gp_XY &a = loop[i], &b = loop[(i + 1) % loop.size()];
    if (onSegment(p, gp_Pnt(a.X(), a.Y(), 0), gp_Pnt(b.X(), b.Y(), 0), 1.0)) return true;
  }
  return false;
}

Roofs roofsOf(const Document& document, const ObjectId& always = {}) {
  Roofs out;
  struct End {  // a side of a slope that no other slope of its roof shares
    std::size_t slope;
    gp_Pnt a, b;
    gp_XY away;
  };
  std::vector<End> ends;
  for (const Object& o : document.objects()) {
    if (!isRoof(document, o) && (always.empty() || o.id != always || o.shape.IsNull())) continue;
    Roof roof;
    roof.object = &o;
    roof.canopy = kindOf(o) == "canopy";
    if (const auto joins = o.attributes.find("roof_joins"); joins != o.attributes.end()) roof.joined = joins->second;
    if (const auto spec = Modeler::roofSpecIn(document, o.id)) roof.spec = *spec;
    const std::size_t index = out.roofs.size();
    out.roofs.push_back(roof);
    const std::vector<Loop> openings = openingsOf(document, o);  // docs/lanes/roofparts1.md
    TopTools_IndexedDataMapOfShapeListOfShape facesOf;
    const TopoDS_Shape shape = document.worldShape(o);  // once: a moved roof's faces are not the same ones asked for again
    TopExp::MapShapesAndAncestors(shape, TopAbs_EDGE, TopAbs_FACE, facesOf);
    std::vector<std::pair<TopoDS_Face, std::size_t>> upper;
    for (TopExp_Explorer f(shape, TopAbs_FACE); f.More(); f.Next()) {
      const TopoDS_Face face = TopoDS::Face(f.Current());
      if (!openings.empty() && roofOpeningSide(o, face, document.worldTransform(o))) continue;
      if (auto s = slopeOf(face, out.curved)) {
        s->roof = index;
        for (std::size_t i = 1; i < s->loops.size() && !openings.empty();) {
          const Loop& loop = s->loops[i];
          const bool cut = std::any_of(openings.begin(), openings.end(), [&](const Loop& opening) {
            return std::all_of(loop.begin(), loop.end(), [&](const gp_XY& p) { return onLoop(opening, p); });
          });
          if (cut) s->loops.erase(s->loops.begin() + static_cast<std::ptrdiff_t>(i));
          else ++i;
        }
        s->group = out.slopes.size();
        upper.emplace_back(face, out.slopes.size());
        out.slopes.push_back(std::move(*s));
      }
    }
    for (int i = 1; i <= facesOf.Extent(); ++i) {
      std::vector<std::size_t> mine;
      for (TopTools_ListOfShape::Iterator f(facesOf.FindFromIndex(i)); f.More(); f.Next())
        for (const auto& [face, slope] : upper)
          if (face.IsSame(f.Value()) && std::find(mine.begin(), mine.end(), slope) == mine.end()) mine.push_back(slope);
      if (mine.empty() || BRep_Tool::Degenerated(TopoDS::Edge(facesOf.FindKey(i)))) continue;
      const auto points = pointsOf(TopoDS::Edge(facesOf.FindKey(i)));
      for (std::size_t k = 0; k + 1 < points.size(); ++k) {
        const gp_Pnt &a = points[k], &b = points[k + 1];
        const gp_XY d(b.X() - a.X(), b.Y() - a.Y());
        const double l = d.Modulus();
        if (l < 1.0) continue;
        gp_XY away(d.Y() / l, -d.X() / l);
        const gp_XY mid((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2);
        const Slope& s = out.slopes[mine.front()];
        if (s.covers(mid + away * 0.5)) away.Reverse();
        if (mine.size() == 1) {
          if (std::any_of(openings.begin(), openings.end(), [&](const Loop& opening) { return onLoop(opening, mid); })) continue;
          ends.push_back({mine.front(), a, b, away});
          continue;
        }
        Slope& t = out.slopes[mine[1]];
        if (const auto kind = between(s.rise(away), t.rise(away), std::abs(b.Z() - a.Z()) < kLevel * l)) {
          out.lines.push_back({*kind, index, a, b});
        } else {
          const std::size_t one = std::min(s.group, t.group), other = std::max(s.group, t.group);
          for (Slope& u : out.slopes)
            if (u.group == other) u.group = one;
        }
      }
    }
  }
  for (const End& e : ends) {
    const Slope& s = out.slopes[e.slope];
    const Roof& roof = out.roofs[s.roof];
    const gp_XY mid((e.a.X() + e.b.X()) / 2, (e.a.Y() + e.b.Y()) / 2);
    const double run = std::hypot(e.b.X() - e.a.X(), e.b.Y() - e.a.Y()), rise = s.rise(e.away);
    const bool level = std::abs(e.b.Z() - e.a.Z()) < kLevel * run;
    std::optional<RoofLineKind> kind;
    bool one = false;
    // Where it runs into another roof (roofs joined): the line the two slopes meet in.
    for (const Slope& t : out.slopes)
      if (t.roof != s.roof && t.covers(mid + e.away * 1.0) && std::abs(t.zAt(mid) - s.zAt(mid)) < 2.0) {
        kind = between(rise, t.rise(e.away), level);
        one = !kind;
        break;
      }
    if (one) continue;
    if (!kind && roof.spec) {
      const auto& p = roof.spec->outline;
      for (const int i : roof.spec->wallSides)
        if (i >= 0 && static_cast<std::size_t>(i) < p.size() && onSegment(mid, p[static_cast<std::size_t>(i)], p[(static_cast<std::size_t>(i) + 1) % p.size()], 2.0))
          kind = RoofLineKind::Wall;
      for (const auto& h : roof.spec->holes)
        for (std::size_t i = 0; i < h.size(); ++i)
          if (onSegment(mid, h[i], h[(i + 1) % h.size()], 2.0)) kind = RoofLineKind::Wall;
    }
    if (!kind)
      kind = std::hypot(s.a, s.b) < kLevel ? RoofLineKind::Edge : !level ? RoofLineKind::Verge : rise < 0 ? RoofLineKind::Eave : RoofLineKind::High;
    out.lines.push_back({*kind, s.roof, e.a, e.b});
  }
  joinRuns(out.lines);
  return out;
}

// Whether a higher roof is over a point of a roof.
bool coveredAt(const Roofs& all, std::size_t roof, const gp_XY& p, double z) {
  return std::any_of(all.slopes.begin(), all.slopes.end(), [&](const Slope& s) { return s.roof != roof && s.zAt(p) > z + 5.0 && s.covers(p); });
}

// Whether it is a roof it is joined to that is over it: then the line is the end of what runs in under the other's boards, in
// one body with it, and is no line of the roof.
bool withinJoined(const Roofs& all, std::size_t roof, const gp_XY& p, double z) {
  return std::any_of(all.slopes.begin(), all.slopes.end(), [&](const Slope& s) {
    return s.roof != roof && all.roofs[roof].joined.find(all.roofs[s.roof].object->id) != std::string::npos && s.zAt(p) > z + 5.0 && s.covers(p);
  });
}

std::vector<RoofLine> piecesOf(const Roofs& all) {
  std::vector<RoofLine> out;
  for (const Line& l : all.lines) {
    const gp_XY a(l.a.X(), l.a.Y()), d(l.b.X() - l.a.X(), l.b.Y() - l.a.Y());
    std::vector<double> at{0.0, 1.0};
    for (const Slope& s : all.slopes) {
      if (s.roof == l.roof) continue;
      for (const Loop& loop : s.loops)
        for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++) {
          const gp_XY e = loop[i] - loop[j];
          const double cross = d.Crossed(e);
          if (std::abs(cross) < 1e-9) continue;
          const double t = (loop[j] - a).Crossed(e) / cross, u = (loop[j] - a).Crossed(d) / cross;
          if (t > 0 && t < 1 && u >= -1e-9 && u <= 1 + 1e-9) at.push_back(t);
        }
    }
    std::sort(at.begin(), at.end());
    const auto point = [&](double t) { return gp_Pnt(l.a.XYZ() + (l.b.XYZ() - l.a.XYZ()) * t); };
    const double length = l.a.Distance(l.b);
    std::size_t first = out.size();
    for (std::size_t i = 0; i + 1 < at.size(); ++i) {
      if ((at[i + 1] - at[i]) * length < 0.5) continue;
      const gp_Pnt mid = point((at[i] + at[i + 1]) / 2);
      if (withinJoined(all, l.roof, gp_XY(mid.X(), mid.Y()), mid.Z())) {
        first = out.size();  // (what comes after it is a piece of its own)
        continue;
      }
      const bool covered = coveredAt(all, l.roof, gp_XY(mid.X(), mid.Y()), mid.Z());
      if (out.size() > first && out.back().covered == covered) out.back().b = point(at[i + 1]);
      else out.push_back({l.kind, all.roofs[l.roof].object->id, point(at[i]), point(at[i + 1]), covered});
    }
  }
  return out;
}
}  // namespace

const char* roofLineWord(RoofLineKind kind) {
  switch (kind) {
    case RoofLineKind::Eave: return "軒先";
    case RoofLineKind::Verge: return "けらば";
    case RoofLineKind::High: return "水上";
    case RoofLineKind::Wall: return "壁際";
    case RoofLineKind::Edge: return "屋根の端";
    case RoofLineKind::Ridge: return "棟";
    case RoofLineKind::Hip: return "隅棟";
    case RoofLineKind::Valley: return "谷";
    case RoofLineKind::Break: return "勾配の変わり目";
  }
  return "";
}

std::vector<RoofLine> roofLines(const Document& document) { return piecesOf(roofsOf(document)); }

RoofReading roofReading(const Document& document, const ObjectId& always) {
  const Roofs all = roofsOf(document, always);
  RoofReading out;
  out.lines = piecesOf(all);
  for (const Slope& s : all.slopes) out.slopes.push_back({all.roofs[s.roof].object->id, s.loops, s.a, s.b, s.c});
  return out;
}

std::vector<std::pair<gp_Pnt, gp_Pnt>> outerWallLines(const Document& document) {
  std::vector<double> floors;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) floors.push_back(l.elevation);
  if (floors.empty())  // no storeys named: the heights the walls stand at
    for (const Object& o : document.objects()) {
      if (kindOf(o) != "wall" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
      const Bnd_Box box = document.worldBounds(o);
      if (box.IsVoid()) continue;
      const double z = box.CornerMin().Z() + box.GetGap();
      if (std::none_of(floors.begin(), floors.end(), [&](double f) { return std::abs(f - z) < 300.0; })) floors.push_back(z);
    }
  struct Row {  // a straight line, and what lies on it: from, to
    gp_XY at, way;
    std::vector<std::array<double, 2>> storey, all;
  };
  std::vector<Row> rows;
  for (const double floor : floors) {
    for (Row& r : rows) r.storey.clear();
    for (const auto& region : Modeler::enclosedOutlines(document, floor))
      for (std::size_t i = 0; i < region.size(); ++i) {
        const gp_XY a(region[i].X(), region[i].Y()), b(region[(i + 1) % region.size()].X(), region[(i + 1) % region.size()].Y());
        gp_XY way = b - a;
        const double l = way.Modulus();
        if (l < 1.0) continue;
        way /= l;
        auto row = std::find_if(rows.begin(), rows.end(), [&](const Row& r) {
          return std::abs(r.way.Crossed(way)) < 1e-4 && std::abs(r.way.Crossed(a - r.at)) < 1.0;
        });
        if (row == rows.end()) row = rows.insert(rows.end(), Row{a, way, {}, {}});
        const double s = row->way.Dot(a - row->at), t = row->way.Dot(b - row->at);
        row->storey.push_back({std::min(s, t), std::max(s, t)});
      }
    // A wall between two rooms bounds both; an outer one bounds one.
    for (Row& r : rows) {
      std::vector<double> at;
      for (const auto& s : r.storey) at.insert(at.end(), s.begin(), s.end());
      std::sort(at.begin(), at.end());
      for (std::size_t i = 0; i + 1 < at.size(); ++i) {
        const double mid = (at[i] + at[i + 1]) / 2;
        if (at[i + 1] - at[i] >= 1.0 &&
            std::count_if(r.storey.begin(), r.storey.end(), [&](const auto& s) { return s[0] < mid && mid < s[1]; }) == 1)
          r.all.push_back({at[i], at[i + 1]});
      }
    }
  }
  std::vector<std::pair<gp_Pnt, gp_Pnt>> out;
  for (Row& r : rows) {
    std::sort(r.all.begin(), r.all.end());
    std::vector<std::array<double, 2>> joined;
    for (const auto& s : r.all) {
      if (!joined.empty() && s[0] <= joined.back()[1] + 1.0) joined.back()[1] = std::max(joined.back()[1], s[1]);
      else joined.push_back(s);
    }
    for (const auto& s : joined) {
      const gp_XY a = r.at + r.way * s[0], b = r.at + r.way * s[1];
      out.emplace_back(gp_Pnt(a.X(), a.Y(), 0), gp_Pnt(b.X(), b.Y(), 0));
    }
  }
  return out;
}

bool hasRoofs(const Document& document) {
  return std::any_of(document.objects().begin(), document.objects().end(),
                     [&](const Object& o) { return kindOf(o) == "roof" && isRoof(document, o); });
}

draw::ViewSpec roofPlanSpec(const Document& document) {
  double top = 0.0;
  for (const Object& o : document.objects())
    if (isRoof(document, o))
      if (const Bnd_Box box = document.worldBounds(o); !box.IsVoid()) top = std::max(top, box.CornerMax().Z());
  draw::ViewSpec v = draw::planView(top + 1000.0);
  v.framingPreset = kRoofPlanPreset;
  v.title = kRoofPlanTitle;
  return v;
}

Result<draw::View> roofPlanView(const Document& document, draw::View view) {
  using R = Result<draw::View>;
  const Roofs all = roofsOf(document);
  if (all.lines.empty()) return R::failure("屋根がありません");
  const double unit = view.spec.paperScale > 0 ? view.spec.paperScale : 100.0;  // model mm per paper mm
  const TextHeights heights = textHeights(document);
  const gp_Ax3 frame = view.spec.frame;
  const auto uv = [&](double x, double y) {
    const gp_Vec v(frame.Location(), gp_Pnt(x, y, frame.Location().Z()));
    return gp_Pnt2d(v.Dot(gp_Vec(frame.XDirection())), v.Dot(gp_Vec(frame.YDirection())));
  };
  const auto at = [&](const gp_Pnt& p) { return uv(p.X(), p.Y()); };
  const auto way = [&](const gp_XY& d) { return gp_Vec2d(uv(0, 0), uv(d.X(), d.Y())); };
  std::vector<Item> marks;  // what the words keep off
  const auto segment = [](Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
    Item i;
    i.kind = Item::Kind::Line;
    i.pen = pen;
    i.points = {a, b};
    return i;
  };
  const auto words = [](const std::string& text, const gp_Pnt2d& p, double height, double angle = 0.0) {
    Item i;
    i.kind = Item::Kind::Text;
    i.pen = Pen::Text;
    i.text = text;
    i.height = height;
    i.angle = angle;
    i.hAlign = i.vAlign = 1;
    i.points = {p};
    return i;
  };
  const auto put = [&](Item i) {
    marks.push_back(i);
    view.items.push_back(std::move(i));
  };

  // The lines: each kind by its own weight and dashes, named in the legend.
  const std::vector<RoofLine> pieces = piecesOf(all);
  for (const RoofLine& l : pieces) {
    Item i = segment(l.covered ? Pen::Hidden : Pen::Visible, at(l.a), at(l.b));
    if (l.covered) {
      i.dash = 2;
      i.legend = "上の屋根の下になる所";
    } else if (l.kind == RoofLineKind::Valley) {
      i.dash = 3;
      i.legend = "谷";
    } else if (l.kind == RoofLineKind::Break) {
      i.width = 0.13;
      i.legend = "勾配の変わり目";
    } else if (l.kind == RoofLineKind::Ridge || l.kind == RoofLineKind::Hip) {
      i.legend = "棟・隅棟";
    } else {
      i.width = 0.4;
      i.legend = "屋根の外形（軒先・けらばなど）";
    }
    put(std::move(i));
  }
  const auto walls = outerWallLines(document);
  for (const auto& [a, b] : walls) {
    Item i = segment(Pen::Hidden, at(a), at(b));
    i.legend = "外壁の線（壁芯、各階）";
    put(std::move(i));
  }

  // The overhangs: from the line each roof bears on to its edge, once a side; the line itself where no outer wall is on it.
  const auto dimension = [&](const gp_Pnt& a, const gp_Pnt& b) {
    draw::DimensionMark d;
    d.a = at(a);
    d.b = at(b);
    d.offset = gp_Vec2d(0, 0);
    d.text = thousands(std::hypot(b.X() - a.X(), b.Y() - a.Y()));
    view.dimensions.push_back(d);
    marks.push_back(segment(Pen::Dimension, d.a, d.b));
    const gp_Vec2d v(d.a, d.b);
    double angle = std::atan2(v.Y(), v.X());
    if (angle > M_PI / 2 + 1e-6 || angle <= -M_PI / 2 + 1e-6) angle += angle > 0 ? -M_PI : M_PI;
    const gp_Vec2d up(-std::sin(angle), std::cos(angle));
    marks.push_back(words(d.text, gp_Pnt2d((d.a.XY() + d.b.XY()) / 2).Translated(up * (2.3 * unit)), heights.dimension, angle));
  };
  bool measured = false, unread = false;
  for (const Roof& roof : all.roofs) {
    if (roof.canopy) continue;
    if (!roof.spec) {
      unread = true;
      continue;
    }
    const auto& p = roof.spec->outline;
    double turn = 0;
    for (std::size_t i = 0; i < p.size(); ++i) turn += p[i].X() * p[(i + 1) % p.size()].Y() - p[(i + 1) % p.size()].X() * p[i].Y();
    std::vector<std::pair<gp_XY, gp_XY>> told;  // the edge's line and the way out
    for (std::size_t i = 0; i < p.size(); ++i) {
      const gp_XY a(p[i].X(), p[i].Y()), b(p[(i + 1) % p.size()].X(), p[(i + 1) % p.size()].Y());
      gp_XY along = b - a;
      const double length = along.Modulus();
      if (length < 300.0) continue;
      along /= length;
      const gp_XY out = (turn > 0 ? 1.0 : -1.0) * gp_XY(along.Y(), -along.X());
      // The part of the roof's edge over this side the longest seen.
      double best = 0, from = 0, to = 0, over = 0;
      for (const RoofLine& l : pieces) {
        if (l.roof != roof.object->id || ofTwoSlopes(l.kind) || l.kind == RoofLineKind::Wall) continue;
        const gp_XY q(l.a.X(), l.a.Y()), r(l.b.X(), l.b.Y());
        const double d0 = out.Dot(q - a), d1 = out.Dot(r - a);
        if (std::abs(d0 - d1) > 1.0 || d0 < 1.0 || d0 > 5000.0) continue;
        double s = along.Dot(q - a), t = along.Dot(r - a);
        if (s > t) std::swap(s, t);
        s = std::max(s, 0.0), t = std::min(t, length);
        const double worth = (t - s) * (l.covered ? 0.01 : 1.0);
        if (t - s > 100.0 && worth > best) best = worth, from = s, to = t, over = d0;
      }
      if (!(best > 0)) continue;
      if (std::none_of(walls.begin(), walls.end(), [&](const auto& w) {
            const gp_XY mid = a + along * ((from + to) / 2);
            return onSegment(mid, w.first, w.second, 2.0);
          })) {
        Item bears = segment(Pen::Visible, uv(a.X(), a.Y()), uv(b.X(), b.Y()));
        bears.dash = 1;
        bears.width = 0.13;
        bears.legend = "屋根を受ける線（外壁の線と違う所）";
        put(std::move(bears));
      }
      const gp_XY edge = a + out * over;
      if (std::any_of(told.begin(), told.end(), [&](const auto& t) { return t.second.Dot(out) > 0.9999 && std::abs(out.Dot(edge - t.first)) < 1.0; }))
        continue;
      told.emplace_back(edge, out);
      const gp_XY foot = a + along * (from + (to - from) * 0.2), tip = foot + out * over;
      dimension(gp_Pnt(foot.X(), foot.Y(), 0), gp_Pnt(tip.X(), tip.Y(), 0));
      measured = true;
    }
  }

  // The parts on the roofs (RoofParts.h, docs/lanes/roofparts1.md): each kind by its own line, named once a roof and size.
  std::set<std::string> partKinds;
  std::string partsLost;
  {
    std::map<std::pair<ObjectId, std::string>, std::pair<gp_Pnt2d, int>> labels;  // by roof and words: where, how many
    std::vector<std::pair<ObjectId, std::string>> order;
    for (const PlacedRoofPart& p : roofParts(document)) {
      const std::string& kind = p.spec.kind;
      if (!p.lost.empty()) {
        partsLost += (partsLost.empty() ? "" : "・") + p.name;
        continue;
      }
      partKinds.insert(kind);
      if (kind == "downspout" && p.ground) continue;  // (with the site's, below)
      gp_Pnt2d name;
      double longest = -1;
      for (const PlacedRoofPart::Plan& run : p.plan) {
        if (kind == "downspout" && !run.closed) continue;
        Item i;
        i.kind = run.closed ? Item::Kind::Polyline : Item::Kind::Line;
        i.pen = Pen::Visible;
        i.closed = run.closed;
        for (const gp_Pnt& q : run.points) i.points.push_back(at(q));
        i.width = kind == "roof_gutter" ? 0.13 : kind == "snow_guard" ? 0.3 : 0.25;
        if (kind == "snow_guard") i.dash = 1;
        i.legend = kind == "downspout" ? "竪樋（下の屋根へ）" : roofPartWord(kind);
        const std::string legend = i.legend;
        const double l = i.points[0].Distance(i.points[1]);
        // A leader's foot: on the line (a rectangle's: its longest side; a skylight: its middle).
        if (l > longest) longest = l, name = gp_Pnt2d(i.points[0].XY() * 0.7 + i.points[1].XY() * 0.3);
        if (kind == "skylight") {
          name = gp_Pnt2d((i.points[0].XY() + i.points[2].XY()) / 2);
          for (std::size_t k = 0; k < 2; ++k) {  // an opening: crossed
            Item x = segment(Pen::Visible, i.points[k], i.points[k + 2]);
            x.width = 0.13;
            x.legend = legend;
            put(std::move(x));
          }
        }
        // Under a higher roof: dashed there, as the roof's own lines are.
        Roofs sides;
        sides.roofs = all.roofs;
        sides.slopes = all.slopes;
        const std::size_t on = static_cast<std::size_t>(
            std::find_if(all.roofs.begin(), all.roofs.end(), [&](const Roof& r) { return r.object->id == p.roof; }) - all.roofs.begin());
        for (std::size_t k = 0; on < all.roofs.size() && k + (run.closed ? 0 : 1) < run.points.size(); ++k)
          sides.lines.push_back({RoofLineKind::Edge, on, run.points[k], run.points[(k + 1) % run.points.size()]});
        const std::vector<RoofLine> pieces = piecesOf(sides);
        if (std::any_of(pieces.begin(), pieces.end(), [](const RoofLine& l) { return l.covered; })) {
          for (const RoofLine& l : pieces) {
            Item one = segment(l.covered ? Pen::Hidden : Pen::Visible, at(l.a), at(l.b));
            one.width = i.width;
            one.dash = i.dash;
            one.legend = l.covered ? "上の屋根の下になる所" : legend;
            if (l.covered) one.dash = 2;
            put(std::move(one));
          }
          continue;
        }
        put(std::move(i));
      }
      if (longest < 0) continue;
      const std::string text = std::string(roofPartWord(kind)) + (p.spec.mark.empty() ? "" : " " + p.spec.mark) + "　" +
                               (kind == "roof_gutter" ? p.words().substr(0, p.words().find("・長さ")) + (p.spec.product.empty() ? "" : "・" + p.spec.product)
                                                      : p.words());
      const auto key = std::make_pair(p.roof, text);
      if (const auto known = labels.find(key); known != labels.end()) ++known->second.second;
      else labels[key] = {name, 1}, order.push_back(key);
    }
    for (const auto& key : order) {
      const auto& [where, count] = labels[key];
      view.bracingMarks.push_back({where, key.second + (count > 1 && key.second.rfind("トップライト", 0) == 0 ? "（" + std::to_string(count) + " か所）" : ""), heights.mark});
    }
  }

  // The 竪樋 the site's drainage has, as the site plan marks them.
  int downspouts = 0;
  for (const DrainagePoint& d : siteDrainageOf(document).points) {
    if (d.kind != "downspout") continue;
    const gp_Pnt2d c = uv(d.at[0], d.at[1]);
    const double h = 0.8 * unit;
    Item box;
    box.kind = Item::Kind::Polyline;
    box.pen = Pen::Visible;
    box.closed = true;
    box.points = {c.Translated(gp_Vec2d(-h, -h)), c.Translated(gp_Vec2d(h, -h)), c.Translated(gp_Vec2d(h, h)), c.Translated(gp_Vec2d(-h, h))};
    box.legend = "竪樋の位置";
    put(std::move(box));
    view.bracingMarks.push_back(draw::View::BracingMark::led(c.Translated(gp_Vec2d(3 * h, 2 * h)), c, "竪樋" + (d.name.empty() ? "" : " " + d.name) + (d.note.empty() ? "" : " " + d.note), heights.mark));
    ++downspouts;
  }

  // Each slope's fall and pitch, and each roof's symbol on its largest slope, where they are seen and clear.
  const BuildUps build = buildUps(document);
  std::map<std::size_t, std::vector<const Slope*>> groups;
  for (const Slope& s : all.slopes) groups[s.group].push_back(&s);
  struct Seen {
    const Slope* slope;
    std::vector<gp_XY> places;  // the nearest to the middle of what is seen first
  };
  std::vector<Seen> seen;
  for (const auto& [group, faces] : groups) {
    Seen best{nullptr, {}};
    double most = 0;
    for (const Slope* s : faces) {
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const gp_XY& p : s->loops.front()) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
      const double step = std::max({1.5 * unit, (x1 - x0) / 60, (y1 - y0) / 60});
      std::vector<gp_XY> places;
      gp_XY sum(0, 0);
      for (double x = x0 + step / 2; x < x1; x += step)
        for (double y = y0 + step / 2; y < y1; y += step) {
          const gp_XY p(x, y);
          if (s->covers(p) && !coveredAt(all, s->roof, p, s->zAt(p))) places.push_back(p), sum += p;
        }
      if (places.empty() || static_cast<double>(places.size()) * step * step <= most) continue;
      most = static_cast<double>(places.size()) * step * step;
      const gp_XY mid = sum / static_cast<double>(places.size());
      std::stable_sort(places.begin(), places.end(), [&](const gp_XY& a, const gp_XY& b) { return (a - mid).SquareModulus() < (b - mid).SquareModulus(); });
      best = {s, std::move(places)};
    }
    if (best.slope) seen.push_back(std::move(best));
  }
  std::stable_sort(seen.begin(), seen.end(), [](const Seen& a, const Seen& b) { return a.slope->area() > b.slope->area(); });
  // Whether the drawn box (centre, its half sizes along `u` and across) is wholly on the slope as seen, clear of everything.
  const auto seenAround = [&](const Slope& s, const gp_XY& c, const gp_XY& u, double half, double side) {
    const gp_XY v(-u.Y(), u.X());
    for (const double i : {-1.0, 0.0, 1.0})
      for (const double j : {-1.0, 0.0, 1.0}) {
        const gp_XY p = c + u * (i * half) + v * (j * side);
        if (!s.covers(p) || coveredAt(all, s.roof, p, s.zAt(p))) return false;
      }
    return true;
  };
  std::set<std::size_t> named;
  bool canopyMeasured = false;  // lane sitefix2
  std::string bare;
  const auto wide = [&](const std::string& text, double height) {  // half the words' width on the model
    double n = 0;
    for (std::size_t i = 0; i < text.size(); ++i)
      if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) n += static_cast<unsigned char>(text[i]) < 0x80 ? 0.6 : 1.0;
    return n * height * unit / 2;
  };
  for (const Seen& s : seen) {
    const Slope& slope = *s.slope;
    const Roof& roof = all.roofs[slope.roof];
    const gp_XY xAxis(frame.XDirection().X(), frame.XDirection().Y());
    if (named.insert(slope.roof).second) {
      const auto code = build.ofObject.find(roof.object->id);
      const bool given = code != build.ofObject.end();
      const std::string text = roof.canopy ? "庇" : given ? code->second : "構成 未入力";
      if (!roof.canopy && !given) bare += (bare.empty() ? "" : "・") + roof.object->name;
      const double height = roof.canopy || !given ? heights.dimension : heights.room;
      bool placed = false;
      for (const gp_XY& p : s.places) {
        Item i = words(text, uv(p.X(), p.Y()), height);
        if (!seenAround(slope, p, xAxis, wide(text, height) + unit, (height / 2 + 1.0) * unit) || !draw::textIsClear(i, marks, unit, 0.8)) continue;
        put(std::move(i));
        placed = true;
        break;
      }
      if (!placed) view.bracingMarks.push_back({uv(s.places.front().X(), s.places.front().Y()), text, height}), view.bracingMarks.back().area = true;  // lane drawpolish1: a roof's name
    }
    const double pitch = std::hypot(slope.a, slope.b);
    if (pitch < kLevel) {
      view.bracingMarks.push_back({uv(s.places.front().X(), s.places.front().Y()), "水平", heights.dimension});
      view.bracingMarks.back().area = true;
      continue;
    }
    char text[32];
    std::snprintf(text, sizeof text, "%g/10", std::round(pitch * 100.0) / 10.0);
    const gp_XY fall = gp_XY(-slope.a, -slope.b) / pitch;
    gp_Vec2d down = way(fall);
    down.Normalize();
    // The arrow with its pitch along it, on the upper side of the words.
    double angle = std::atan2(down.Y(), down.X());
    if (angle > M_PI / 2 + 1e-6 || angle <= -M_PI / 2 + 1e-6) angle += angle > 0 ? -M_PI : M_PI;
    const gp_Vec2d up(-std::sin(angle), std::cos(angle));
    const double off = (heights.dimension / 2 + 1.0) * unit;
    bool placed = false;
    for (const double length : {12.0, 8.0}) {
      for (const gp_XY& p : s.places) {
        const double half = length / 2 * unit;
        if (!seenAround(slope, p, fall, half + unit, 2 * off)) continue;
        const gp_Pnt2d c = uv(p.X(), p.Y()), tail = c.Translated(down * -half), tip = c.Translated(down * half);
        const Item value = words(text, c.Translated(up * off), heights.dimension, angle);
        if (!draw::textIsClear(value, marks, unit, 0.8)) continue;
        // (the arrow's own room, tried as words along it)
        if (!draw::textIsClear(words(std::string(static_cast<std::size_t>(length / 1.5), '-'), c, 2.0, angle), marks, unit, 0.5)) continue;
        for (Item i : {segment(Pen::Visible, tail, tip), segment(Pen::Visible, tip, tip.Translated(down.Rotated(0.4) * (-2.2 * unit))),
                       segment(Pen::Visible, tip, tip.Translated(down.Rotated(-0.4) * (-2.2 * unit)))}) {
          i.width = 0.18;
          i.legend = "屋根の流れ（矢印の先が低い）と勾配";
          put(std::move(i));
        }
        put(value);
        placed = true;
        break;
      }
      if (placed) break;
    }
    if (!placed) view.bracingMarks.push_back({uv(s.places.front().X(), s.places.front().Y()), text, heights.dimension});
  }

  // Lane sitefix2 (B-15): a canopy's depth from the wall's face and its width (from the nearest grid line).
  std::string unplaced;
  for (const Roof& roof : all.roofs) {
    if (!roof.canopy) continue;
    const auto stored = roof.object->attributes.find("canopy");
    const auto c = stored == roof.object->attributes.end() ? nlohmann::json() : nlohmann::json::parse(stored->second, nullptr, false);
    const auto face = c.is_object() ? c.value("face", std::vector<double>{}) : std::vector<double>{};
    const auto out = c.is_object() ? c.value("out", std::vector<double>{}) : std::vector<double>{};
    if (face.size() < 2 || out.size() < 2) continue;
    const double depth = c.value("depth", 0.0), width = c.value("width", 0.0);
    const gp_Pnt2d f = uv(face[0], face[1]);
    const gp_Vec2d d(f, uv(face[0] + out[0], face[1] + out[1]));
    if (depth <= 0 || width <= 0 || d.Magnitude() < 1e-9) continue;
    const gp_Vec2d o = d.Normalized(), w(-o.Y(), o.X());
    draw::placing::Ground ground(view.items, unit);
    const auto anywhere = [](const std::vector<Item>&) { return true; };
    const auto put2 = [&](const draw::placing::Chain& chain, const std::vector<draw::placing::Side>& sides, double from, double to) {
      auto placed = draw::placing::placeChain(chain, sides, from, to, ground, unit, heights.dimension, anywhere);
      if (!placed) return false;
      for (Item& i : *placed) ground.add(i), put(std::move(i));
      return true;
    };
    // its depth across it, near one end; its width along its outer edge, inside it
    const bool deep = put2({f, o, w, {0.0, depth}}, {{width / 2, -1.0}, {-width / 2, 1.0}}, 1.5, std::max(3.0, width / unit - 1.5));
    const bool broad = put2({f, w, -o, {-width / 2, width / 2}}, {{-depth, 1.0}, {0.0, -1.0}}, 1.5, std::max(3.0, depth / unit - 1.5));
    if (!deep || !broad)
      unplaced += (unplaced.empty() ? "" : "・") + std::string("出 ") + draw::placing::thousands(depth) + " 幅 " + draw::placing::thousands(width);
    canopyMeasured = true;
  }
  if (!unplaced.empty()) view.calculationNotes.push_back("寸法を書く場所が無い庇：" + unplaced + "。");

  // The lines' names, along them.
  std::set<std::pair<std::string, RoofLineKind>> told;
  const auto lengthOf = [](const RoofLine& l) { return std::hypot(l.b.X() - l.a.X(), l.b.Y() - l.a.Y()); };
  std::vector<const RoofLine*> order;
  std::set<ObjectId> canopies;
  for (const Roof& r : all.roofs)
    if (r.canopy) canopies.insert(r.object->id);
  for (const RoofLine& l : pieces)
    if (!l.covered && !canopies.count(l.roof)) order.push_back(&l);
  std::stable_sort(order.begin(), order.end(), [&](const RoofLine* a, const RoofLine* b) { return lengthOf(*a) > lengthOf(*b); });
  for (const RoofLine* l : order) {
    const std::string text = roofLineWord(l->kind);
    const gp_Pnt2d a = at(l->a), b = at(l->b);
    double angle = std::atan2(b.Y() - a.Y(), b.X() - a.X());
    if (angle > M_PI / 2 + 1e-6 || angle <= -M_PI / 2 + 1e-6) angle += angle > 0 ? -M_PI : M_PI;
    const gp_Vec2d up(-std::sin(angle), std::cos(angle));
    bool placed = false;
    if (lengthOf(*l) > 2 * wide(text, heights.dimension) + 2 * unit)
      for (const double t : {0.5, 0.4, 0.6, 0.3, 0.7, 0.2, 0.8}) {
        for (const double side : {1.0, -1.0}) {
          Item i = words(text, gp_Pnt2d(a.XY() * (1 - t) + b.XY() * t).Translated(up * (side * (heights.dimension / 2 + 1.0) * unit)), heights.dimension, angle);
          if (!draw::textIsClear(i, marks, unit, 0.4)) continue;
          put(std::move(i));
          placed = true;
          break;
        }
        if (placed) break;
      }
    const bool first = told.insert({l->roof, l->kind}).second;
    if (!placed && first) view.bracingMarks.push_back({gp_Pnt2d((a.XY() + b.XY()) / 2), text, heights.dimension});
  }

  // The grid lines, and the drawing's extent.
  for (const Object& o : document.objects()) {
    const auto* node = std::get_if<GroupNode>(&o.recipe.base);
    if (!node || !node->grid || !document.isVisible(o.id)) continue;
    const gp_Trsf w = document.worldTransform(o);
    for (int family = 0; family < 2; ++family) {
      const gp_Dir along = (family == 0 ? gp::DY() : gp::DX()).Transformed(w);
      for (const GridAxis& axis : family == 0 ? node->grid->x : node->grid->y) {
        draw::GridMark m;
        m.name = axis.name;
        m.family = family;
        m.point = at((family == 0 ? gp_Pnt(axis.offset, 0, 0) : gp_Pnt(0, axis.offset, 0)).Transformed(w));
        m.direction = gp_Dir2d(way(gp_XY(along.X(), along.Y())));
        m.inPlan = true;
        view.grids.push_back(m);
      }
    }
  }
  view.minU = view.minV = 1e300, view.maxU = view.maxV = -1e300;
  for (const Item& i : view.items)
    for (const gp_Pnt2d& p : i.points)
      view.minU = std::min(view.minU, p.X()), view.minV = std::min(view.minV, p.Y()), view.maxU = std::max(view.maxU, p.X()), view.maxV = std::max(view.maxV, p.Y());
  view.objects = static_cast<int>(all.roofs.size());

  auto& notes = view.calculationNotes;
  notes.push_back("屋根を上から見た図です。棟・谷・軒先などの線と勾配は、屋根の形から取っています。R1・R2…は部位の構成表の記号です。");
  if (measured) {
    const auto lines = roofLines(document);
    const bool verge = std::any_of(lines.begin(), lines.end(), [](const RoofLine& l) { return l.kind == RoofLineKind::Verge; });
    notes.push_back(std::string(verge ? "軒・けらば" : "軒") + "の出は、屋根を受ける線（壁や桁の芯）から先までの水平の長さ（mm）です。");
  }
  if (canopyMeasured) notes.push_back("庇の出は、外壁の外面から先までの水平の長さ（mm）です。");
  if (walls.empty()) notes.push_back("壁で囲まれた形が無いので、外壁の線はありません。");
  if (unread) notes.push_back("形を直接直した屋根は、元の寸法が残っていないので出の寸法がありません。");
  if (all.curved) notes.push_back("曲がった面の屋根は、勾配を書いていません。");
  if (!bare.empty()) notes.push_back("構成が未入力で、記号の無い屋根：" + bare + "。");
  for (const auto& line : construction::roofPartLines(document)) notes.push_back(line.name + "（架構の部材）：" + line.words + "。");  // lane roofmat1
  // What the model does not hold (docs/lanes/roofparts1.md: a part placed on a roof leaves this list).
  std::string absent;
  for (const char* kind : {"roof_gutter", "snow_guard", "skylight", "ridge_vent"})
    if (!partKinds.count(kind)) absent += std::string(absent.empty() ? "" : "・") + roofPartWord(kind);
  if (!downspouts && !partKinds.count("downspout")) absent += std::string(absent.empty() ? "" : "・") + "竪樋（位置は配置図の排水の入力で入ります）";
  if (!absent.empty()) notes.push_back("モデルに無いので描いていない物：" + absent + "。");
  if (!partsLost.empty()) notes.push_back("屋根を変えて付く所が無くなり、描いていない部品：" + partsLost + "（置き直すか、消してください）。");
  return view;
}
}  // namespace sbr::doc
