#include "FlatSolid.h"

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <algorithm>
#include <cmath>
#include <utility>

namespace sbr::construction {
namespace {
constexpr double kFlat = 1e-4;  // mm: a vertex on its face's plane; an edge's and a vertex's tolerance
// Twice the area of a loop, as a vector.
gp_Vec doubleArea(const std::vector<gp_Pnt>& loop) {
  gp_Vec n(0, 0, 0);
  for (std::size_t i = 1; i + 1 < loop.size(); ++i) n += gp_Vec(loop[0], loop[i]).Crossed(gp_Vec(loop[0], loop[i + 1]));
  return n;
}
double toSegment(const gp_Pnt& p, const gp_Pnt& a, const gp_Pnt& b) {
  const gp_Vec ab(a, b), ap(a, p);
  const double l2 = ab.SquareMagnitude();
  const double t = l2 > 0 ? std::clamp(ap.Dot(ab) / l2, 0.0, 1.0) : 0;
  return p.Distance(a.Translated(ab * t));
}
}  // namespace

std::optional<FlatSolids> FlatSolids::of(const TopoDS_Shape& shape) {
  if (shape.IsNull()) return {};
  FlatSolids out;
  int faces = 0;
  try {
    for (TopExp_Explorer ex(shape, TopAbs_SOLID); ex.More(); ex.Next()) {
      Solid solid;
      std::fill(solid.lo, solid.lo + 3, 1e300);
      std::fill(solid.hi, solid.hi + 3, -1e300);
      gp_Vec closed(0, 0, 0);
      double volume = 0, skin = 0;
      std::optional<gp_Pnt> origin;
      for (TopExp_Explorer fx(ex.Current(), TopAbs_FACE); fx.More(); fx.Next(), ++faces) {
        const TopoDS_Face face = TopoDS::Face(fx.Current());
        if (face.Orientation() != TopAbs_FORWARD && face.Orientation() != TopAbs_REVERSED) return {};
        const BRepAdaptor_Surface surface(face);
        if (surface.GetType() != GeomAbs_Plane) return {};
        const gp_Pln plane = surface.Plane();
        Face f;
        f.normal = gp_Vec(plane.Position().XDirection()).Crossed(gp_Vec(plane.Position().YDirection()));
        if (face.Orientation() == TopAbs_REVERSED) f.normal.Reverse();
        const TopoDS_Wire outer = BRepTools::OuterWire(face);
        for (TopExp_Explorer wx(face, TopAbs_WIRE); wx.More(); wx.Next()) {
          const TopoDS_Wire wire = TopoDS::Wire(wx.Current());
          int edges = 0;
          for (TopExp_Explorer e(wire, TopAbs_EDGE); e.More(); e.Next()) ++edges;
          std::vector<gp_Pnt> loop;
          for (BRepTools_WireExplorer we(wire, face); we.More(); we.Next()) {
            if (BRep_Tool::Degenerated(we.Current()) || BRepAdaptor_Curve(we.Current()).GetType() != GeomAbs_Line ||
                BRep_Tool::Tolerance(we.Current()) > kFlat || BRep_Tool::Tolerance(we.CurrentVertex()) > kFlat)
              return {};
            loop.push_back(BRep_Tool::Pnt(we.CurrentVertex()));
          }
          if (loop.size() < 3 || static_cast<int>(loop.size()) != edges) return {};
          const bool isOuter = wire.IsSame(outer);
          if ((doubleArea(loop).Dot(f.normal) > 0) != isOuter) std::reverse(loop.begin(), loop.end());
          if (isOuter)
            f.loops.insert(f.loops.begin(), std::move(loop));
          else
            f.loops.push_back(std::move(loop));
        }
        if (f.loops.empty()) return {};
        if (!origin) origin = f.loops[0][0];
        f.offset = gp_Vec(f.loops[0][0].XYZ()).Dot(f.normal);
        for (const auto& loop : f.loops) {
          for (const gp_Pnt& p : loop) {
            if (std::abs(gp_Vec(p.XYZ()).Dot(f.normal) - f.offset) > kFlat) return {};
            for (int k = 0; k < 3; ++k) {
              solid.lo[k] = std::min(solid.lo[k], p.Coord(k + 1));
              solid.hi[k] = std::max(solid.hi[k], p.Coord(k + 1));
            }
          }
          const gp_Vec area = doubleArea(loop);
          closed += area;
          skin += area.Magnitude();
          volume += area.Dot(gp_Vec(*origin, loop[0]));
        }
        solid.faces.push_back(std::move(f));
      }
      if (solid.faces.size() < 4 || volume <= 0 || closed.Magnitude() > 1e-6 * skin) return {};
      out.solids_.push_back(std::move(solid));
    }
    int all = 0;
    for (TopExp_Explorer fx(shape, TopAbs_FACE); fx.More(); fx.Next()) ++all;
    if (out.solids_.empty() || all != faces) return {};
  } catch (const Standard_Failure&) {
    return {};
  }
  return out;
}

double FlatSolids::toFace(const Face& f, const gp_Pnt& p) {
  const double off = gp_Vec(p.XYZ()).Dot(f.normal) - f.offset;
  // Over the face? In the plane seen along the normal's largest axis (a loop keeps its inside there).
  const double ax = std::abs(f.normal.X()), ay = std::abs(f.normal.Y()), az = std::abs(f.normal.Z());
  const int drop = az >= ax && az >= ay ? 3 : ay >= ax ? 2 : 1, u = drop == 1 ? 2 : 1, v = drop == 3 ? 2 : 3;
  const gp_Pnt on = p.Translated(f.normal * -off);
  const double x = on.Coord(u), y = on.Coord(v);
  bool over = false;
  for (const auto& loop : f.loops)
    for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++) {
      const double xi = loop[i].Coord(u), yi = loop[i].Coord(v), xj = loop[j].Coord(u), yj = loop[j].Coord(v);
      if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) over = !over;
    }
  if (over) return std::abs(off);
  double best = 1e300;
  for (const auto& loop : f.loops)
    for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++) best = std::min(best, toSegment(p, loop[j], loop[i]));
  return best;
}
double FlatSolids::toSolid(const Solid& s, const gp_Pnt& p) {
  double best = 1e300;
  for (const Face& f : s.faces)
    if (std::abs(gp_Vec(p.XYZ()).Dot(f.normal) - f.offset) < best) best = std::min(best, toFace(f, p));
  return best;
}
double FlatSolids::toSkin(const gp_Pnt& p) const {
  double best = 1e300;
  for (const Solid& s : solids_) best = std::min(best, toSolid(s, p));
  return best;
}
bool FlatSolids::clearOf(const FlatSolids& other, double gap) const {
  // How far a shape reaches along a direction: from, to.
  const auto reach = [](const FlatSolids& of, const gp_Vec& n) {
    double lo = 1e300, hi = -1e300;
    for (const Solid& s : of.solids_)
      for (const Face& f : s.faces)
        for (const gp_Pnt& p : f.loops[0]) {
          const double at = gp_Vec(p.XYZ()).Dot(n);
          lo = std::min(lo, at), hi = std::max(hi, at);
        }
    return std::make_pair(lo, hi);
  };
  for (const FlatSolids* one : {this, &other})
    for (const Solid& s : one->solids_)
      for (const Face& f : s.faces) {
        const auto [a, b] = reach(*this, f.normal);
        const auto [c, d] = reach(other, f.normal);
        if (c - b > gap + kUnsure || a - d > gap + kUnsure) return true;
      }
  return false;
}
std::optional<bool> FlatSolids::within(const gp_Pnt& p, double tol) const {
  bool unsure = false;
  for (const Solid& s : solids_) {
    bool away = false;
    for (int k = 0; k < 3; ++k)
      away = away || p.Coord(k + 1) < s.lo[k] - tol - kUnsure || p.Coord(k + 1) > s.hi[k] + tol + kUnsure;
    if (away) continue;
    const double skin = toSolid(s, p);
    if (skin < tol - kUnsure) return true;
    if (skin <= tol + kUnsure) {
      unsure = true;
      continue;
    }
    // Clear of the skin: inside when the faces close round the point (the sum of the solid angles they are seen under).
    double turns = 0;
    for (const Face& f : s.faces) {
      // In a face's plane, beside it: seen edge on, nothing of it (and its triangles' signs would be a toss of the coin). Its own
      // corners may be off the plane by kFlat, each triangle then tilted its own way (lane codereview19).
      if (std::abs(gp_Vec(p.XYZ()).Dot(f.normal) - f.offset) < 4 * kFlat) continue;
      for (const auto& loop : f.loops) {
        const gp_Vec a(p, loop[0]);
        const double la = a.Magnitude();
        for (std::size_t i = 1; i + 1 < loop.size(); ++i) {
          const gp_Vec b(p, loop[i]), c(p, loop[i + 1]);
          const double lb = b.Magnitude(), lc = c.Magnitude();
          turns += 2 * std::atan2(a.Dot(b.Crossed(c)), la * lb * lc + a.Dot(b) * lc + b.Dot(c) * la + c.Dot(a) * lb);
        }
      }
    }
    turns /= 4 * 3.14159265358979323846;
    if (std::abs(turns - 1) < 0.01) return true;
    if (std::abs(turns) > 0.01) unsure = true;
  }
  if (unsure) return {};
  return false;
}
}  // namespace sbr::construction
