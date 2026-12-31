#include "sbr/FrameHole.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepTools_Modification.hxx>
#include <BRepTools_Modifier.hxx>
#include <BRep_Tool.hxx>
#include <Geom2d_Curve.hxx>
#include <Geom_Line.hxx>
#include <Geom_Plane.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopTools_DataMapOfShapeInteger.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Lin.hxx>

namespace sbr::draw {
namespace {
constexpr double kSame = 0.01;  // mm

// Some corners moved; every edge stays straight and every face flat, facing the same way.
class MovedCorners : public BRepTools_Modification {
 public:
  void move(const TopoDS_Vertex& v, const gp_Pnt& to) {
    if (at_.IsBound(v)) return;
    at_.Bind(v, static_cast<Standard_Integer>(to_.size()));
    to_.push_back(to);
  }
  bool moves(const TopoDS_Shape& v) const { return at_.IsBound(v); }
  gp_Pnt place(const TopoDS_Vertex& v) const { return moves(v) ? to_[at_.Find(v)] : BRep_Tool::Pnt(v); }

  Standard_Boolean NewSurface(const TopoDS_Face& f, Handle(Geom_Surface)& s, TopLoc_Location& l, Standard_Real& tolerance,
                              Standard_Boolean& turnWires, Standard_Boolean& turnFace) override {
    TopTools_IndexedMapOfShape corners;
    TopExp::MapShapes(f, TopAbs_VERTEX, corners);
    int first = 0;
    for (int i = 1; i <= corners.Extent() && !first; ++i)
      if (moves(corners(i))) first = i;
    if (!first) return Standard_False;
    // (The plane as the face has it, not turned with the face.)
    const TopoDS_Face plain = TopoDS::Face(f.Oriented(TopAbs_FORWARD));
    gp_Pln plane = BRepAdaptor_Surface(plain, Standard_False).Plane();
    plane.SetLocation(place(TopoDS::Vertex(corners(first))));
    // A side of the hole that is wider at one end: the plane through its corners as they are now.
    bool off = false;
    for (int i = 1; i <= corners.Extent(); ++i) off = off || plane.Distance(place(TopoDS::Vertex(corners(i)))) > kSame / 10;
    if (off) {
      const gp_Pnt a = place(TopoDS::Vertex(corners(first)));
      gp_Vec best;
      for (int i = 1; i <= corners.Extent(); ++i)
        for (int k = i + 1; k <= corners.Extent(); ++k) {
          const gp_Vec n = gp_Vec(a, place(TopoDS::Vertex(corners(i)))).Crossed(gp_Vec(a, place(TopoDS::Vertex(corners(k)))));
          if (n.Magnitude() > best.Magnitude()) best = n;
        }
      if (best.Magnitude() > 1.0) {
        if (best.Dot(gp_Vec(plane.Axis().Direction())) < 0) best.Reverse();
        const gp_Ax3 was = plane.Position();
        gp_Ax3 now(a, gp_Dir(best), was.XDirection());
        if (!was.Direct()) now.YReverse();
        plane = gp_Pln(now);
      }
    }
    s = new Geom_Plane(plane);
    l = TopLoc_Location();
    tolerance = BRep_Tool::Tolerance(f);
    turnWires = turnFace = Standard_False;
    return Standard_True;
  }
  Standard_Boolean NewCurve(const TopoDS_Edge& e, Handle(Geom_Curve)& c, TopLoc_Location& l, Standard_Real& tolerance) override {
    TopoDS_Vertex a, b;
    TopExp::Vertices(TopoDS::Edge(e.Oriented(TopAbs_FORWARD)), a, b);
    if (!moves(a) && !moves(b)) return Standard_False;
    c = new Geom_Line(place(a), gp_Dir(gp_Vec(place(a), place(b))));
    l = TopLoc_Location();
    tolerance = BRep_Tool::Tolerance(e);
    return Standard_True;
  }
  Standard_Boolean NewPoint(const TopoDS_Vertex& v, gp_Pnt& p, Standard_Real& tolerance) override {
    if (!moves(v)) return Standard_False;
    p = place(v), tolerance = BRep_Tool::Tolerance(v);
    return Standard_True;
  }
  Standard_Boolean NewCurve2d(const TopoDS_Edge&, const TopoDS_Face&, const TopoDS_Edge&, const TopoDS_Face&, Handle(Geom2d_Curve)&,
                              Standard_Real&) override {
    return Standard_False;  // flat faces need none
  }
  Standard_Boolean NewParameter(const TopoDS_Vertex& v, const TopoDS_Edge& e, Standard_Real& p, Standard_Real& tolerance) override {
    TopoDS_Vertex a, b;
    TopExp::Vertices(TopoDS::Edge(e.Oriented(TopAbs_FORWARD)), a, b);
    if (!moves(a) && !moves(b)) return Standard_False;
    p = v.IsSame(a) ? 0.0 : place(a).Distance(place(b));
    tolerance = BRep_Tool::Tolerance(v);
    return Standard_True;
  }
  GeomAbs_Shape Continuity(const TopoDS_Edge&, const TopoDS_Face&, const TopoDS_Face&, const TopoDS_Edge&, const TopoDS_Face&,
                           const TopoDS_Face&) override {
    return GeomAbs_C0;
  }

