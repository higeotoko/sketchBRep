#include "sbr/geom/RoofCut.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Vec.hxx>

#include "sbr/geom/Operations.h"

namespace sbr::geom {
namespace {

using Poly = std::vector<gp_Pnt>;
using R = Result<RoofCutPieces>;

const double kOnLine = 0.05;  // mm: a point this near a side's line lies on it

// Without repeated points, flat (as the roof reads its outline).
Poly cleaned(const Poly& in) {
  Poly out;
  for (const gp_Pnt& p : in) {
    const gp_Pnt flat(p.X(), p.Y(), 0);
    if (out.empty() || out.back().Distance(flat) > 0.01) out.push_back(flat);
  }
  if (out.size() > 1 && out.front().Distance(out.back()) <= 0.01) out.pop_back();
  return out;
}

double twiceArea(const Poly& p) {
  double a = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const gp_Pnt &u = p[i], &v = p[(i + 1) % p.size()];
    a += u.X() * v.Y() - v.X() * u.Y();
  }
  return a;
}

double around(const Poly& p) {
  double d = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) d += p[i].Distance(p[(i + 1) % p.size()]);
  return d;
}

// The plan as a slice 1 mm thick (z 0 to 1): solids cut each other more surely than faces do.
std::optional<TopoDS_Shape> slice(Poly p) {
  if (p.size() < 3) return std::nullopt;
  if (twiceArea(p) < 0) std::reverse(p.begin(), p.end());
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& q : p) polygon.Add(q);
  polygon.Close();
  if (!polygon.IsDone()) return std::nullopt;
  BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
  if (!face.IsDone()) return std::nullopt;
  BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, 0, 1));
  if (!prism.IsDone()) return std::nullopt;
  return prism.Shape();
}

struct Loop {
  Poly p;
  std::vector<Poly> holes;  // what stands free inside it
};

// The undersides (at z 0) of what is left of the slice.
std::vector<Loop> undersides(const TopoDS_Shape& left) {
  std::vector<Loop> out;
  for (TopExp_Explorer f(left, TopAbs_FACE); f.More(); f.Next()) {
    const TopoDS_Face face = TopoDS::Face(f.Current());
    BRepAdaptor_Surface surface(face);
    if (surface.GetType() != GeomAbs_Plane) continue;
    if (std::abs(surface.Plane().Axis().Direction().Z()) < 0.999 || std::abs(surface.Plane().Location().Z()) > 0.5) continue;
    Loop loop;
    const TopoDS_Wire outer = BRepTools::OuterWire(face);
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
      const TopoDS_Wire wire = TopoDS::Wire(w.Current());
      Poly ring;
      for (BRepTools_WireExplorer e(wire, face); e.More(); e.Next()) {
        const gp_Pnt at = BRep_Tool::Pnt(e.CurrentVertex());
        ring.emplace_back(at.X(), at.Y(), 0.0);
      }
      ring = cleaned(ring);
      if (wire.IsSame(outer)) loop.p = ring;
      else if (ring.size() >= 3) loop.holes.push_back(ring);
    }
    if (loop.p.size() >= 3) out.push_back(std::move(loop));
  }
  return out;
}

