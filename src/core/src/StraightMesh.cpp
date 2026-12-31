// Lane sashmodel1. See StraightMesh.h.
#include "sbr/geom/StraightMesh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <list>
#include <utility>
#include <vector>

#include <BRepAdaptor_Curve.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Geom_CylindricalSurface.hxx>
#include <Geom_Plane.hxx>
#include <Poly_PolygonOnTriangulation.hxx>
#include <Poly_Triangulation.hxx>
#include <TColStd_Array1OfInteger.hxx>
#include <TopExp_Explorer.hxx>
#include <TopLoc_Location.hxx>
#include <TopTools_MapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Iterator.hxx>
#include <gp_Ax1.hxx>
#include <gp_Circ.hxx>
#include <gp_Cylinder.hxx>
#include <gp_Pln.hxx>
#include <gp_Vec.hxx>

namespace sbr::geom {
namespace {
constexpr double kSame = 1e-5;

// An edge as points, along its own curve.
struct Line {
  TopoDS_Edge edge;  // as it stands in its wire
  std::vector<gp_Pnt> points;
  bool arc = false;
  bool closed() const { return points.front().Distance(points.back()) < kSame; }
  bool turned() const { return edge.Orientation() == TopAbs_REVERSED; }
  const gp_Pnt& first() const { return turned() ? points.back() : points.front(); }
  const gp_Pnt& last() const { return turned() ? points.front() : points.back(); }
};
struct Meshed {
  TopoDS_Face face;
  std::vector<gp_Pnt> nodes;
  std::vector<gp_Dir> normals;
  std::vector<std::array<int, 3>> triangles;
  struct OnEdge {
    TopoDS_Edge edge;
    std::vector<int> nodes, other;  // other: of a seam, on its second side
  };
  std::vector<OnEdge> edges;
};

bool pointsOf(const TopoDS_Edge& edge, double linear, double angular, Line& out) {
  if (BRep_Tool::Degenerated(edge)) return false;
  out.edge = edge;
  const BRepAdaptor_Curve curve(edge);
  const double a = curve.FirstParameter(), b = curve.LastParameter();
  int parts = 1;
  if (curve.GetType() == GeomAbs_Circle) {
    out.arc = true;
    const double r = curve.Circle().Radius();
    const double most = std::min(angular, r > linear ? 2.0 * std::acos(1.0 - linear / r) : angular);
    if (!(most > 1e-3) || !(b > a)) return false;
    parts = std::max(b - a > 6.0 ? 6 : 2, static_cast<int>(std::ceil((b - a) / most - 1e-9)));
  } else if (curve.GetType() != GeomAbs_Line) {
    return false;
  }
  for (int k = 0; k <= parts; ++k) out.points.push_back(curve.Value(k == parts ? b : a + (b - a) * k / parts));
  return true;
}

struct Node2 {
  double x, y;
  int node;
};
double turn(const Node2& a, const Node2& b, const Node2& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
double areaOf(const std::vector<Node2>& l) {
  double sum = 0;
  for (std::size_t i = 0; i < l.size(); ++i) {
    const Node2 &p = l[i], &q = l[(i + 1) % l.size()];
    sum += p.x * q.y - q.x * p.y;
  }
  return sum / 2;
}

// The triangles of an outline (anticlockwise) less its holes (clockwise), by cutting its ears off; false: not found.
bool ears(std::vector<Node2> outline, std::vector<std::vector<Node2>> holes, std::vector<std::array<int, 3>>& out) {
  double all = areaOf(outline);
  for (const auto& h : holes) all += areaOf(h);
  if (!(all > 1e-9)) return false;
  // Each hole joined to the outline by a bridge there and back, the one farthest to the right first.
  const auto right = [](const std::vector<Node2>& h) { return std::max_element(h.begin(), h.end(), [](const Node2& a, const Node2& b) { return a.x < b.x; }); };
  std::sort(holes.begin(), holes.end(), [&](const auto& a, const auto& b) { return right(a)->x > right(b)->x; });
  for (std::size_t k = 0; k < holes.size(); ++k) {
    const auto& hole = holes[k];
    const std::size_t from = static_cast<std::size_t>(right(hole) - hole.begin());
    const Node2 m = hole[from];
    const auto crosses = [&](const std::vector<Node2>& l, const Node2& v) {
      for (std::size_t i = 0; i < l.size(); ++i) {
        const Node2 &p = l[i], &q = l[(i + 1) % l.size()];
        if (p.node == v.node || q.node == v.node || p.node == m.node || q.node == m.node) continue;
        if (turn(m, v, p) * turn(m, v, q) <= 0 && turn(p, q, m) * turn(p, q, v) <= 0) return true;
      }
      return false;
    };
    std::size_t to = outline.size();
    double near = 1e300;
    for (std::size_t i = 0; i < outline.size(); ++i) {
      const Node2& v = outline[i];
      const double d = std::hypot(v.x - m.x, v.y - m.y);
      if (d >= near) continue;
      // Into the outline's inside at that corner.
      const Node2 &p = outline[(i + outline.size() - 1) % outline.size()], &q = outline[(i + 1) % outline.size()];
      const bool within = turn(p, v, q) > 0 ? turn(p, v, m) > 0 && turn(v, q, m) > 0 : turn(p, v, m) > 0 || turn(v, q, m) > 0;
      if (!within || crosses(outline, v)) continue;
      if (std::any_of(holes.begin() + static_cast<std::ptrdiff_t>(k), holes.end(), [&](const auto& h) { return crosses(h, v); })) continue;
      near = d, to = i;
    }
    if (to == outline.size()) return false;
    std::vector<Node2> bridged(outline.begin(), outline.begin() + static_cast<std::ptrdiff_t>(to) + 1);
    for (std::size_t i = 0; i <= hole.size(); ++i) bridged.push_back(hole[(from + i) % hole.size()]);
    bridged.insert(bridged.end(), outline.begin() + static_cast<std::ptrdiff_t>(to), outline.end());
    outline = std::move(bridged);
  }
  double made = 0;
  const double flat = 1e-9;
  while (outline.size() > 3) {
    const std::size_t n = outline.size();
    // The best shaped of the ears, so that a round end is no fan of needles.
    std::size_t best = n;
    double score = -1;
    for (std::size_t i = 0; i < n; ++i) {
      const Node2 &p = outline[(i + n - 1) % n], &v = outline[i], &q = outline[(i + 1) % n];
      const double area = turn(p, v, q);
      if (area <= flat) continue;
      const double across = std::hypot(q.x - p.x, q.y - p.y);
      const double good = area / std::max(1e-12, across * across);
      if (good <= score) continue;
      const bool empty = std::none_of(outline.begin(), outline.end(), [&](const Node2& c) {
        const auto at = [&](const Node2& o) { return c.node == o.node || (std::abs(c.x - o.x) < 1e-9 && std::abs(c.y - o.y) < 1e-9); };
        return !at(p) && !at(v) && !at(q) && turn(p, v, c) >= -flat && turn(v, q, c) >= -flat && turn(q, p, c) >= -flat;
      });
      if (empty) best = i, score = good;
    }
    if (best == n) {
      // Only corners in line left, or none: one of those goes without a triangle.
      const auto line = [&](std::size_t i) { return std::abs(turn(outline[(i + n - 1) % n], outline[i], outline[(i + 1) % n])) <= flat; };
      for (std::size_t i = 0; i < n && best == n; ++i)
        if (line(i)) best = i;
      if (best == n) return false;
    } else {
      const Node2 &p = outline[(best + n - 1) % n], &v = outline[best], &q = outline[(best + 1) % n];
      out.push_back({p.node, v.node, q.node}), made += turn(p, v, q) / 2;
    }
    outline.erase(outline.begin() + static_cast<std::ptrdiff_t>(best));
  }
  if (const double area = turn(outline[0], outline[1], outline[2]); area > flat)
    out.push_back({outline[0].node, outline[1].node, outline[2].node}), made += area / 2;
  return std::abs(made - all) <= 1e-6 * all + 1e-6;
}

bool planar(const gp_Pln& plane, const std::vector<std::vector<Line>>& wires, Meshed& out) {
  const gp_Dir x = plane.XAxis().Direction(), y = plane.YAxis().Direction(), normal = x.Crossed(y);
  std::vector<std::vector<Node2>> loops;
  for (const std::vector<Line>& wire : wires) {
    // The edges one after another as they join.
    std::vector<const Line*> chain;
    std::vector<bool> used(wire.size(), false);
    chain.push_back(&wire.front()), used[0] = true;
    while (chain.size() < wire.size()) {
      std::size_t next = wire.size();
      for (std::size_t i = 0; i < wire.size() && next == wire.size(); ++i)
        if (!used[i] && wire[i].first().Distance(chain.back()->last()) < kSame) next = i;
      if (next == wire.size()) return false;
      used[next] = true, chain.push_back(&wire[next]);
    }
    if (chain.back()->last().Distance(chain.front()->first()) > kSame) return false;
    std::vector<Node2> loop;
    const int start = static_cast<int>(out.nodes.size());
    std::size_t count = 0;
    for (const Line* l : chain) count += l->points.size() - 1;
    if (count < 3) return false;
    int at = 0;
    for (const Line* l : chain) {
      const int n = static_cast<int>(l->points.size());
      Meshed::OnEdge on{l->edge, std::vector<int>(l->points.size()), {}};
      for (int k = 0; k < n; ++k) {
        const int along = l->turned() ? n - 1 - k : k;
        on.nodes[static_cast<std::size_t>(along)] = start + (at + k) % static_cast<int>(count);
        if (k == n - 1) continue;
        const gp_Pnt& p = l->points[static_cast<std::size_t>(along)];
        const gp_Vec v(plane.Location(), p);
        if (std::abs(v.Dot(gp_Vec(normal))) > 1e-3) return false;
        loop.push_back({v.Dot(gp_Vec(x)), v.Dot(gp_Vec(y)), start + at + k});
        out.nodes.push_back(p), out.normals.push_back(normal);
      }
      at += n - 1;
      out.edges.push_back(std::move(on));
    }
    loops.push_back(std::move(loop));
  }
  // The outline is the one round the largest area; it goes anticlockwise here, the holes the other way.
  const auto biggest = std::max_element(loops.begin(), loops.end(), [](const auto& a, const auto& b) { return std::abs(areaOf(a)) < std::abs(areaOf(b)); });
  std::iter_swap(loops.begin(), biggest);
  for (std::size_t i = 0; i < loops.size(); ++i)
    if ((areaOf(loops[i]) > 0) != (i == 0)) std::reverse(loops[i].begin(), loops[i].end());
  std::vector<Node2> outline = std::move(loops.front());
  loops.erase(loops.begin());
  return ears(std::move(outline), std::move(loops), out.triangles);
}

bool round(const gp_Cylinder& cylinder, const std::vector<std::vector<Line>>& wires, Meshed& out) {
  if (wires.size() != 1 || wires.front().size() != 4) return false;
  std::vector<const Line*> arcs, lines;
  for (const Line& l : wires.front()) (l.arc ? arcs : lines).push_back(&l);
  if (arcs.size() != 2 || lines.size() != 2 || arcs[0]->points.size() != arcs[1]->points.size()) return false;
  const gp_Ax1 axis = cylinder.Axis();
  const gp_Vec up(axis.Direction());
  const auto high = [&](const gp_Pnt& p) { return gp_Vec(axis.Location(), p).Dot(up); };
  const std::size_t n = arcs[0]->points.size();
  // The second arc's points against the first's, over the same places round the axis.
  const gp_Vec rise = up * (high(arcs[1]->points.front()) - high(arcs[0]->points.front()));
  if (rise.Magnitude() < kSame) return false;
  const auto over = [&](bool back) {
    for (std::size_t k = 0; k < n; ++k)
      if (arcs[0]->points[k].Translated(rise).Distance(arcs[1]->points[back ? n - 1 - k : k]) > 1e-3) return false;
    return true;
  };
  const bool back = !over(false);
  if (back && !over(true)) return false;
  const bool direct = cylinder.Position().Direct();
  for (const bool second : {false, true})
    for (std::size_t k = 0; k < n; ++k) {
      const gp_Pnt& p = arcs[second ? 1 : 0]->points[second && back ? n - 1 - k : k];
      const gp_Vec from(axis.Location(), p);
      const gp_Vec off = from - up * from.Dot(up);
      if (std::abs(off.Magnitude() - cylinder.Radius()) > 1e-3) return false;
      out.nodes.push_back(p), out.normals.push_back(gp_Dir(direct ? off : -off));
    }
  const int m = static_cast<int>(n);
  for (int k = 0; k + 1 < m; ++k) {
    std::array<int, 3> a{k, k + 1, m + k + 1}, b{k, m + k + 1, m + k};
    const auto at = [&](int i) { return out.nodes[static_cast<std::size_t>(i)]; };
    if (gp_Vec(at(a[0]), at(a[1])).Crossed(gp_Vec(at(a[0]), at(a[2]))).Dot(gp_Vec(out.normals[static_cast<std::size_t>(k)])) < 0) std::swap(a[1], a[2]), std::swap(b[1], b[2]);
    out.triangles.push_back(a), out.triangles.push_back(b);
  }
  for (const bool second : {false, true}) {
    Meshed::OnEdge on{arcs[second ? 1 : 0]->edge, {}, {}};
    for (int k = 0; k < m; ++k) on.nodes.push_back((second ? m : 0) + (second && back ? m - 1 - k : k));
    out.edges.push_back(std::move(on));
  }
  const auto endOf = [&](const Line& l, int k) {  // the line's nodes, when it stands at the arcs' k-th points
    const gp_Pnt &low = out.nodes[static_cast<std::size_t>(k)], &top = out.nodes[static_cast<std::size_t>(m + k)];
    if (l.points.front().Distance(low) < 1e-3 && l.points.back().Distance(top) < 1e-3) return std::vector<int>{k, m + k};
    if (l.points.front().Distance(top) < 1e-3 && l.points.back().Distance(low) < 1e-3) return std::vector<int>{m + k, k};
    return std::vector<int>();
  };
  if (lines[0]->edge.IsSame(lines[1]->edge)) {  // the seam of a whole pin
    Meshed::OnEdge on{lines[0]->edge, endOf(*lines[0], 0), endOf(*lines[0], m - 1)};
    if (on.nodes.empty() || on.other.empty()) return false;
    out.edges.push_back(std::move(on));
    return true;
  }
  for (const Line* l : lines) {
    auto at = endOf(*l, 0);
    if (at.empty()) at = endOf(*l, m - 1);
    if (at.empty()) return false;
    out.edges.push_back({l->edge, std::move(at), {}});
  }
  return true;
}

Handle(Poly_PolygonOnTriangulation) polygonOf(const std::vector<int>& nodes, double deflection) {
  TColStd_Array1OfInteger at(1, static_cast<int>(nodes.size()));
  for (std::size_t i = 0; i < nodes.size(); ++i) at.SetValue(static_cast<int>(i) + 1, nodes[i] + 1);
  Handle(Poly_PolygonOnTriangulation) out = new Poly_PolygonOnTriangulation(at);
  out->Deflection(deflection);
  return out;
}
}  // namespace

bool meshStraight(const TopoDS_Shape& solid, double linear, double angular) {
  if (solid.IsNull() || !(linear > 0) || !(angular > 0)) return false;
  std::vector<Meshed> made;
  TopTools_MapOfShape seen;  // the two ends of an extrusion are one face, moved
  for (TopExp_Explorer f(solid, TopAbs_FACE); f.More(); f.Next()) {
    const TopoDS_Face face = TopoDS::Face(f.Current());
    TopLoc_Location where;
    if (!seen.Add(face.Located(TopLoc_Location()).Oriented(TopAbs_FORWARD))) continue;
    if (!BRep_Tool::Triangulation(face, where).IsNull()) return false;
    std::vector<std::vector<Line>> wires;
    for (TopoDS_Iterator w(face.Oriented(TopAbs_FORWARD)); w.More(); w.Next()) {
      if (w.Value().ShapeType() != TopAbs_WIRE) return false;
      std::vector<Line> wire;
      for (TopoDS_Iterator e(w.Value()); e.More(); e.Next()) {
        Line line;
        if (!pointsOf(TopoDS::Edge(e.Value()), linear, angular, line)) return false;
        wire.push_back(std::move(line));
      }
      if (wire.empty()) return false;
      wires.push_back(std::move(wire));
    }
    if (wires.empty()) return false;
    Meshed one;
    one.face = face;
    const Handle(Geom_Surface) surface = BRep_Tool::Surface(face);
    if (const auto plane = Handle(Geom_Plane)::DownCast(surface); !plane.IsNull()) {
      if (!planar(plane->Pln(), wires, one)) return false;
    } else if (const auto cylinder = Handle(Geom_CylindricalSurface)::DownCast(surface); !cylinder.IsNull()) {
      if (!round(cylinder->Cylinder(), wires, one)) return false;
    } else {
      return false;
    }
    made.push_back(std::move(one));
  }
  if (made.empty()) return false;
  BRep_Builder builder;
  for (const Meshed& m : made) {
    const TopLoc_Location where = m.face.Location();
    const gp_Trsf home = where.IsIdentity() ? gp_Trsf() : where.Transformation().Inverted();
    Handle(Poly_Triangulation) mesh = new Poly_Triangulation(static_cast<int>(m.nodes.size()), static_cast<int>(m.triangles.size()), Standard_False, Standard_True);
    for (std::size_t i = 0; i < m.nodes.size(); ++i) {
      mesh->SetNode(static_cast<int>(i) + 1, m.nodes[i].Transformed(home));
      mesh->SetNormal(static_cast<int>(i) + 1, m.normals[i].Transformed(home));
    }
    for (std::size_t i = 0; i < m.triangles.size(); ++i)
      mesh->SetTriangle(static_cast<int>(i) + 1, Poly_Triangle(m.triangles[i][0] + 1, m.triangles[i][1] + 1, m.triangles[i][2] + 1));
    mesh->Deflection(linear);
    builder.UpdateFace(m.face, mesh);
    for (const Meshed::OnEdge& e : m.edges) {
      if (e.other.empty()) builder.UpdateEdge(e.edge, polygonOf(e.nodes, linear), mesh, where);
      else builder.UpdateEdge(e.edge, polygonOf(e.nodes, linear), polygonOf(e.other, linear), mesh, where);
    }
  }
  return true;
}
}  // namespace sbr::geom
