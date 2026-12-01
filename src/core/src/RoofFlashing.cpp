#include "sbr/geom/RoofFlashing.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <vector>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <BRep_Tool.hxx>
#include <gp_Pln.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"

namespace sbr::geom {
namespace {

using R = Result<RoofFlashing>;
using Poly = std::vector<gp_Pnt>;

Poly cleaned(const Poly& in) {
  Poly out;
  for (const gp_Pnt& p : in) {
    const gp_Pnt flat(p.X(), p.Y(), 0);
    if (out.empty() || out.back().Distance(flat) > 0.01) out.push_back(flat);
  }
  if (out.size() > 1 && out.front().Distance(out.back()) <= 0.01) out.pop_back();
  return out;
}

double signedArea(const Poly& p) {
  double twice = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const gp_Pnt& a = p[i];
    const gp_Pnt& b = p[(i + 1) % p.size()];
    twice += a.X() * b.Y() - b.X() * a.Y();
  }
  return twice / 2.0;
}

// A side of the roof against a wall: from a to b in plan, the roof on the side `in` points to.
struct Side {
  gp_Pnt a, b;
  gp_Vec along, in;  // unit, in plan
  double length = 0.0;
  bool wallBefore = false, wallAfter = false;  // the sides before a / after b are against walls too
};

// The sides of one loop named in `walls` (all of them when `all`). `roofInside`: the roof lies
// inside the loop (its outline) or outside it (a hole).
void sidesOf(const Poly& loop, const std::set<int>& walls, bool all, bool roofInside, std::vector<Side>& out) {
  const int n = static_cast<int>(loop.size());
  if (n < 3) return;
  const bool ccw = signedArea(loop) > 0.0;
  const auto isWall = [&](int i) { return all || walls.count(((i % n) + n) % n) > 0; };
  for (int i = 0; i < n; ++i) {
    if (!isWall(i)) continue;
    Side side;
    side.a = loop[i];
    side.b = loop[(i + 1) % n];
    const gp_Vec ab(side.a, side.b);
    side.length = ab.Magnitude();
    if (side.length < 1.0) continue;
    side.along = ab / side.length;
    const gp_Vec left(-side.along.Y(), side.along.X(), 0);  // the inside of a loop drawn anticlockwise
    side.in = (ccw == roofInside) ? left : -left;
    side.wallBefore = isWall(i - 1);
    side.wallAfter = isWall(i + 1);
    out.push_back(side);
  }
}

// Upright over a strip beside the side: `before` / `after` beyond its ends, from `out` outside
// its line to `in` inside it.
std::optional<TopoDS_Shape> strip(const Side& s, double before, double after, double out, double in, double z0, double z1) {
  const gp_Pnt a = s.a.Translated(-before * s.along), b = s.b.Translated(after * s.along);
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& p : {a.Translated(-out * s.in), b.Translated(-out * s.in), b.Translated(in * s.in), a.Translated(in * s.in)})
    polygon.Add(gp_Pnt(p.X(), p.Y(), z0));
  polygon.Close();
  if (!polygon.IsDone()) return std::nullopt;
  BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
  if (!face.IsDone()) return std::nullopt;
  BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, 0, z1 - z0));
  if (!prism.IsDone()) return std::nullopt;
  return prism.Shape();
}

TopoDS_Shape raised(const TopoDS_Shape& shape, double dz) {
  gp_Trsf up;
  up.SetTranslation(gp_Vec(0, 0, dz));
  return BRepBuilderAPI_Transform(shape, up, Standard_True).Shape();
}

// The roof's upper edge along its upright faces at the side, within the side's ends: its true
// length, and how much of it is level.
void upperEdge(const TopoDS_Shape& roof, const Side& s, double& length, double& level) {
  for (TopExp_Explorer faces(roof, TopAbs_FACE); faces.More(); faces.Next()) {
    const TopoDS_Face face = TopoDS::Face(faces.Current());
    const BRepAdaptor_Surface surface(face);
    if (surface.GetType() != GeomAbs_Plane) continue;
    const gp_Pln plane = surface.Plane();
    const gp_Dir normal = plane.Axis().Direction();
    if (std::abs(normal.Z()) > 1e-6 || std::abs(gp_Vec(normal).Dot(s.along)) > 1e-6) continue;
    if (plane.Distance(s.a) > 0.05) continue;
    for (TopExp_Explorer edges(face, TopAbs_EDGE); edges.More(); edges.Next()) {
      TopoDS_Vertex v0, v1;
      TopExp::Vertices(TopoDS::Edge(edges.Current()), v0, v1);
      if (v0.IsNull() || v1.IsNull()) continue;
      const gp_Pnt p = BRep_Tool::Pnt(v0), q = BRep_Tool::Pnt(v1);
      const double t0 = gp_Vec(s.a, p).Dot(s.along), t1 = gp_Vec(s.a, q).Dot(s.along);
      if (std::abs(t1 - t0) < 1e-6) continue;  // upright
      // The upper edge of the face: just above its middle there is no face.
      const gp_Pnt above((p.X() + q.X()) / 2, (p.Y() + q.Y()) / 2, (p.Z() + q.Z()) / 2 + 0.5);
      if (BRepClass_FaceClassifier(face, above, 1e-3).State() != TopAbs_OUT) continue;
      const double low = std::max(0.0, std::min(t0, t1)), high = std::min(s.length, std::max(t0, t1));
      if (high - low < 1e-6) continue;
      const double part = p.Distance(q) * (high - low) / std::abs(t1 - t0);
      length += part;
      if (std::abs(p.Z() - q.Z()) < 1e-6 * std::max(1.0, p.Distance(q))) level += part;
    }
  }
}

}  // namespace

