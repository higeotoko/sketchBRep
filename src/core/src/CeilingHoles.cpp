// Lane housefix1 (docs/lanes/houses2.md §6 11): the part of a hole in the floor that has no ceiling under it (SheetParts.h).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <vector>

#include <BRep_Tool.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Stair.h"

namespace sbr::doc {

namespace {

using Rect = std::array<double, 4>;  // x0, y0, x1, y1

constexpr double kToEdge = 130.0;  // a tread this near the hole's edge reaches it (half a wall and the stair's clearance)

std::string attributeOf(const Object& o, const char* name) {
  const auto it = o.attributes.find(name);
  return it == o.attributes.end() ? std::string() : it->second;
}

}  // namespace

std::vector<std::array<double, 4>> holeWithoutCeiling(const Document& document, const FloorHole& hole, double underside) {
  const Rect& h = hole.at;
  if (!hole.stair) return {h};
  // Over the treads that need the ceiling open: the shape in plan, by the lines its corners lie on (to the hole's edges
  // where they are near them).
  std::vector<TopoDS_Shape> needed;
  std::vector<double> xs{h[0], h[2]}, ys{h[1], h[3]};
  double arrives = -1e300, middle = 0.0;
  const auto toEdge = [](double v, double lo, double hi) { return v - lo < kToEdge ? lo : hi - v < kToEdge ? hi : v; };
  for (const Object& o : document.objects()) {
    if (attributeOf(o, "kind") != "stair" || o.shape.IsNull()) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid() || b.CornerMin().X() > h[2] - 1 || b.CornerMax().X() < h[0] + 1 || b.CornerMin().Y() > h[3] - 1 || b.CornerMax().Y() < h[1] + 1) continue;
    const auto stair = stairInWorld(document, o);
    if (!stair || stair->shape != "line") return {h};  // its steps are not known, or go round: as the hole is
    const double top = stair->base + stair->rise;
    if (top <= underside || stair->base > underside) continue;  // of another storey
    const std::string asked = attributeOf(o, "opening_headroom");
    const auto open = geom::stairOpening(*stair, underside, top, asked.empty() ? 2000.0 : std::atof(asked.c_str()));
    if (!open) continue;
    for (TopExp_Explorer e(open.value(), TopAbs_VERTEX); e.More(); e.Next()) {
      const gp_Pnt v = BRep_Tool::Pnt(TopoDS::Vertex(e.Current()));
      xs.push_back(toEdge(v.X(), h[0], h[2]));
      ys.push_back(toEdge(v.Y(), h[1], h[3]));
    }
    needed.push_back(open.value());
    arrives = std::max(arrives, top);
    middle = (underside + top) / 2;
  }
  if (needed.empty()) return {h};
  const auto tidy = [](std::vector<double>& v) {
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end(), [](double a, double b) { return b - a < 0.5; }), v.end());
  };
  // The floor over the hole, where the storey above has one: its boards and slabs near the level the stair comes up to.
  std::vector<std::pair<TopoDS_Shape, Bnd_Box>> floors;
  if (hole.given)
    for (const Object& o : document.objects()) {
      const std::string kind = attributeOf(o, "kind");
      if ((kind != "floor_sheathing" && kind != "slab") || o.shape.IsNull()) continue;
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid() || b.CornerMax().Z() < arrives - 400.0 || b.CornerMax().Z() > arrives + 50.0) continue;
      if (b.CornerMin().X() > h[2] - 1 || b.CornerMax().X() < h[0] + 1 || b.CornerMin().Y() > h[3] - 1 || b.CornerMax().Y() < h[1] + 1) continue;
      const TopoDS_Shape world = document.worldShape(o);
      const Bnd_Box exact = geom::exactBounds(world);
      if (kind == "slab")  // its edges over the hole part it
        for (TopExp_Explorer e(world, TopAbs_VERTEX); e.More(); e.Next()) {
          const Bnd_Box v = geom::exactBounds(e.Current());
          if (v.IsVoid()) continue;
          if (v.CornerMin().X() > h[0] && v.CornerMin().X() < h[2]) xs.push_back(v.CornerMin().X());
          if (v.CornerMin().Y() > h[1] && v.CornerMin().Y() < h[3]) ys.push_back(v.CornerMin().Y());
        }
      floors.push_back({world, exact});
    }
  tidy(xs), tidy(ys);
  const auto floorOver = [&](double x, double y) {
    if (!hole.given) return true;
    return std::any_of(floors.begin(), floors.end(), [&](const auto& f) {
      const gp_Pnt lo = f.second.CornerMin(), hi = f.second.CornerMax();
      if (x < lo.X() || x > hi.X() || y < lo.Y() || y > hi.Y()) return false;
      BRepClass3d_SolidClassifier at(f.first, gp_Pnt(x, y, (lo.Z() + hi.Z()) / 2), 1e-3);
      return at.State() == TopAbs_IN;
    });
  };
  const std::size_t nx = xs.size() - 1, ny = ys.size() - 1;
  std::vector<std::vector<char>> open(ny, std::vector<char>(nx, 0));
  for (std::size_t j = 0; j < ny; ++j)
    for (std::size_t i = 0; i < nx; ++i) {
      const double x = (xs[i] + xs[i + 1]) / 2, y = (ys[j] + ys[j + 1]) / 2;
      open[j][i] = !floorOver(x, y) || std::any_of(needed.begin(), needed.end(), [&](const TopoDS_Shape& shape) {
                     BRepClass3d_SolidClassifier at(shape, gp_Pnt(x, y, middle), 1e-3);
                     return at.State() == TopAbs_IN;
                   });
    }
  // Between two flights: open too (no strip of ceiling hangs in the well).
  const auto between = open;
  for (std::size_t j = 0; j < ny; ++j)
    for (std::size_t i = 0; i < nx; ++i) {
      if (between[j][i]) continue;
      bool left = false, right = false, low = false, high = false;
      for (std::size_t k = 0; k < i; ++k) left = left || between[j][k];
      for (std::size_t k = i + 1; k < nx; ++k) right = right || between[j][k];
      for (std::size_t k = 0; k < j; ++k) low = low || between[k][i];
      for (std::size_t k = j + 1; k < ny; ++k) high = high || between[k][i];
      open[j][i] = (left && right) || (low && high);
    }
  // As few rectangles: the runs along x, joined up y where they are the same.
  std::vector<Rect> out, going;
  for (std::size_t j = 0; j < ny; ++j) {
    std::vector<Rect> row, next;
    for (std::size_t i = 0; i < nx; ++i) {
      if (!open[j][i]) continue;
      if (!row.empty() && row.back()[2] == xs[i]) row.back()[2] = xs[i + 1];
      else row.push_back({xs[i], ys[j], xs[i + 1], ys[j + 1]});
    }
    for (Rect r : row) {
      const auto same = std::find_if(going.begin(), going.end(), [&](const Rect& g) { return g[0] == r[0] && g[2] == r[2]; });
      if (same != going.end()) {
        r[1] = (*same)[1];
        going.erase(same);
      }
      next.push_back(r);
    }
    out.insert(out.end(), going.begin(), going.end());
    going = std::move(next);
  }
  out.insert(out.end(), going.begin(), going.end());
  return out;
}

}  // namespace sbr::doc