 private:
  TopTools_DataMapOfShapeInteger at_;
  std::vector<gp_Pnt> to_;
};

// Whether the stretch a-b (s, z) goes through the inside of the rectangle.
bool through(std::array<double, 2> a, std::array<double, 2> b, double s0, double s1, double z0, double z1) {
  double t0 = 0, t1 = 1;
  const double low[2] = {s0, z0}, high[2] = {s1, z1};
  for (int k = 0; k < 2; ++k) {
    const double d = b[k] - a[k];
    if (std::abs(d) < 1e-9) {
      if (a[k] <= low[k] || a[k] >= high[k]) return false;
      continue;
    }
    const double u = (low[k] - a[k]) / d, v = (high[k] - a[k]) / d;
    t0 = std::max(t0, std::min(u, v)), t1 = std::min(t1, std::max(u, v));
  }
  return t1 >= t0;
}
}  // namespace

TopoDS_Shape widened(const TopoDS_Shape& wall, const FrameHole& hole) {
  if (wall.IsNull() || hole.w < 1 || hole.h < 1) return {};
  try {
    const double s0 = -hole.w / 2, s1 = hole.w / 2, z0 = 0, z1 = hole.h;
    const auto flat = [&](const gp_Pnt& p) {
      const gp_Vec v(hole.foot, p);
      return std::array<double, 2>{v.Dot(hole.along), v.Z()};
    };
    TopTools_IndexedMapOfShape corners, edges, faces;
    TopExp::MapShapes(wall, TopAbs_VERTEX, corners);
    TopExp::MapShapes(wall, TopAbs_EDGE, edges);
    TopExp::MapShapes(wall, TopAbs_FACE, faces);
    Handle(MovedCorners) moved = new MovedCorners();
    int found = 0;
    for (int i = 1; i <= corners.Extent(); ++i) {
      const TopoDS_Vertex v = TopoDS::Vertex(corners(i));
      const gp_Pnt p = BRep_Tool::Pnt(v);
      const auto [s, z] = flat(p);
      const bool left = std::abs(s - s0) < kSame, right = std::abs(s - s1) < kSame, low = std::abs(z - z0) < kSame, high = std::abs(z - z1) < kSame;
      if (!(left || right) || !(low || high)) continue;
      ++found;
      const bool room = hole.room.Magnitude() > 0.5 && gp_Vec(hole.foot, p).Dot(hole.room) > hole.middle;
      const double side = room ? hole.roomSide : hole.side, up = high ? (room ? hole.roomHead : hole.head) : -(room ? hole.roomBelow : hole.below);
      moved->move(v, p.Translated(hole.along * (left ? -side : side) + gp_Vec(0, 0, up)));
    }
    if (found != 8) return {};
    for (int i = 1; i <= edges.Extent(); ++i) {
      const TopoDS_Edge e = TopoDS::Edge(edges(i));
      const TopoDS_Vertex a = TopExp::FirstVertex(e), b = TopExp::LastVertex(e);
      if (a.IsNull() || b.IsNull()) return {};
      const bool ma = moved->moves(a), mb = moved->moves(b);
      if (ma || mb) {
        if (BRepAdaptor_Curve(e).GetType() != GeomAbs_Line) return {};
        if (ma && mb) continue;
        // One end moves: only along the edge itself (the wall's foot beside a door).
        const gp_Vec before(BRep_Tool::Pnt(a), BRep_Tool::Pnt(b)), after(moved->place(a), moved->place(b));
        if (after.Magnitude() < 1.0 || before.Dot(after) <= 0 || before.Crossed(after).Magnitude() > kSame * before.Magnitude()) return {};
        continue;
      }
      if (through(flat(BRep_Tool::Pnt(a)), flat(BRep_Tool::Pnt(b)), s0 - hole.side, s1 + hole.side, z0 - hole.below, z1 + hole.head)) return {};
    }
    for (int i = 1; i <= faces.Extent(); ++i) {
      TopTools_IndexedMapOfShape its;
      TopExp::MapShapes(faces(i), TopAbs_VERTEX, its);
      bool touched = false;
      for (int k = 1; k <= its.Extent(); ++k) touched = touched || moved->moves(its(k));
      if (touched && BRepAdaptor_Surface(TopoDS::Face(faces(i)), Standard_False).GetType() != GeomAbs_Plane) return {};
    }
    BRepTools_Modifier modifier(wall, moved);
    return modifier.IsDone() ? modifier.ModifiedShape(wall) : TopoDS_Shape();
  } catch (const Standard_Failure&) {
    return {};
  }
}
}  // namespace sbr::draw
