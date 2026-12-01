#include "sbr/geom/RoofJoin.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <optional>
#include <string>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <gp_Vec.hxx>

#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"

namespace sbr::geom {
namespace {

using R = Result<RoofJoin>;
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

// Upright over a plan outline, from z0 to z1.
std::optional<TopoDS_Shape> upright(const Poly& p, double z0, double z1) {
  if (p.size() < 3) return std::nullopt;
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& q : p) polygon.Add(gp_Pnt(q.X(), q.Y(), z0));
  polygon.Close();
  if (!polygon.IsDone()) return std::nullopt;
  BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
  if (!face.IsDone()) return std::nullopt;
  BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, 0, z1 - z0));
  if (!prism.IsDone()) return std::nullopt;
  return prism.Shape();
}

// In plan (a roof far under another still lies inside the building that roof covers).
bool boxesMeet(const Bnd_Box& a, const Bnd_Box& b) {
  if (a.IsVoid() || b.IsVoid()) return false;
  return a.CornerMin().X() <= b.CornerMax().X() && b.CornerMin().X() <= a.CornerMax().X() && a.CornerMin().Y() <= b.CornerMax().Y() &&
         b.CornerMin().Y() <= a.CornerMax().Y();
}

// The inside of the building a roof covers: within its outline (without its holes), from `low`
// up to its underside. Nothing when the outline cannot be read.
Result<TopoDS_Shape> inside(const RoofSpec& spec, double low, double high) {
  using S = Result<TopoDS_Shape>;
  const auto walls = upright(cleaned(spec.outline), low, high);
  if (!walls) return S::failure("A roof's outline could not be read");
  RoofSpec plain = spec;
  plain.holes.clear();
  const auto above = roofSpaceAbove(plain, high - low + 100000.0);
  if (!above) return S::failure(above.error());
  std::vector<TopoDS_Shape> shapes{*walls, above.value()};
  for (const auto& hole : spec.holes)
    if (const auto standing = upright(cleaned(hole), low - 100.0, high + 100.0)) shapes.push_back(*standing);
  return booleanCombine(BooleanOp::Subtract, shapes);
}

}  // namespace

Result<RoofJoin> joinRoofs(const std::vector<RoofSpec>& specs) {
  const std::size_t n = specs.size();
  RoofJoin out;
  std::vector<Bnd_Box> boxes;
  std::vector<double> volumes;
  double low = 1e300, high = -1e300;
  for (const RoofSpec& spec : specs) {
    const auto made = makeRoof(spec);
    if (!made) return R::failure(made.error());
    out.roofs.push_back(made->solid);
    boxes.push_back(exactBounds(made->solid));
    volumes.push_back(volume(made->solid));
    low = std::min(low, boxes.back().CornerMin().Z());
    high = std::max(high, boxes.back().CornerMax().Z());
  }
  out.changed.assign(n, false);
  if (n < 2) return out;
  const std::vector<TopoDS_Shape> whole = out.roofs;
  try {
    // The higher roof first: where two slabs pass through each other, that stretch is its own.
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), std::size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return boxes[a].CornerMax().Z() > boxes[b].CornerMax().Z() + 1e-6; });
    std::vector<bool> done(n, false);
    std::vector<std::optional<TopoDS_Shape>> insides(n);
    for (const std::size_t x : order) {
      std::vector<TopoDS_Shape> shapes{whole[x]};
      for (std::size_t p = 0; p < n; ++p) {
        if (p == x || !boxesMeet(boxes[x], boxes[p])) continue;
        // The building under the other roof (nothing where that roof bears on next to nothing).
        if (!insides[p]) {
          const auto space = inside(specs[p], low - 1000.0, high + 1000.0);
          insides[p] = space ? space.value() : TopoDS_Shape();
        }
        if (!insides[p]->IsNull()) shapes.push_back(*insides[p]);
        // Where the slabs pass through each other: the higher roof's (as it is now).
        if (done[p]) shapes.push_back(out.roofs[p]);
      }
      done[x] = true;
      if (shapes.size() < 2) continue;
      const auto kept = booleanCombine(BooleanOp::Subtract, shapes);
      if (!kept) {
        if (kept.error().find("empty") != std::string::npos)
          return R::failure("A roof lies wholly inside the building under another roof: nothing of it would be left");
        return R::failure("Roofs could not be joined: " + kept.error());
      }
      if (std::abs(volume(kept.value()) - volumes[x]) <= 1e-9 * volumes[x]) continue;  // it runs into none of them
      out.roofs[x] = kept.value();
      out.changed[x] = true;
    }
  } catch (const Standard_Failure&) {
    return R::failure("Roofs could not be joined");
  }
  return out;
}

}  // namespace sbr::geom