Result<RoofFlashing> makeRoofFlashing(const RoofSpec& spec, const TopoDS_Shape& roof, const RoofFlashingSpec& f) {
  if (!(f.rise >= 10.0 && f.rise <= 1000.0)) return R::failure("The flashing's upstand must be between 10 and 1000 mm");
  if (!(f.width >= 10.0 && f.width <= 1000.0)) return R::failure("The flashing's width on the roof must be between 10 and 1000 mm");
  if (!(f.sheet >= 0.5 && f.sheet <= 20.0) || !(spec.thickness > 0.0)) return R::failure("The flashing's sheet thickness is not usable");
  if (roof.IsNull()) return R::failure("The roof has no shape");
  std::vector<Side> sides;
  sidesOf(cleaned(spec.outline), std::set<int>(spec.wallSides.begin(), spec.wallSides.end()), false, true, sides);
  for (const auto& hole : spec.holes) sidesOf(cleaned(hole), {}, true, false, sides);
  if (sides.empty()) return R::failure("The roof has no side against a wall: there is nowhere to put a flashing");
  RoofFlashing out;
  for (const Side& s : sides) {
    double length = 0.0, level = 0.0;
    upperEdge(roof, s, length, level);
    if (length < 1.0) continue;
    out.length += length;
    out.levelLength += level;
    ++out.sides;
  }
  out.slopingLength = out.length - out.levelLength;
  if (out.sides == 0) return R::failure("Nothing of the roof is left at its sides against walls: there is nowhere to put a flashing");
  try {
    const Bnd_Box box = exactBounds(roof);
    const double z0 = box.CornerMin().Z() - 1000.0, z1 = box.CornerMax().Z() + 1000.0;
    // What of the roof lies under the strip on it, and under the upstand.
    std::vector<TopoDS_Shape> covers, uprights;
    for (const Side& s : sides) {
      const auto cover = strip(s, s.wallBefore ? f.width : 0.0, s.wallAfter ? f.width : 0.0, 5.0, f.width, z0, z1);
      const auto upright = strip(s, s.wallBefore ? f.sheet : 0.0, s.wallAfter ? f.sheet : 0.0, 5.0, f.sheet, z0, z1);
      if (!cover || !upright) return R::failure("The flashing could not be made");
      covers.push_back(*cover);
      uprights.push_back(*upright);
    }
    const auto band = covers.size() > 1 ? booleanCombine(BooleanOp::Union, covers) : Result<TopoDS_Shape>(covers.front());
    const auto wallBand = uprights.size() > 1 ? booleanCombine(BooleanOp::Union, uprights) : Result<TopoDS_Shape>(uprights.front());
    if (!band || !wallBand) return R::failure("The flashing could not be made");
    const auto under = booleanCombine(BooleanOp::Intersect, {roof, band.value()});
    if (!under) return R::failure("Nothing of the roof is left at its sides against walls: there is nowhere to put a flashing");
    const auto atWall = booleanCombine(BooleanOp::Intersect, {under.value(), wallBand.value()});
    if (!atWall) return R::failure("The flashing could not be made: " + atWall.error());
    // The same pieces lifted: the strip by the sheet, the upstand in steps that overlap up to its height.
    std::vector<TopoDS_Shape> lifted{raised(under.value(), f.sheet)};
    const int steps = std::max(1, static_cast<int>(std::ceil(f.rise / (0.8 * spec.thickness))));
    if (steps > 60) return R::failure("The flashing's upstand is too high for a roof this thin");
    for (int k = 1; k <= steps; ++k) lifted.push_back(raised(atWall.value(), f.rise * k / steps));
    const auto all = booleanCombine(BooleanOp::Union, lifted);
    if (!all) return R::failure("The flashing could not be made: " + all.error());
    const auto sheet = booleanCombine(BooleanOp::Subtract, {all.value(), under.value()});
    if (!sheet) return R::failure("The flashing could not be made: " + sheet.error());
    out.solid = sheet.value();
  } catch (const Standard_Failure&) {
    return R::failure("The flashing could not be made");
  }
  return out;
}

}  // namespace sbr::geom
