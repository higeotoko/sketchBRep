// Lane drawfix2 (docs/453 §4.2 D-8〜D-11): how the plans, elevations and sections show the storeys: which storey a plan
// cut belongs to (its openings over and under the cut are drawn too), what of the storeys below a plan of an upper storey
// shows (a 下屋 seen from above, not cut), and the line where a roof runs into a wall in elevations.
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <string>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GCPnts_QuasiUniformDeflection.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Pln.hxx>
#include <nlohmann/json.hpp>

#include "DrawingInternal.h"
#include "KeptArguments.h"  // lane fuzz1
#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

namespace sbr::draw::detail {
namespace {
std::string kindOf(const doc::Object& o) {
  const auto k = o.attributes.find("kind");
  return k == o.attributes.end() ? std::string() : k->second;
}
}  // namespace

std::pair<double, double> storeyOfCut(const doc::Document& document, double cutZ, double depth) {
  double bottom = -std::numeric_limits<double>::infinity(), top = std::numeric_limits<double>::infinity();
  for (const doc::FloorLevel& l : document.settings().levels) {
    if (!doc::isFloorLevelName(l.name)) continue;
    if (l.elevation <= cutZ + 1e-6) bottom = std::max(bottom, l.elevation);
    else top = std::min(top, l.elevation);
  }
  // Lane refbuild1: the lowest storey takes in what is within 1 m under its floor level (the rooms and the openings of a floor
  // some steps down): a terrace window and the room there were left off the plans. An upper storey's floor is as it was: a
  // window high in the storey below is not its own.
  if (std::isfinite(bottom) && std::none_of(document.settings().levels.begin(), document.settings().levels.end(), [&](const doc::FloorLevel& l) {
        return doc::isFloorLevelName(l.name) && l.elevation < bottom - 1e-6; })) bottom -= 1000.0;
  if (!std::isfinite(bottom)) bottom = cutZ - (depth > 0 ? depth : 1500.0);
  if (!std::isfinite(top)) top = cutZ + 3000.0;
  return {bottom, top};
}

StoreyFloor storeyFloorOf(const doc::Document& document, double floorZ, double cutZ) {
  StoreyFloor out;
  out.floorZ = floorZ;
  // The storey's floor: the frame's floor boards and the slabs whose underside is within 400 under the floor level (as
  // docs/351 reads the floor a stair comes up to).
  for (const doc::Object& b : document.objects()) {
    const std::string k = kindOf(b);
    const bool boards = k == "floor_sheathing", slab = k == "slab";
    if ((!boards && !slab) || b.shape.IsNull()) continue;
    const Bnd_Box box = document.worldBounds(b);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    if (z0 < floorZ - 400.0 || z0 > floorZ + 50.0) continue;
    try {
      if (boards) {
        if (x1 - x0 < 1.0 || y1 - y0 < 1.0) continue;
        out.faces.push_back(BRepBuilderAPI_MakeFace(gp_Pln(gp_Pnt(0, 0, z0), gp::DZ()), x0, x1, y0, y1).Face());
        continue;
      }
      for (TopExp_Explorer e(document.worldShape(b), TopAbs_FACE); e.More(); e.Next()) {
        const TopoDS_Face face = TopoDS::Face(e.Current());
        BRepAdaptor_Surface surface(face);
        if (surface.GetType() != GeomAbs_Plane) continue;
        gp_Dir normal = surface.Plane().Axis().Direction();
        if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
        if (normal.Z() > -1 + 1e-6) continue;  // the downward faces
        out.faces.push_back(face);
      }
    } catch (const Standard_Failure&) {
      continue;
    }
  }
  // Without floors drawn: the box of the storey's own walls (standing on its floor, reaching the cut).
  if (out.faces.empty()) {
    Bnd_Box walls;
    for (const doc::Object& w : document.objects()) {
      if (kindOf(w) != "wall" || w.shape.IsNull() || !document.isVisible(w.id)) continue;
      const Bnd_Box box = document.worldBounds(w);
      if (box.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      box.Get(x0, y0, z0, x1, y1, z1);
      if (z0 >= floorZ - 1.0 && z0 < cutZ && z1 > cutZ) walls.Add(box);
    }
    if (!walls.IsVoid()) {
      double x0, y0, z0, x1, y1, z1;
      walls.Get(x0, y0, z0, x1, y1, z1);
      out.box = {x0, y0, x1, y1};
    }
  }
  return out;
}

bool StoreyFloor::covers(double x, double y) const {
  for (const TopoDS_Face& f : faces) {
    try {
      Bnd_Box b;
      BRepBndLib::Add(f, b);
      if (b.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      if (x < x0 - 1 || x > x1 + 1 || y < y0 - 1 || y > y1 + 1) continue;
      BRepClass_FaceClassifier inside(f, gp_Pnt(x, y, (z0 + z1) / 2), 1.0);
      if (inside.State() == TopAbs_IN || inside.State() == TopAbs_ON) return true;
    } catch (const Standard_Failure&) {
      continue;
    }
  }
  if (box) return x >= (*box)[0] - 1 && x <= (*box)[2] + 1 && y >= (*box)[1] - 1 && y <= (*box)[3] + 1;
  return false;
}

LowerStoreyPart lowerStoreyPart(const doc::Document& document, const doc::Object& o, const StoreyFloor& floor) {
  const std::string k = kindOf(o);
  if (k != "wall" && k != "roof") return LowerStoreyPart::AsBefore;
  const Bnd_Box box = document.worldBounds(o);
  if (box.IsVoid()) return LowerStoreyPart::AsBefore;
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  if (z0 >= floor.floorZ - 1.0) return LowerStoreyPart::AsBefore;  // the storey's own (or higher)
  if (k == "roof") {
    // its eaves under this floor: a roof of a storey below (a 下屋), seen from above whole. Lane bugfix1 (review 8): but
    // a roof lying over this storey's floor (one sheet from over the second storey down to the first storey's eaves) is
    // this storey's own too: cut as before. Read over its plan (the quarters both ways).
    if (!floor.faces.empty() || floor.box)
      for (const double fx : {0.25, 0.5, 0.75})
        for (const double fy : {0.25, 0.5, 0.75})
          if (floor.covers(x0 + (x1 - x0) * fx, y0 + (y1 - y0) * fy)) return LowerStoreyPart::AsBefore;
    return LowerStoreyPart::SeenFromAbove;
  }
  // A wall standing from under its storey's floor (the 土台, 180 under the 1FL of 例題N) is the storey's own: a wall of a
  // storey below stands a storey's height under this floor (1,000 at least).
  if (z0 >= floor.floorZ - 1000.0) return LowerStoreyPart::AsBefore;
  // Nothing tells where this storey's floor is (no floor boards, slabs nor walls of its own): the walls are as before (a
  // wall drawn through two storeys).
  if (floor.faces.empty() && !floor.box) return LowerStoreyPart::AsBefore;
  // A wall of a storey below reaching up past this floor (fitted up to a 下屋's roof): left out where this storey has no
  // floor over it. Read along its line (the middle and the quarters): a wall standing under this floor is kept (a wall
  // through two storeys, 吹抜け's walls).
  const double xs[] = {x0 + (x1 - x0) * 0.25, (x0 + x1) / 2, x0 + (x1 - x0) * 0.75};
  const double ys[] = {y0 + (y1 - y0) * 0.25, (y0 + y1) / 2, y0 + (y1 - y0) * 0.75};
  const bool alongX = x1 - x0 >= y1 - y0;
  int under = 0;
  for (int i = 0; i < 3; ++i)
    if (floor.covers(alongX ? xs[i] : (x0 + x1) / 2, alongX ? (y0 + y1) / 2 : ys[i])) ++under;
  return under == 0 ? LowerStoreyPart::LeftOut : LowerStoreyPart::AsBefore;
}

std::set<std::string> lowerStoreyWalls(const doc::Document& document, const ViewSpec& spec) {
  std::set<std::string> out;
  if (spec.kind != ViewKind::Plan) return out;
  const double cutZ = spec.frame.Location().Z();
  double floorZ = spec.wallsBelow;
  if (std::isnan(floorZ)) {
    bool below = false;
    for (const doc::FloorLevel& l : document.settings().levels) {
      if (!doc::isFloorLevelName(l.name) || l.elevation > cutZ + 1e-6) continue;
      if (!std::isnan(floorZ)) below = below || std::abs(l.elevation - floorZ) > 1000.0;
      if (std::isnan(floorZ) || l.elevation > floorZ) floorZ = l.elevation;
    }
    if (!below) return out;  // the lowest storey: nothing of a storey below (a frame's 1FL beside the 1FL is one storey)
  }
  const StoreyFloor floor = storeyFloorOf(document, floorZ, cutZ);
  for (const doc::Object& o : document.objects())
    if (kindOf(o) == "wall" && !o.shape.IsNull() && lowerStoreyPart(document, o, floor) == LowerStoreyPart::LeftOut) out.insert(o.id);
  return out;
}

std::set<std::string> wallsPastStorey(const doc::Document& document, double bottom, double top) {
  std::set<std::string> out;
  std::vector<const doc::Object*> tall;
  for (const doc::Object& o : document.objects()) {
    if (kindOf(o) != "wall" || o.shape.IsNull()) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    const double foot = box.CornerMin().Z();
    if (box.CornerMax().Z() > top + 1.0 && foot >= bottom - 1000.0 && foot < top - 1000.0) tall.push_back(&o);
  }
  if (tall.empty()) return out;
  const auto& levels = document.settings().levels;
  const bool over = std::any_of(levels.begin(), levels.end(),
                                [&](const doc::FloorLevel& l) { return doc::isFloorLevelName(l.name) && std::abs(l.elevation - top) < 1.0; });
  const StoreyFloor floor = over ? storeyFloorOf(document, top, top + 1100.0) : StoreyFloor{};
  for (const doc::Object* o : tall)
    if (!over || lowerStoreyPart(document, *o, floor) == LowerStoreyPart::LeftOut) out.insert(o->id);
  return out;
}

std::vector<std::pair<gp_Pnt, gp_Pnt>> roofWallMeetLines(const doc::Document& document, const gp_Dir& towardsViewer,
                                                         double deflection) {
  std::vector<std::pair<gp_Pnt, gp_Pnt>> out;
  std::vector<const doc::Object*> walls;
  for (const doc::Object& w : document.objects())
    if (kindOf(w) == "wall" && !w.shape.IsNull() && document.isVisible(w.id)) walls.push_back(&w);
  for (const doc::Object& r : document.objects()) {
    if (kindOf(r) != "roof" || r.shape.IsNull() || !document.isVisible(r.id)) continue;
    Bnd_Box roofBox = document.worldBounds(r);
    if (roofBox.IsVoid()) continue;
    double rx0, ry0, rz0, rx1, ry1, rz1;
    roofBox.Get(rx0, ry0, rz0, rx1, ry1, rz1);
    roofBox.Enlarge(1.0);
    TopoDS_Shape roof;
    try {
      roof = document.worldShape(r);
    } catch (const Standard_Failure&) {
      continue;
    }
    for (const doc::Object* w : walls) {
      const Bnd_Box wb = document.worldBounds(*w);
      if (wb.IsVoid() || wb.IsOut(roofBox)) continue;
      double wx0, wy0, wz0, wx1, wy1, wz1;
      wb.Get(wx0, wy0, wz0, wx1, wy1, wz1);
      if (wz1 < rz1 + 10.0) continue;  // only walls the roof runs into (standing higher than it): the storey above's
      try {
        const TopoDS_Shape wall = document.worldShape(*w);
        // The roof's upper faces (facing up) against the wall: where the roofing meets the wall's face.
        for (TopExp_Explorer f(roof, TopAbs_FACE); f.More(); f.Next()) {
          const TopoDS_Face face = TopoDS::Face(f.Current());
          BRepAdaptor_Surface surface(face);
          if (surface.GetType() != GeomAbs_Plane) continue;
          gp_Dir normal = surface.Plane().Axis().Direction();
          if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
          if (normal.Z() < 0.05) continue;
          BRepAlgoAPI_Section section(face, wall, Standard_False);
          section.SetNonDestructive(Standard_True);
          section.Build();
          if (!section.IsDone()) continue;
          for (TopExp_Explorer e(section.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
            const TopoDS_Edge edge = TopoDS::Edge(e.Current());
            BRepAdaptor_Curve c(edge);
            GCPnts_QuasiUniformDeflection points(c, std::max(deflection, 0.1));
            if (!points.IsDone() || points.NbPoints() < 2) continue;
            for (int i = 2; i <= points.NbPoints(); ++i) {
              const gp_Pnt a = points.Value(i - 1), b = points.Value(i);
              if (a.Distance(b) < 1.0) continue;
              // Seen from the viewer: just over the roofing, nothing of the building in front.
              const gp_Pnt mid((a.XYZ() + b.XYZ()) / 2 + gp_XYZ(0, 0, 2.0));
              if (!seenFromViewer(document, mid, towardsViewer, r.id, 1e7)) continue;
              out.emplace_back(a, b);
            }
          }
        }
      } catch (const Standard_Failure&) {
        continue;
      }
    }
  }
  return out;
}

void gridsOfStorey(View& view) {
  if (view.spec.kind != ViewKind::Plan || view.spec.window) return;
  std::array<double, 2> lo{1e300, 1e300}, hi{-1e300, -1e300};  // along X, along Y
  const auto add = [&](const gp_Pnt2d& p) {
    lo = {std::min(lo[0], p.X()), std::min(lo[1], p.Y())};
    hi = {std::max(hi[0], p.X()), std::max(hi[1], p.Y())};
  };
  bool cut = false;
  for (const Item& i : view.items) {
    if (i.kind == Item::Kind::Text || i.kind == Item::Kind::Image) continue;
    // What the plan cuts; on a 耐力壁配置図 its walls not counted too (thin lines); on a 断熱範囲図 the ranges.
    const bool own = i.pen == Pen::Cut || i.pen == Pen::Insulation;
    if (!own && !((!view.spec.bracingFloor.empty() || view.spec.insulation) && i.pen == Pen::Visible)) continue;
    cut = cut || own;
    for (const gp_Pnt2d& p : i.points) add(p);
  }
  if (!cut) return;
  for (int family = 0; family < 2; ++family) {
    const int axis = family == 1 ? 1 : 0;
    const auto past = [&](const GridMark& g) {
      if (!g.inPlan || g.family != family) return false;
      const double c = axis == 1 ? g.point.Y() : g.point.X();
      return c < lo[axis] - 300.0 || c > hi[axis] + 300.0;
    };
    const auto left = std::count_if(view.grids.begin(), view.grids.end(), [&](const GridMark& g) { return g.inPlan && g.family == family && !past(g); });
    const std::size_t all = view.grids.size();
    if (left >= 2) view.grids.erase(std::remove_if(view.grids.begin(), view.grids.end(), past), view.grids.end());
    // The other way's names stand off the lines' marked points, which may be on a line that is dropped (例題G's 2FL 天井伏図:
    // Y1..Y7 at X1, 5 m left of the storey): moved along their own lines to the storey's side.
    if (view.grids.size() == all) continue;
    for (GridMark& g : view.grids) {
      if (!g.inPlan || g.family == family) continue;
      const double run = axis == 1 ? g.direction.Y() : g.direction.X();
      if (std::abs(run) < 0.9) continue;
      const double c = axis == 1 ? g.point.Y() : g.point.X();
      g.point.Translate(gp_Vec2d(g.direction) * ((std::clamp(c, lo[axis], hi[axis]) - c) / run));
    }
  }
}

std::vector<std::pair<gp_Pnt, gp_Pnt>> partOverCutLines(const TopoDS_Shape& shape, double cutZ) {
  std::vector<std::pair<gp_Pnt, gp_Pnt>> out;
  try {
    Bnd_Box b;
    BRepBndLib::Add(shape, b);
    if (b.IsVoid()) return out;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    if (z1 <= cutZ + 1.0) return out;
    const TopoDS_Shape above =
        BRepPrimAPI_MakeBox(gp_Pnt(x0 - 10, y0 - 10, cutZ), gp_Pnt(x1 + 10, y1 + 10, z1 + 10)).Shape();
    KeptArguments<BRepAlgoAPI_Common> common(shape, above);
    if (!common.IsDone()) return out;
    for (TopExp_Explorer e(common.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
      BRepAdaptor_Curve c(TopoDS::Edge(e.Current()));
      GCPnts_QuasiUniformDeflection points(c, 1.0);
      if (!points.IsDone() || points.NbPoints() < 2) continue;
      for (int i = 2; i <= points.NbPoints(); ++i) {
        const gp_Pnt p = points.Value(i - 1), q = points.Value(i);
        // The cut's own face (z = cutZ) is the break line's side: drawn already.
        if (std::abs(p.Z() - cutZ) < 0.5 && std::abs(q.Z() - cutZ) < 0.5) continue;
        if (std::hypot(p.X() - q.X(), p.Y() - q.Y()) < 1.0) continue;  // upright: a point seen from above
        out.emplace_back(p, q);
      }
    }
  } catch (const Standard_Failure&) {
  }
  return out;
}

}  // namespace sbr::draw::detail