// The side of the roof (as drawn) the stretch a -> b lies on, running the same way; -1: none
// (made by the cut).
int sideUnder(const Poly& roof, const gp_Pnt& a, const gp_Pnt& b) {
  const std::size_t n = roof.size();
  const gp_Pnt mid((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, 0);
  for (std::size_t s = 0; s < n; ++s) {
    const gp_Pnt &p = roof[s], &q = roof[(s + 1) % n];
    const double length = p.Distance(q);
    if (length < 1e-6) continue;
    const gp_Vec d = gp_Vec(p, q) / length, across(-d.Y(), d.X(), 0);
    if (std::abs(gp_Vec(p, a).Dot(across)) > kOnLine || std::abs(gp_Vec(p, b).Dot(across)) > kOnLine) continue;
    if (gp_Vec(a, b).Dot(d) <= 0) continue;
    const double t = gp_Vec(p, mid).Dot(d);
    if (t < -kOnLine || t > length + kOnLine) continue;
    return static_cast<int>(s);
  }
  return -1;
}

// A shed roof's low side (the side facing the fall most; of several, the one furthest that
// way: as the roof chooses it) and how far out it lies along its own outward direction.
struct Low {
  gp_Vec outward;
  double reach = 0.0;
};

std::optional<Low> lowSide(Poly p, const gp_Vec& fall) {
  if (fall.Magnitude() < 1e-9 || p.size() < 3) return std::nullopt;
  if (twiceArea(p) < 0) std::reverse(p.begin(), p.end());
  const gp_Vec to = fall.Normalized();
  const std::size_t n = p.size();
  double facing = -1e300, reach = -1e300;
  std::size_t low = 0;
  auto outwardOf = [&](std::size_t i) {
    const gp_Vec d = gp_Vec(p[i], p[(i + 1) % n]).Normalized();
    return gp_Vec(d.Y(), -d.X(), 0);
  };
  for (std::size_t i = 0; i < n; ++i) {
    const double f = outwardOf(i).Dot(to), r = gp_Vec(p[i].XYZ()).Dot(to);
    if (f > facing + 1e-9 || (f > facing - 1e-9 && r > reach + 1e-6)) facing = f, reach = r, low = i;
  }
  Low out;
  out.outward = outwardOf(low);
  out.reach = gp_Vec(p[low].XYZ()).Dot(out.outward);
  return out;
}

bool has(const std::vector<int>& values, int v) { return std::find(values.begin(), values.end(), v) != values.end(); }

}  // namespace

