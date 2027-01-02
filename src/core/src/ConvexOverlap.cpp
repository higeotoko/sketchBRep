#include "sbr/ConvexOverlap.h"

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <algorithm>
#include <cmath>

namespace sbr::construction {
namespace {
constexpr double kEps = 1e-6;  // mm: on a plane / the same point

gp_Vec newell(const std::vector<gp_Pnt>& poly) {
  gp_Vec n(0, 0, 0);
  for (std::size_t i = 0; i < poly.size(); ++i) {
    const gp_Pnt& p = poly[i];
    const gp_Pnt& q = poly[(i + 1) % poly.size()];
    n += gp_Vec((p.Y() - q.Y()) * (p.Z() + q.Z()), (p.Z() - q.Z()) * (p.X() + q.X()), (p.X() - q.X()) * (p.Y() + q.Y()));
  }
  return n;
}
double along(const gp_Pnt& p, const gp_Vec& n) { return gp_Vec(p.XYZ()).Dot(n); }
void addUnique(std::vector<gp_Pnt>& points, const gp_Pnt& p) {
  for (const auto& q : points)
    if (q.SquareDistance(p) <= kEps * kEps) return;
  points.push_back(p);
}
// The polygon of points on one plane, in order around their centre.
std::vector<gp_Pnt> ordered(std::vector<gp_Pnt> points, const gp_Vec& n) {
  gp_XYZ c(0, 0, 0);
  for (const auto& p : points) c += p.XYZ();
  c /= static_cast<double>(points.size());
  gp_Vec u;
  bool found = false;
  for (const auto& p : points)
    if (gp_Vec(c, p.XYZ()).Magnitude() > kEps) {
      u = gp_Vec(c, p.XYZ());
      found = true;
      break;
    }
  if (!found) return {};
  u.Normalize();
  const gp_Vec v = n.Crossed(u);
  std::sort(points.begin(), points.end(), [&](const gp_Pnt& a, const gp_Pnt& b) {
    const gp_Vec da(c, a.XYZ()), db(c, b.XYZ());
    return std::atan2(da.Dot(v), da.Dot(u)) < std::atan2(db.Dot(v), db.Dot(u));
  });
  return points;
}
// The part of a convex solid (its faces) on the inner side of the plane n·x = d (n outward of the part kept).
std::vector<ConvexFace> clip(const std::vector<ConvexFace>& faces, const gp_Vec& n, double d) {
  const auto side = [&](const gp_Pnt& p) { return along(p, n) - d; };
  std::vector<ConvexFace> out;
  std::vector<gp_Pnt> cap;
  bool capIsAFace = false;
  for (const auto& f : faces) {
    std::vector<gp_Pnt> kept;
    const std::size_t k = f.polygon.size();
    bool allOn = true;
    for (std::size_t i = 0; i < k; ++i) {
      const gp_Pnt& p = f.polygon[i];
      const gp_Pnt& q = f.polygon[(i + 1) % k];
      const double sp = side(p), sq = side(q);
      allOn = allOn && std::abs(sp) <= kEps;
      if (sp <= kEps) {
        kept.push_back(p);
        if (sp >= -kEps) addUnique(cap, p);
      }
      if ((sp < -kEps && sq > kEps) || (sp > kEps && sq < -kEps)) {
        const double t = sp / (sp - sq);
        const gp_Pnt x(p.XYZ() + (q.XYZ() - p.XYZ()) * t);
        kept.push_back(x);
        addUnique(cap, x);
      }
    }
    if (allOn && f.normal.Dot(n) > 0) capIsAFace = true;  // the face is the cut itself
    if (kept.size() >= 3) out.push_back({f.normal, f.offset, kept});
  }
  if (!capIsAFace && cap.size() >= 3) {
    auto polygon = ordered(cap, n);
    if (polygon.size() >= 3) out.push_back({n, d, polygon});
  }
  return out;
}
}  // namespace

std::optional<ConvexSolid> convexSolid(const TopoDS_Shape& shape) {
  if (shape.IsNull()) return {};
  TopoDS_Shape solid;
  int solids = 0;
  for (TopExp_Explorer ex(shape, TopAbs_SOLID); ex.More(); ex.Next(), ++solids) solid = ex.Current();
  if (solids != 1) return {};
  ConvexSolid out;
  std::vector<gp_Pnt> vertices;
  for (TopExp_Explorer ex(solid, TopAbs_FACE); ex.More(); ex.Next()) {
    const TopoDS_Face face = TopoDS::Face(ex.Current());
    if (BRepAdaptor_Surface(face).GetType() != GeomAbs_Plane) return {};
    int wires = 0;
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) ++wires;
    if (wires != 1) return {};
    std::vector<gp_Pnt> polygon;
    for (BRepTools_WireExplorer we(BRepTools::OuterWire(face), face); we.More(); we.Next()) {
      if (BRepAdaptor_Curve(we.Current()).GetType() != GeomAbs_Line) return {};
      polygon.push_back(BRep_Tool::Pnt(we.CurrentVertex()));
    }
    if (polygon.size() < 3) return {};
    gp_Vec n = newell(polygon);
    if (n.Magnitude() < kEps) return {};
    n.Normalize();
    out.faces.push_back({n, along(polygon[0], n), polygon});
    for (const auto& p : polygon) addUnique(vertices, p);
  }
  if (out.faces.size() < 4) return {};
  // Outward: away from the centre of the vertices (inside a convex solid).
  gp_XYZ c(0, 0, 0);
  for (const auto& p : vertices) c += p.XYZ();
  c /= static_cast<double>(vertices.size());
  for (auto& f : out.faces) {
    if (along(gp_Pnt(c), f.normal) > f.offset) {
      f.normal.Reverse();
      f.offset = -f.offset;
    }
    for (const auto& p : f.polygon)
      if (std::abs(along(p, f.normal) - f.offset) > 1e-4) return {};  // not flat
    for (const auto& p : vertices)
      if (along(p, f.normal) > f.offset + 1e-4) return {};  // not convex
  }
  return out;
}

ConvexOverlap convexOverlap(const ConvexSolid& a, const ConvexSolid& b) {
  std::vector<ConvexFace> part = a.faces;
  for (const auto& f : b.faces) {
    part = clip(part, f.normal, f.offset);
    if (part.size() < 4) return {};
  }
  ConvexOverlap out;
  if (part.empty() || part.front().polygon.empty()) return out;
  const gp_XYZ o = part.front().polygon.front().XYZ();  // a local origin keeps the products small
  double volume = 0;
  for (const auto& f : part) {
    std::vector<gp_Pnt> local;
    local.reserve(f.polygon.size());
    for (const auto& p : f.polygon) local.emplace_back(p.XYZ() - o);
    const double area = newell(local).Magnitude() / 2;
    volume += along(local.front(), f.normal) * area / 3;
    for (const auto& p : f.polygon) addUnique(out.points, p);
  }
  out.volume = std::abs(volume);
  return out;
}

}  // namespace sbr::construction