Result<RoofCutPieces> cutRoofOutline(const RoofSpec& spec, const std::vector<std::vector<gp_Pnt>>& regions) {
  const Poly roof = cleaned(spec.outline);
  if (roof.size() < 3 || std::abs(twiceArea(roof)) < 2.0) return R::failure("The roof outline encloses nothing");
  const auto whole = slice(roof);
  if (!whole) return R::failure("The roof outline could not be read");
  std::vector<TopoDS_Shape> shapes{*whole};
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const gp_Pnt& p : roof) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
  for (const auto& region : regions) {
    const Poly r = cleaned(region);
    if (r.size() < 3 || std::abs(twiceArea(r)) < 2.0) continue;
    double a0 = 1e300, b0 = 1e300, a1 = -1e300, b1 = -1e300;
    for (const gp_Pnt& p : r) a0 = std::min(a0, p.X()), b0 = std::min(b0, p.Y()), a1 = std::max(a1, p.X()), b1 = std::max(b1, p.Y());
    if (a1 < x0 + kOnLine || a0 > x1 - kOnLine || b1 < y0 + kOnLine || b0 > y1 - kOnLine) continue;  // beside the roof
    if (const auto s = slice(r)) shapes.push_back(*s);
  }
  const std::size_t given = shapes.size();
  // Holes the roof has already stay holes.
  for (const auto& hole : spec.holes)
    if (const auto s = slice(cleaned(hole))) shapes.push_back(*s);
  const char* nothing = "Nothing stands higher within this roof's outline: there is nothing to cut";
  if (given < 2) return R::failure(nothing);
  std::vector<Loop> loops;
  try {
    const auto left = booleanCombine(BooleanOp::Subtract, shapes);
    if (!left) {
      if (left.error().find("empty") != std::string::npos) return R::failure("The whole roof lies under what stands higher: nothing would be left");
      return R::failure("The roof outline could not be cut: " + left.error());
    }
    loops = undersides(left.value());
  } catch (const Standard_Failure&) {
    return R::failure("The roof outline could not be cut");
  }
  if (loops.empty()) return R::failure("The whole roof lies under what stands higher: nothing would be left");

  const bool clockwise = twiceArea(roof) < 0;
  const std::vector<int> gables = roofGableSides(spec);
  const double slope = spec.pitch / 10.0;
  const auto lowBefore = spec.kind == "shed" ? lowSide(roof, gp_Vec(spec.fallX, spec.fallY, 0)) : std::nullopt;

  RoofCutPieces out;
  double leftArea = 0.0;
  std::vector<std::pair<double, RoofSpec>> pieces;
  for (Loop& loop : loops) {
    const double area = std::abs(twiceArea(loop.p)) / 2;
    leftArea += area;
    for (const Poly& hole : loop.holes) leftArea -= std::abs(twiceArea(hole)) / 2;
    if (2 * area / std::max(1.0, around(loop.p)) < kRoofStripWidth) {
      ++out.dropped;
      continue;
    }
    if ((twiceArea(loop.p) < 0) != clockwise) std::reverse(loop.p.begin(), loop.p.end());
    // Which of the roof's sides each side lies on; corners in a straight run of one side go.
    std::vector<int> under;
    for (bool again = true; again;) {
      again = false;
      const std::size_t m = loop.p.size();
      under.assign(m, -1);
      for (std::size_t i = 0; i < m; ++i) under[i] = sideUnder(roof, loop.p[i], loop.p[(i + 1) % m]);
      for (std::size_t i = 0; i < m && m > 3; ++i) {
        const std::size_t h = (i + m - 1) % m, j = (i + 1) % m;
        if (under[h] != under[i]) continue;
        const gp_Vec a(loop.p[h], loop.p[i]), b(loop.p[i], loop.p[j]);
        if (std::abs(a.X() * b.Y() - a.Y() * b.X()) > kOnLine * std::max(a.Magnitude(), b.Magnitude()) || a.Dot(b) <= 0) continue;
        loop.p.erase(loop.p.begin() + static_cast<std::ptrdiff_t>(i));
        again = true;
        break;
      }
    }
    // Numbered from the first side of the roof that is left here (from its start).
    const std::size_t m = loop.p.size();
    std::size_t first = m;
    for (std::size_t i = 0; i < m; ++i) {
      if (under[i] < 0) continue;
      if (first == m || under[i] < under[first] ||
          (under[i] == under[first] && roof[static_cast<std::size_t>(under[i])].Distance(loop.p[i]) < roof[static_cast<std::size_t>(under[i])].Distance(loop.p[first])))
        first = i;
    }
    if (first == m) return R::failure("A part left by the cut has none of the roof's own sides: it has no eaves to rise from");
    std::rotate(loop.p.begin(), loop.p.begin() + static_cast<std::ptrdiff_t>(first), loop.p.end());
    std::rotate(under.begin(), under.begin() + static_cast<std::ptrdiff_t>(first), under.end());

    RoofSpec piece = spec;
    piece.outline = loop.p;
    piece.holes = loop.holes;  // roof all round what stands free inside it
    piece.gableSides.clear();
    piece.sidePitch.clear();
    piece.sideEave.clear();
    piece.wallSides.clear();
    for (std::size_t i = 0; i < m; ++i) {
      const int side = static_cast<int>(i), was = under[i];
      if (was < 0 || has(spec.wallSides, was)) {
        piece.wallSides.push_back(side);
        continue;
      }
      if (has(gables, was)) piece.gableSides.push_back(side);
      if (const auto it = spec.sidePitch.find(was); it != spec.sidePitch.end()) piece.sidePitch[side] = it->second;
      if (const auto it = spec.sideEave.find(was); it != spec.sideEave.end()) piece.sideEave[side] = it->second;
    }
    // A gable roof none of whose gables is left: it must not choose new ones (its ridge would
    // turn). The sides against walls stand upright anyway: naming them says "no others".
    if (spec.kind == "gable" && piece.gableSides.empty()) piece.gableSides = piece.wallSides;
    // A shed roof stays in its plane: where the side it falls to was cut away, its bearing
    // height is that of the plane at the side it falls to now.
    if (lowBefore) {
      const auto lowNow = lowSide(loop.p, gp_Vec(spec.fallX, spec.fallY, 0));
      if (lowNow && lowNow->outward.Dot(lowBefore->outward) > 0.999) piece.height += slope * (lowBefore->reach - lowNow->reach);
    }
    const auto built = makeRoof(piece);
    if (!built) return R::failure("A part left by the cut cannot be roofed: " + built.error());
    pieces.push_back({area, std::move(piece)});
  }
  double before = std::abs(twiceArea(roof)) / 2;
  for (const auto& hole : spec.holes) before -= std::abs(twiceArea(cleaned(hole))) / 2;
  out.removed = before - leftArea;
  if (out.removed < 1.0 && out.dropped == 0) return R::failure(nothing);
  if (pieces.empty()) return R::failure("Only strips too narrow for a roof would be left");
  std::stable_sort(pieces.begin(), pieces.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  for (auto& [area, piece] : pieces) out.pieces.push_back(std::move(piece));
  return out;
}

}  // namespace sbr::geom
