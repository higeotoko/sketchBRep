#include "sbr/geom/Roof.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp_Face.hxx>
#include <BRepLib.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shell.hxx>
#include <TopoDS_Solid.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/RoofSkeleton.h"

namespace sbr::geom {
namespace {

using R = Result<RoofShape>;

struct Rect {
  double a0, a1, b0, b1;  // in the outline's frame
};

struct Frame {
  gp_Vec u, v;  // unit, in plan; v = u turned left
  gp_Pnt at(double a, double b, double z) const { return gp_Pnt(u.X() * a + v.X() * b, u.Y() * a + v.Y() * b, z); }
};

bool insidePolygon(const std::vector<std::pair<double, double>>& poly, double a, double b) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const auto& p = poly[i];
    const auto& q = poly[j];
    if ((p.second > b) != (q.second > b) && a < (q.first - p.first) * (b - p.second) / (q.second - p.second) + p.first)
      in = !in;
  }
  return in;
}

std::vector<double> distinct(std::vector<double> values) {
  std::sort(values.begin(), values.end());
  std::vector<double> out;
  for (double x : values)
    if (out.empty() || x - out.back() > 0.01) out.push_back(x);
  return out;
}

// The solid swept by a closed section (points in the plane across `along`) for `length`.
Result<TopoDS_Shape> prism(const std::vector<gp_Pnt>& section, const gp_Vec& along) {
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& p : section) polygon.Add(p);
  polygon.Close();
  if (!polygon.IsDone()) return Result<TopoDS_Shape>::failure("Roof section could not be built");
  BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
  if (!face.IsDone()) return Result<TopoDS_Shape>::failure("Roof section could not be built");
  BRepPrimAPI_MakePrism solid(face.Face(), along);
  if (!solid.IsDone()) return Result<TopoDS_Shape>::failure("Roof body could not be built");
  return solid.Shape();
}

// The body under a two-sided roof over the rectangle: the ridge along `a` (alongA) or `b`.
// `edge`: z of the underside at the rectangle's sides the roof falls to; `base`: z of the bottom.
Result<TopoDS_Shape> ridgeBody(const Frame& f, const Rect& r, bool alongA, double slope, double edge, double base) {
  const double w0 = alongA ? r.b0 : r.a0, w1 = alongA ? r.b1 : r.a1;  // across the ridge
  const double l0 = alongA ? r.a0 : r.b0, l1 = alongA ? r.a1 : r.b1;  // along it
  const double top = edge + slope * (w1 - w0) / 2;
  auto p = [&](double across, double z) { return alongA ? f.at(l0, across, z) : f.at(across, l0, z); };
  const std::vector<gp_Pnt> section = {p(w0, base), p(w1, base), p(w1, edge), p((w0 + w1) / 2, top), p(w0, edge)};
  return prism(section, (alongA ? f.u : f.v) * (l1 - l0));
}

}  // namespace

namespace {
Result<RoofShape> build(const RoofSpec& spec, double riseGiven);

// Outlines with slanted sides (docs/108, docs/138). Polygons in plan (z 0), counter-clockwise.
using Poly = std::vector<gp_Pnt>;

double twiceArea(const Poly& p) {
  double a = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const gp_Pnt &u = p[i], &w = p[(i + 1) % p.size()];
    a += u.X() * w.Y() - w.X() * u.Y();
  }
  return a;
}

bool reflexAt(const Poly& p, std::size_t i) {
  const std::size_t n = p.size();
  const gp_Vec a(p[(i + n - 1) % n], p[i]), b(p[i], p[(i + 1) % n]);
  return a.Crossed(b).Z() < -1e-6 * a.Magnitude() * b.Magnitude();
}

// A part of the outline: its corners and, for each side (from corner k on), the outline side
// whose line it lies on. `mirrored`: a cut running against that side (the part is on the side's
// outer side: the side's own plane does not belong to it).
// `cut`: not a side of the outline but a cut through it: the part ends upright there, with no
// overhang (the part beyond the cut roofs what is there).
struct Piece {
  Poly p;
  std::vector<int> side;
  std::vector<char> mirrored;
  std::vector<char> cut;
};

// Cut at reflex corner i along the extension of its incoming side (incoming) or of its outgoing
// side backwards, up to where that line first meets the outline: two parts.
std::optional<std::pair<Piece, Piece>> splitAt(const Piece& in, std::size_t i, bool incoming) {
  const Poly& p = in.p;
  const std::size_t n = p.size();
  const gp_Pnt v = p[i];
  const std::size_t h = (i + n - 1) % n;
  gp_Vec d = incoming ? gp_Vec(p[h], v) : gp_Vec(p[(i + 1) % n], v);
  if (d.Magnitude() < 1e-9) return std::nullopt;
  d.Normalize();
  double best = 1e300;
  std::size_t edge = n;
  for (std::size_t j = 0; j < n; ++j) {
    if (j == i || (j + 1) % n == i) continue;  // the sides at the corner
    const gp_Pnt &a = p[j], &b = p[(j + 1) % n];
    const gp_Vec e(a, b);
    const double den = d.X() * e.Y() - d.Y() * e.X();
    if (std::abs(den) < 1e-12) continue;
    const gp_Vec w(v, a);
    const double t = (w.X() * e.Y() - w.Y() * e.X()) / den;  // along the ray
    const double s = (w.X() * d.Y() - w.Y() * d.X()) / den;  // along the side
    if (t > 1.0 && s >= -1e-9 && s <= 1.0 + 1e-9 && t < best) best = t, edge = j;
  }
  if (edge == n) return std::nullopt;
  const gp_Pnt hit = v.Translated(d * best);
  // The cut lies on the line of the side it extends. The part that holds that side runs along
  // the cut the side's own way; the other part runs against it.
  const std::size_t from = incoming ? h : i;
  const int cutSide = in.side[from];
  const char same = in.mirrored[from], against = static_cast<char>(!in.mirrored[from]);
  Piece a, b;
  // a: from the corner forwards to the side hit, then the hit point; its cut runs hit -> corner.
  for (std::size_t k = i;; k = (k + 1) % n) {
    a.p.push_back(p[k]);
    a.side.push_back(in.side[k]);
    a.mirrored.push_back(in.mirrored[k]);
    a.cut.push_back(in.cut[k]);
    if (k == edge) break;
  }
  if (hit.Distance(a.p.back()) > 0.5) {
    a.p.push_back(hit);
    a.side.push_back(cutSide);
    a.mirrored.push_back(incoming ? against : same);
    a.cut.push_back(1);
  } else {
    a.side.back() = cutSide;
    a.mirrored.back() = incoming ? against : same;
    a.cut.back() = 1;
  }
  // b: from the hit point on to the corner; its cut runs corner -> hit.
  if (hit.Distance(p[(edge + 1) % n]) > 0.5) {
    b.p.push_back(hit);
    b.side.push_back(in.side[edge]);
    b.mirrored.push_back(in.mirrored[edge]);
    b.cut.push_back(in.cut[edge]);
  }
  for (std::size_t k = (edge + 1) % n;; k = (k + 1) % n) {
    b.p.push_back(p[k]);
    b.side.push_back(k == i ? cutSide : in.side[k]);
    b.mirrored.push_back(k == i ? (incoming ? same : against) : in.mirrored[k]);
    b.cut.push_back(k == i ? 1 : in.cut[k]);
    if (k == i) break;
  }
  if (a.p.size() < 3 || b.p.size() < 3 || twiceArea(a.p) < 2.0 || twiceArea(b.p) < 2.0) return std::nullopt;
  return std::make_pair(a, b);
}

std::string polyKey(Poly p) {
  std::vector<std::pair<long long, long long>> q;
  for (const gp_Pnt& v : p) q.push_back({std::llround(v.X()), std::llround(v.Y())});
  std::sort(q.begin(), q.end());
  std::string key;
  for (const auto& [x, y] : q) key += std::to_string(x) + "," + std::to_string(y) + ";";
  return key;
}

// Every convex part any way of cutting at the reflex corners gives (the parts of one way cover
// the outline; all of them, the largest kept, overlap the way the right-angled roof's largest
// rectangles do).
void convexPieces(const Piece& piece, int depth, std::map<std::string, Piece>& out, int& work) {
  if (++work > 400) return;
  const Poly& p = piece.p;
  bool convex = true;
  for (std::size_t i = 0; i < p.size() && convex; ++i) convex = !reflexAt(p, i);
  if (convex) {
    out.emplace(polyKey(p), piece);
    return;
  }
  if (depth > 8) return;
  for (std::size_t i = 0; i < p.size(); ++i) {
    if (!reflexAt(p, i)) continue;
    for (bool incoming : {true, false})
      if (const auto parts = splitAt(piece, i, incoming)) {
        convexPieces(parts->first, depth + 1, out, work);
        convexPieces(parts->second, depth + 1, out, work);
      }
  }
}

bool insideConvex(const Poly& p, const gp_Pnt& q) {
  for (std::size_t i = 0; i < p.size(); ++i) {
    const gp_Vec e(p[i], p[(i + 1) % p.size()]), w(p[i], q);
    if (e.Crossed(w).Z() < -0.5 * e.Magnitude()) return false;
  }
  return true;
}

// The polygon with each side i moved out by offsets[i] (convex: the corners where the moved
// sides meet; a step where two sides in one line move out differently).
std::optional<Poly> grown(const Poly& p, const std::vector<double>& offsets) {
  const std::size_t n = p.size();
  Poly out;
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t h = (i + n - 1) % n;
    auto line = [&](std::size_t k) {
      const gp_Vec d = gp_Vec(p[k], p[(k + 1) % n]).Normalized();
      const gp_Vec outward(d.Y(), -d.X(), 0);
      return std::make_pair(p[k].Translated(outward * offsets[k]), d);
    };
    const auto [a, da] = line(h);
    const auto [b, db] = line(i);
    const double den = da.X() * db.Y() - da.Y() * db.X();
    if (std::abs(den) < 1e-9) {
      // Straight on: the moved side's start (after the end of the one before, when they differ).
      if (std::abs(offsets[h] - offsets[i]) > 1e-6) out.push_back(b.Translated(gp_Vec(db.Y(), -db.X(), 0) * (offsets[h] - offsets[i])));
      out.push_back(b);
      continue;
    }
    const gp_Vec w(a, b);
    const double t = (w.X() * db.Y() - w.Y() * db.X()) / den;
    out.push_back(a.Translated(da * t));
  }
  return out;
}

Result<TopoDS_Shape> upright(const Poly& p, double z0, double z1) {
  Poly section;
  for (const gp_Pnt& v : p) section.emplace_back(v.X(), v.Y(), z0);
  return prism(section, gp_Vec(0, 0, z1 - z0));
}

// What lies under the plane rising inwards from side (p -> q) at `slope`, its eave `eave` out
// from the side at `low`, far enough along and across to cover everything.
Result<TopoDS_Shape> underSlope(const gp_Pnt& p, const gp_Pnt& q, double slope, double eave, double height, double base, double far) {
  const gp_Vec d = gp_Vec(p, q).Normalized();
  const gp_Vec in(-d.Y(), d.X(), 0);
  const gp_Pnt s = p.Translated(d * -far);
  auto at = [&](double inwards, double z) {
    const gp_Pnt o = s.Translated(in * inwards);
    return gp_Pnt(o.X(), o.Y(), z);
  };
  return prism({at(-eave, base), at(far, base), at(far, height + slope * far), at(-eave, height - slope * eave)},
               d * (p.Distance(q) + 2 * far));
}

R checked(const TopoDS_Shape& roof) {
  int solids = 0;
  for (TopExp_Explorer e(roof, TopAbs_SOLID); e.More(); e.Next()) ++solids;
  if (solids > 1) {
    // Crumbs of next to no volume beside the roof (where cut faces all but touch) are left out.
    TopoDS_Shape largest;
    double most = 0.0, rest = 0.0;
    for (TopExp_Explorer e(roof, TopAbs_SOLID); e.More(); e.Next()) {
      const double v = std::abs(volume(e.Current()));
      if (v > most) rest += most, most = v, largest = e.Current();
      else rest += v;
    }
    if (!largest.IsNull() && rest <= 1e-7 * most) return checked(largest);
  }
  if (solids != 1 || !BRepCheck_Analyzer(roof).IsValid()) return R::failure("Roof could not be built as one solid");
  RoofShape out;
  out.solid = roof;
  const Bnd_Box box = exactBounds(out.solid);
  out.ridgeHeight = box.CornerMax().Z();
  out.eaveHeight = box.CornerMin().Z();
  return out;
}

// The roof from the body under it: the body lifted by `rise` less the body.
R fromBody(const TopoDS_Shape& under, double rise, double slope, int parts) {
  gp_Trsf lift;
  lift.SetTranslation(gp_Vec(0, 0, rise));
  const TopoDS_Shape lifted = BRepBuilderAPI_Transform(under, lift, Standard_True).Shape();
  auto roof = booleanCombine(BooleanOp::Subtract, {lifted, under});
  if (!roof) return R::failure("Roof could not be built: " + roof.error());
  R out = checked(roof.value());
  if (!out) return out;
  RoofShape shape = out.value();
  shape.parts = parts;
  shape.planArea = volume(shape.solid) / rise;
  shape.slopeArea = shape.planArea * std::sqrt(1.0 + slope * slope);
  return shape;
}

// The roof between the body under it and the body under its upper surface (sides with pitches
// of their own: each plane lifted by its own amount, so the thickness is the same everywhere).
// Its areas are read from the faces that look up.
R measuredSlab(const TopoDS_Shape& roof, int parts);
R betweenBodies(const TopoDS_Shape& upper, const TopoDS_Shape& under, int parts) {
  auto roof = booleanCombine(BooleanOp::Subtract, {upper, under});
  if (!roof) return R::failure("Roof could not be built: " + roof.error());
  return measuredSlab(roof.value(), parts);
}

// A roof whose slopes differ: its areas read from the faces that look up.
R measuredSlab(const TopoDS_Shape& roof, int parts) {
  R out = checked(roof);
  if (!out) return out;
  RoofShape shape = out.value();
  shape.parts = parts;
  for (TopExp_Explorer e(shape.solid, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    double u0, u1, v0, v1;
    BRepTools::UVBounds(face, u0, u1, v0, v1);
    BRepGProp_Face props(face);
    gp_Pnt at;
    gp_Vec normal;
    props.Normal((u0 + u1) / 2, (v0 + v1) / 2, at, normal);
    if (normal.Magnitude() < 1e-12) continue;
    const double up = normal.Z() / normal.Magnitude();
    if (up < 1e-6) continue;
    const double a = area(face);
    shape.slopeArea += a;
    shape.planArea += a * up;
  }
  return shape;
}

// A roof slab put together from its faces (docs/164): the faces of its upper surface and of its
// underside (each a side's plane over the part of the plan it roofs, as worked out by moving
// the sides inwards), and upright faces between them along the outline grown by the overhangs.
// `zUnder` / `zUpper`: the height of side k's plane (underside / upper surface) over a point.
using PlanFaces = std::vector<std::vector<SkeletonPoint>>;
std::optional<TopoDS_Shape> sewnSlab(const PlanFaces& under, const PlanFaces& upper, const Poly& boundary,
                                     const std::function<double(std::size_t, const SkeletonPoint&)>& zUnder,
                                     const std::function<double(std::size_t, const SkeletonPoint&)>& zUpper) {
  const double eps = 1e-3;
  // Every corner of every face of a layer put into the edges it lies on (faces meet edge to edge).
  auto conformed = [&](const PlanFaces& faces) {
    std::vector<SkeletonPoint> all;
    for (const auto& face : faces)
      for (const SkeletonPoint& q : face) all.push_back(q);
    PlanFaces out(faces.size());
    for (std::size_t k = 0; k < faces.size(); ++k) {
      const auto& face = faces[k];
      for (std::size_t i = 0; i < face.size(); ++i) {
        const SkeletonPoint &a = face[i], &b = face[(i + 1) % face.size()];
        const double dx = b.x - a.x, dy = b.y - a.y, length = std::hypot(dx, dy);
        out[k].push_back(a);
        if (length < eps) continue;
        std::vector<std::pair<double, SkeletonPoint>> on;
        for (const SkeletonPoint& q : all) {
          const double along = ((q.x - a.x) * dx + (q.y - a.y) * dy) / length;
          const double off = ((q.x - a.x) * dy - (q.y - a.y) * dx) / length;
          if (std::abs(off) <= eps && along > eps && along < length - eps) on.push_back({along, q});
        }
        std::sort(on.begin(), on.end(), [](const auto& l, const auto& r) { return l.first < r.first; });
        double last = 0.0;
        for (const auto& [along, q] : on) {
          if (along - last <= eps) continue;
          out[k].push_back(q);
          last = along;
        }
      }
    }
    return out;
  };
  const PlanFaces low = conformed(under), high = conformed(upper);
  BRepBuilderAPI_Sewing sewing(1e-3);
  int faces = 0;
  auto add = [&](const std::vector<gp_Pnt>& corners) {
    if (corners.size() < 3) return false;
    BRepBuilderAPI_MakePolygon polygon;
    for (const gp_Pnt& q : corners) polygon.Add(q);
    polygon.Close();
    if (!polygon.IsDone()) return false;
    BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
    if (!face.IsDone()) return false;
    sewing.Add(face.Face());
    ++faces;
    return true;
  };
  for (std::size_t k = 0; k < low.size(); ++k) {
    if (low[k].empty()) continue;
    std::vector<gp_Pnt> corners;
    for (const SkeletonPoint& q : low[k]) corners.emplace_back(q.x, q.y, zUnder(k, q));
    if (!add(corners)) return std::nullopt;
  }
  for (std::size_t k = 0; k < high.size(); ++k) {
    if (high[k].empty()) continue;
    std::vector<gp_Pnt> corners;
    for (const SkeletonPoint& q : high[k]) corners.emplace_back(q.x, q.y, zUpper(k, q));
    if (!add(corners)) return std::nullopt;
  }
  // Where two faces of one layer share an edge at different heights (neighbouring eaves of
  // different heights: the corner slides along the higher one's line for a while), an upright
  // step closes the gap between them.
  auto steps = [&](const PlanFaces& layer, const std::function<double(std::size_t, const SkeletonPoint&)>& z) {
    for (std::size_t k = 0; k < layer.size(); ++k)
      for (std::size_t j = k + 1; j < layer.size(); ++j)
        for (std::size_t i = 0; i < layer[k].size(); ++i) {
          const SkeletonPoint &a = layer[k][i], &b = layer[k][(i + 1) % layer[k].size()];
          for (std::size_t m = 0; m < layer[j].size(); ++m) {
            const SkeletonPoint &c = layer[j][m], &d = layer[j][(m + 1) % layer[j].size()];
            if (std::hypot(a.x - d.x, a.y - d.y) > eps || std::hypot(b.x - c.x, b.y - c.y) > eps) continue;
            const double ak = z(k, a), bk = z(k, b), aj = z(j, a), bj = z(j, b);
            if (std::abs(ak - aj) <= 0.01 && std::abs(bk - bj) <= 0.01) continue;
            std::vector<gp_Pnt> corners;
            for (const gp_Pnt& q : {gp_Pnt(a.x, a.y, ak), gp_Pnt(b.x, b.y, bk), gp_Pnt(b.x, b.y, bj), gp_Pnt(a.x, a.y, aj)})
              if (corners.empty() || (corners.back().Distance(q) > eps && corners.front().Distance(q) > eps)) corners.push_back(q);
            if (corners.size() >= 3 && !add(corners)) return false;
          }
        }
    return true;
  };
  if (!steps(low, zUnder) || !steps(high, zUpper)) return std::nullopt;
  // Along each side of the grown outline: the underside's edge there, and the upper surface's.
  const std::size_t n = boundary.size();
  for (std::size_t i = 0; i < n; ++i) {
    const gp_Pnt &a = boundary[i], &b = boundary[(i + 1) % n];
    const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), length = std::hypot(dx, dy);
    if (length < eps) continue;
    auto profile = [&](const PlanFaces& layer, const std::function<double(std::size_t, const SkeletonPoint&)>& z)
        -> std::optional<std::vector<gp_Pnt>> {
      std::vector<std::pair<double, gp_Pnt>> found;
      for (std::size_t k = 0; k < layer.size(); ++k)
        for (std::size_t j = 0; j < layer[k].size(); ++j) {
          const SkeletonPoint &p = layer[k][j], &q = layer[k][(j + 1) % layer[k].size()];
          auto place = [&](const SkeletonPoint& s) -> std::optional<double> {
            const double along = ((s.x - a.X()) * dx + (s.y - a.Y()) * dy) / length;
            const double off = ((s.x - a.X()) * dy - (s.y - a.Y()) * dx) / length;
            if (std::abs(off) > eps || along < -eps || along > length + eps) return std::nullopt;
            return along;
          };
          const auto tp = place(p), tq = place(q);
          if (!tp || !tq || std::abs(*tp - *tq) <= eps) continue;
          found.push_back({*tp, gp_Pnt(p.x, p.y, z(k, p))});
          found.push_back({*tq, gp_Pnt(q.x, q.y, z(k, q))});
        }
      std::sort(found.begin(), found.end(), [](const auto& l, const auto& r) { return l.first < r.first; });
      std::vector<gp_Pnt> line;
      double last = -1e300;
      for (const auto& [along, point] : found) {
        if (along - last <= eps) {
          if (std::abs(line.back().Z() - point.Z()) > 0.01) return std::nullopt;  // a step in the edge
          continue;
        }
        line.push_back(point);
        last = along;
      }
      if (line.size() < 2 || found.front().first > eps || found.back().first < length - eps) return std::nullopt;  // not the whole side
      return line;
    };
    const auto bottom = profile(low, zUnder), topLine = profile(high, zUpper);
    if (!bottom || !topLine) return std::nullopt;
    std::vector<gp_Pnt> corners = *bottom;
    corners.insert(corners.end(), topLine->rbegin(), topLine->rend());
    if (!add(corners)) return std::nullopt;
  }
  sewing.Perform();
  TopoDS_Shape sewn = sewing.SewedShape();
  TopoDS_Shell shell;
  int shells = 0;
  for (TopExp_Explorer e(sewn, TopAbs_SHELL); e.More(); e.Next()) shell = TopoDS::Shell(e.Current()), ++shells;
  if (shells != 1 || sewing.NbFreeEdges() > 0) return std::nullopt;
  BRepBuilderAPI_MakeSolid make(shell);
  if (!make.IsDone()) return std::nullopt;
  TopoDS_Solid solid = make.Solid();
  if (!BRepLib::OrientClosedSolid(solid)) return std::nullopt;
  if (!BRepCheck_Analyzer(solid).IsValid() || volume(solid) <= 0.0) return std::nullopt;
  return solid;
}

// The sides of a gable roof that stand as gables when none are chosen (`p` counter-clockwise).
// None when the outline has nothing to choose from.
std::vector<bool> chosenGables(const Poly& p, const std::string& ridge) {
  const std::size_t n = p.size();
  std::vector<bool> gable(n, false);
  auto dir = [&](std::size_t i) { return gp_Vec(p[i], p[(i + 1) % n]).Normalized(); };
  auto length = [&](std::size_t i) { return p[i].Distance(p[(i + 1) % n]); };
  int reflex = 0;
  for (std::size_t i = 0; i < n; ++i) reflex += reflexAt(p, i);
  if (reflex == 0) {
    // The shorter pair of parallel opposite sides.
    double best = 1e300;
    std::pair<std::size_t, std::size_t> pair{n, n};
    for (std::size_t i = 0; i < n; ++i)
      for (std::size_t j = i + 1; j < n; ++j) {
        if (dir(i).Dot(dir(j)) > -1.0 + 1e-6) continue;  // opposite sides run opposite ways
        const double both = length(i) + length(j);
        const double score = ridge == "short" ? -both : both;
        if (score < best) best = score, pair = {i, j};
      }
    if (pair.first != n) gable[pair.first] = gable[pair.second] = true;
    return gable;
  }
  // Inward corners: the ends of the wings. A side between two outward corners whose
  // neighbours run back alongside each other, and no longer than they are.
  for (std::size_t k = 0; k < n; ++k) {
    const std::size_t h = (k + n - 1) % n, j = (k + 1) % n;
    if (reflexAt(p, k) || reflexAt(p, j)) continue;
    if (dir(h).Dot(dir(j)) > -0.866) continue;
    if (length(k) > std::min(length(h), length(j)) + 0.01) continue;
    gable[k] = true;
  }
  return gable;
}

// How one side of the outline is roofed.
struct SideRule {
  bool gable = false;  // stands upright there (a gable, a verge)
  double slope = 0.0;  // of the plane rising from it
  double out = 0.0;    // overhang in plan
};

Result<RoofShape> slantedRoof(const RoofSpec& spec, Poly points, double riseGiven) {
  double around = 0.0;
  for (std::size_t i = 0; i < points.size(); ++i) {
    around += points[i].Distance(points[(i + 1) % points.size()]);
    if (points[i].Distance(points[(i + 1) % points.size()]) < 1.0) return R::failure("Two roof outline corners coincide");
  }
  const double twice = twiceArea(points);
  if (std::abs(twice) < 2.0) return R::failure("The roof outline encloses nothing");
  const std::size_t n = points.size();
  // Side numbers as drawn; counter-clockwise from here on (inside on the left).
  std::vector<int> sideOf(n);
  for (std::size_t i = 0; i < n; ++i) sideOf[i] = static_cast<int>(i);
  if (twice < 0) {
    // Reversed: corner k was corner n-1-k; side k (k -> k+1) was side n-2-k (mod n).
    std::reverse(points.begin(), points.end());
    for (std::size_t k = 0; k < n; ++k) sideOf[k] = static_cast<int>((2 * n - 2 - k) % n);
  }
  int reflex = 0;
  for (std::size_t i = 0; i < n; ++i) reflex += reflexAt(points, i);
  if (reflex > 4) return R::failure("A roof outline with slanted sides may have at most four inward corners");
  // Sides with a pitch or an overhang of their own (docs/160).
  for (const auto& [side, pitch] : spec.sidePitch) {
    if (side < 0 || side >= static_cast<int>(n)) return R::failure("A side's pitch is for a number of a side of the outline");
    if (!(pitch > 0.0) || pitch > 30.0 || !std::isfinite(pitch)) return R::failure("A side's pitch must be above 0 and at most 30 (rise per 10 of run)");
  }
  for (const auto& [side, out] : spec.sideEave) {
    if (side < 0 || side >= static_cast<int>(n)) return R::failure("A side's overhang is for a number of a side of the outline");
    if (out < 0 || !std::isfinite(out)) return R::failure("Roof overhangs must not be negative");
  }
  const double slope = spec.pitch / 10.0;
  auto dir = [&](std::size_t i) { return gp_Vec(points[i], points[(i + 1) % n]).Normalized(); };

  // Sides against a higher wall (docs/161).
  std::vector<bool> wall(n, false);
  for (const int g : spec.wallSides) {
    if (g < 0 || g >= static_cast<int>(n)) return R::failure("A side against a wall is a number of a side of the outline");
    for (std::size_t k = 0; k < n; ++k)
      if (sideOf[k] == g) wall[k] = true;
  }
  const bool walled = !spec.wallSides.empty();
  // Which sides stand upright.
  std::vector<bool> gable(n, false);
  std::size_t low = 0;  // shed: the side the roof falls to
  if (spec.kind == "gable") {
    if (!spec.gableSides.empty()) {
      for (const int g : spec.gableSides) {
        if (g < 0 || g >= static_cast<int>(n)) return R::failure("A gable side is a number of a side of the outline");
        for (std::size_t k = 0; k < n; ++k)
          if (sideOf[k] == g) gable[k] = true;
      }
    } else {
      gable = chosenGables(points, spec.ridge);
      const bool any = std::find(gable.begin(), gable.end(), true) != gable.end();
      if (!any && !walled)
        return R::failure(reflex == 0 ? "This outline has no parallel opposite sides: choose the gable sides"
                                      : "This outline has no wing ends to make gables of: choose the gable sides");
    }
  } else if (spec.kind == "shed") {
    // One plane rising from the side the roof falls to: the side facing the fall most (of
    // several, the one furthest that way).
    const gp_Vec fall(spec.fallX, spec.fallY, 0);
    if (fall.Magnitude() < 1e-9) return R::failure("Give the direction the shed roof falls towards");
    const gp_Vec to = fall.Normalized();
    double facing = -1e300, reach = -1e300;
    for (std::size_t i = 0; i < n; ++i) {
      const gp_Vec outward(dir(i).Y(), -dir(i).X(), 0);
      const double f = outward.Dot(to), r = gp_Vec(points[i].XYZ()).Dot(to);
      if (f > facing + 1e-9 || (f > facing - 1e-9 && r > reach + 1e-6)) facing = f, reach = r, low = i;
    }
    const gp_Vec lowOut(dir(low).Y(), -dir(low).X(), 0);
    for (std::size_t i = 0; i < n; ++i) {
      const gp_Vec outward(dir(i).Y(), -dir(i).X(), 0);
      gable[i] = std::abs(outward.Dot(lowOut)) < 0.5;  // eaves low and high, verges at the sides
    }
  }
  if (spec.kind != "shed") {
    bool eaves = false;
    for (std::size_t k = 0; k < n; ++k) {
      if (wall[k]) gable[k] = true;
      eaves = eaves || !gable[k];
    }
    if (!eaves) return R::failure(walled ? "A roof needs sides that are eaves (not gables, not against walls)" : "A gable roof needs sides that are not gables");
  }
  std::vector<SideRule> rules(n);
  double steepest = slope, furthest = std::max(spec.eave, spec.gableEave);
  bool oneSlope = true;
  for (std::size_t k = 0; k < n; ++k) {
    SideRule& r = rules[k];
    r.gable = gable[k];
    r.slope = slope;
    r.out = gable[k] ? spec.gableEave : spec.eave;
    if (const auto it = spec.sideEave.find(sideOf[k]); it != spec.sideEave.end()) r.out = it->second;
    if (wall[k]) r.out = 0.0;
    if (const auto it = spec.sidePitch.find(sideOf[k]); it != spec.sidePitch.end() && !gable[k] && spec.kind != "shed") {
      r.slope = it->second / 10.0;
      if (std::abs(r.slope - slope) > 1e-9) oneSlope = false;
    }
    steepest = std::max(steepest, r.slope);
    furthest = std::max(furthest, r.out);
  }
  auto upOf = [&](double s) { return spec.thickness * std::sqrt(1.0 + s * s); };  // the thickness, upright
  const double rise = riseGiven > 0 ? riseGiven : upOf(slope);
  const double far = around + furthest + 1000.0;  // beyond the outline from any side
  const double base = spec.height - steepest * furthest - std::max(rise, upOf(steepest)) - steepest * far - 100.0;  // well below anything
  const double top = spec.height + steepest * far + std::max(rise, upOf(steepest)) + 1000.0;

  // The convex parts the outline is roofed in (one, without inward corners).
  Piece whole;
  whole.p = points;
  for (std::size_t k = 0; k < n; ++k) whole.side.push_back(static_cast<int>(k)), whole.mirrored.push_back(0), whole.cut.push_back(0);
  std::vector<Piece> kept;
  if (reflex == 0) kept.push_back(whole);
  else {
    std::map<std::string, Piece> pieces;
    int work = 0;
    convexPieces(whole, 0, pieces, work);
    if (pieces.empty() || work > 400) return R::failure("The roof outline could not be cut into convex parts");
    // Only the largest: a part inside another adds nothing.
    for (const auto& [key, piece] : pieces) {
      bool within = false;
      for (const auto& [other, bigger] : pieces) {
        if (other == key) continue;
        bool all = true;
        for (const gp_Pnt& v : piece.p) all = all && insideConvex(bigger.p, v);
        if (all && std::abs(twiceArea(bigger.p)) > std::abs(twiceArea(piece.p)) + 1.0) within = true;
      }
      if (!within) kept.push_back(piece);
    }
  }
  auto together = [](const std::vector<TopoDS_Shape>& bodies, BooleanOp op, const char* what) -> Result<TopoDS_Shape> {
    if (bodies.size() == 1) return bodies.front();
    auto all = booleanCombine(op, bodies);
    if (!all) return Result<TopoDS_Shape>::failure(std::string(what) + all.error());
    return all.value();
  };
  const int parts = static_cast<int>(kept.size());

  if (spec.kind == "shed") {
    // Under the one plane, within the outline grown by its overhangs.
    const bool dented = reflex > 0;
    auto plane = underSlope(points[low], points[(low + 1) % n], slope, dented ? far : rules[low].out, spec.height, base, far);
    if (!plane) return R::failure(plane.error());
    std::vector<TopoDS_Shape> plans;
    for (const Piece& piece : kept) {
      std::vector<double> offsets;
      for (std::size_t k = 0; k < piece.p.size(); ++k)
        offsets.push_back(piece.cut[k] ? 0.0 : rules[static_cast<std::size_t>(piece.side[k])].out);
      const auto outline = grown(piece.p, offsets);
      if (!outline) return R::failure("The roof outline could not be grown by its overhangs");
      auto walls = upright(*outline, base, top);
      if (!walls) return R::failure(walls.error());
      plans.push_back(walls.value());
    }
    auto plan = together(plans, BooleanOp::Union, "Roof parts could not be joined: ");
    if (!plan) return R::failure(plan.error());
    auto under = booleanCombine(BooleanOp::Intersect, {plane.value(), plan.value()});
    if (!under) return R::failure("Roof could not be built: " + under.error());
    return fromBody(under.value(), rise, slope, parts);
  }

  // Gable and hip over an outline with inward corners (docs/164): every side moved inwards at its
  // own pitch gives each side the part of the plan its plane roofs; under each plane over its
  // part, together. Used when it works out and is one sound solid; otherwise the parts below.
  if (reflex > 0) {
    auto skeletonFaces = [&](bool lifted) {
      std::vector<SkeletonSide> sides;
      for (std::size_t k = 0; k < n; ++k) {
        const gp_Pnt &a = points[k], &b = points[(k + 1) % n];
        SkeletonSide side;
        side.a = {a.X(), a.Y()};
        side.b = {b.X(), b.Y()};
        side.moving = !rules[k].gable;
        side.slope = rules[k].slope;
        side.out = rules[k].out;
        side.start = spec.height + (lifted ? upOf(rules[k].slope) : 0.0) - rules[k].slope * rules[k].out;
        sides.push_back(side);
      }
      return roofSkeletonFaces(sides);
    };
    if (const auto under = skeletonFaces(false)) {
      int faces = 0;
      for (const auto& face : *under) faces += !face.empty();
      if (oneSlope || riseGiven > 0) {
        // One pitch: under each side's plane over its face, together; lifted by the thickness, less itself.
        std::vector<TopoDS_Shape> bodies;
        double volumes = 0.0;
        bool ok = faces > 0;
        for (std::size_t k = 0; k < n && ok; ++k) {
          if ((*under)[k].empty()) continue;
          Poly plan;
          for (const SkeletonPoint& p : (*under)[k]) plan.emplace_back(p.x, p.y, 0.0);
          auto walls = upright(plan, base, top);
          auto plane = underSlope(points[k], points[(k + 1) % n], rules[k].slope, far, spec.height, base, far);
          auto part = walls && plane ? booleanCombine(BooleanOp::Intersect, {walls.value(), plane.value()}) : Result<TopoDS_Shape>::failure("");
          if (!part) {
            ok = false;
            break;
          }
          volumes += volume(part.value());
          bodies.push_back(part.value());
        }
        if (ok) {
          // Together, when nothing was lost or doubled on the way.
          auto all = bodies.size() == 1 ? Result<TopoDS_Shape>(bodies.front()) : booleanCombine(BooleanOp::Union, bodies);
          if (all && std::abs(volume(all.value()) - volumes) <= 1e-6 * volumes)
            if (R roof = fromBody(all.value(), rise, slope, faces)) return roof;
        }
      } else if (const auto upper = skeletonFaces(true)) {
        // Pitches of their own: the slab put together from its faces (the upper surface worked
        // out with each plane lifted by its own thickness), without taking bodies from each other.
        std::vector<double> outs;
        for (std::size_t k = 0; k < n; ++k) outs.push_back(rules[k].out);
        auto height = [&](std::size_t k, const SkeletonPoint& p, bool lifted) {
          const gp_Vec d = dir(k), in(-d.Y(), d.X(), 0);
          return spec.height + (lifted ? upOf(rules[k].slope) : 0.0) + rules[k].slope * gp_Vec(points[k], gp_Pnt(p.x, p.y, 0)).Dot(in);
        };
        if (const auto boundary = grown(points, outs)) {
          const auto slab = sewnSlab(*under, *upper, *boundary, [&](std::size_t k, const SkeletonPoint& p) { return height(k, p, false); },
                                     [&](std::size_t k, const SkeletonPoint& p) { return height(k, p, true); });
          if (slab) {
            R roof = measuredSlab(*slab, faces);
            // Seen from above it covers the outline grown by the overhangs, no more and no less.
            if (roof && std::abs(roof->planArea - std::abs(twiceArea(*boundary)) / 2) <= 1e-6 * roof->planArea + 2.0) return roof;
          }
        }
      }
    }
  }

  // Gable and hip: each part lies under the planes of its sides (upright at its gables); the
  // parts together (valleys where they meet). `lifted`: under the roof's upper surface instead.
  auto body = [&](bool lifted) -> Result<TopoDS_Shape> {
    std::vector<TopoDS_Shape> bodies;
    for (const Piece& piece : kept) {
      const std::size_t m = piece.p.size();
      std::vector<TopoDS_Shape> planes;
      std::vector<double> offsets;
      bool upright_ = false;
      for (std::size_t k = 0; k < m; ++k) {
        const SideRule& r = rules[static_cast<std::size_t>(piece.side[k])];
        offsets.push_back(piece.cut[k] ? 0.0 : r.out);
        if (piece.cut[k]) upright_ = true;
        if (r.gable && !piece.mirrored[k]) {
          upright_ = true;
          continue;
        }
        // A cut along a side's line the side's own way: the side's plane, which is there already.
        bool there = false;
        for (std::size_t q = 0; q < k && !piece.mirrored[k]; ++q) there = there || (piece.side[q] == piece.side[k] && !piece.mirrored[q]);
        if (there) continue;
        // A cut running against a side: a plane of the part's own rising from the cut.
        const double s = r.gable ? slope : r.slope;
        auto under = underSlope(piece.p[k], piece.p[(k + 1) % m], s, r.out, spec.height + (lifted ? upOf(s) : 0.0), base, far);
        if (!under) return Result<TopoDS_Shape>::failure(under.error());
        planes.push_back(under.value());
      }
      if (planes.empty()) return Result<TopoDS_Shape>::failure("A part of the outline has only gable sides: choose other gable sides");
      if (upright_) {
        // Within the part grown by its overhangs (the gables stand up there; so do the cuts).
        const auto outline = grown(piece.p, offsets);
        if (!outline) return Result<TopoDS_Shape>::failure("The roof outline could not be grown by its overhangs");
        auto walls = upright(*outline, base, top);
        if (!walls) return Result<TopoDS_Shape>::failure(walls.error());
        planes.push_back(walls.value());
      }
      auto under = together(planes, BooleanOp::Intersect, "Roof could not be built: ");
      if (!under) return under;
      bodies.push_back(under.value());
    }
    return together(bodies, BooleanOp::Union, "Roof parts could not be joined: ");
  };
  const auto under = body(false);
  if (!under) return R::failure(under.error());
  if (oneSlope || riseGiven > 0) return fromBody(under.value(), rise, slope, parts);
  const auto upper = body(true);
  if (!upper) return R::failure(upper.error());
  return betweenBodies(upper.value(), under.value(), parts);
}
}

namespace {
// A roof with holes in its outline (C1-1: roof all round an upper storey standing free inside
// it): the roof without them, with what stands in each hole taken out upright. No eave is cut
// away by a hole, so every plane is the one it would be without it; at the hole the roof ends
// upright against the walls.
Result<RoofShape> buildWithHoles(const RoofSpec& spec, double riseGiven) {
  if (spec.holes.empty()) return build(spec, riseGiven);
  Poly outline;
  for (const gp_Pnt& p : spec.outline) {
    const gp_Pnt flat(p.X(), p.Y(), 0);
    if (outline.empty() || outline.back().Distance(flat) > 0.01) outline.push_back(flat);
  }
  if (outline.size() > 1 && outline.front().Distance(outline.back()) <= 0.01) outline.pop_back();
  const std::size_t n = outline.size();
  std::vector<Poly> holes;
  for (const auto& given : spec.holes) {
    Poly hole;
    for (const gp_Pnt& p : given) {
      const gp_Pnt flat(p.X(), p.Y(), 0);
      if (hole.empty() || hole.back().Distance(flat) > 0.01) hole.push_back(flat);
    }
    if (hole.size() > 1 && hole.front().Distance(hole.back()) <= 0.01) hole.pop_back();
    if (hole.size() < 3 || std::abs(twiceArea(hole)) < 2.0) return R::failure("A hole in a roof outline needs at least three corners and must enclose something");
    for (std::size_t i = 0; i < hole.size(); ++i)
      if (hole[i].Distance(hole[(i + 1) % hole.size()]) < 1.0) return R::failure("Two corners of a hole in the roof outline coincide");
    for (const gp_Pnt& q : hole) {
      bool in = false;
      for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
        const gp_Pnt &a = outline[i], &b = outline[j];
        if ((a.Y() > q.Y()) != (b.Y() > q.Y()) && q.X() < (b.X() - a.X()) * (q.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
      }
      if (!in) return R::failure("A hole in a roof outline lies within the outline");
    }
    holes.push_back(std::move(hole));
  }
  RoofSpec plain = spec;
  plain.holes.clear();
  const auto whole = build(plain, riseGiven);
  if (!whole) return whole;
  const Bnd_Box box = exactBounds(whole->solid);
  std::vector<TopoDS_Shape> shapes{whole->solid};
  for (const Poly& hole : holes) {
    auto walls = upright(hole, box.CornerMin().Z() - 100.0, box.CornerMax().Z() + 100.0);
    if (!walls) return R::failure(walls.error());
    shapes.push_back(walls.value());
  }
  const auto roof = booleanCombine(BooleanOp::Subtract, shapes);
  if (!roof) return R::failure("The roof could not be built round the holes in its outline: " + roof.error());
  // Its areas from the faces that look up (what is given upright above the roof is only a shape).
  R out = riseGiven > 0 ? checked(roof.value()) : measuredSlab(roof.value(), whole->parts);
  if (!out) return R::failure("The roof round the holes in its outline does not stay one solid: the holes must lie apart, within the roof");
  return out;
}
}  // namespace

Result<RoofShape> makeRoof(const RoofSpec& spec) { return buildWithHoles(spec, 0.0); }

Result<TopoDS_Shape> roofSpaceAbove(const RoofSpec& spec, double up) {
  if (!(up > 1.0)) return Result<TopoDS_Shape>::failure("The height above the roof must be positive");
  const auto space = buildWithHoles(spec, up);
  if (!space) return Result<TopoDS_Shape>::failure(space.error());
  return space->solid;
}

std::vector<int> roofGableSides(const RoofSpec& spec) {
  if (spec.kind != "gable") return {};
  if (!spec.gableSides.empty()) return spec.gableSides;
  Poly points;
  for (const gp_Pnt& p : spec.outline) {
    const gp_Pnt flat(p.X(), p.Y(), 0);
    if (points.empty() || points.back().Distance(flat) > 0.01) points.push_back(flat);
  }
  if (points.size() > 1 && points.front().Distance(points.back()) <= 0.01) points.pop_back();
  const std::size_t n = points.size();
  if (n < 4) return {};
  // One rectangle worked out the plain way (no sides of their own): the ridge along its longer
  // side (its first side when square), or its shorter one.
  if (n == 4 && spec.sidePitch.empty() && spec.sideEave.empty() && spec.wallSides.empty()) {
    bool square = true;
    for (std::size_t i = 0; i < n && square; ++i)
      square = std::abs(gp_Vec(points[i], points[(i + 1) % n]).Normalized().Dot(gp_Vec(points[(i + 1) % n], points[(i + 2) % n]).Normalized())) < 1e-6;
    if (square) {
      const double la = points[0].Distance(points[1]), lb = points[1].Distance(points[2]);
      bool alongA = la >= lb - 0.01;
      if (spec.ridge == "short" && std::abs(la - lb) > 0.01) alongA = !alongA;
      return alongA ? std::vector<int>{1, 3} : std::vector<int>{0, 2};
    }
  }
  std::vector<int> sideOf(n);
  for (std::size_t i = 0; i < n; ++i) sideOf[i] = static_cast<int>(i);
  if (twiceArea(points) < 0) {
    std::reverse(points.begin(), points.end());
    for (std::size_t k = 0; k < n; ++k) sideOf[k] = static_cast<int>((2 * n - 2 - k) % n);
  }
  std::vector<int> out;
  const std::vector<bool> gable = chosenGables(points, spec.ridge);
  for (std::size_t k = 0; k < n; ++k)
    if (gable[k]) out.push_back(sideOf[k]);
  std::sort(out.begin(), out.end());
  return out;
}

namespace {
// `riseGiven` > 0: that many mm upright instead of the roof's own thickness.
Result<RoofShape> build(const RoofSpec& spec, double riseGiven) {
  if (spec.kind != "gable" && spec.kind != "hip" && spec.kind != "shed") return R::failure("Roof kind: gable, hip or shed");
  if (!(spec.pitch > 0.0) || spec.pitch > 30.0 || !std::isfinite(spec.pitch))
    return R::failure("Roof pitch must be above 0 and at most 30 (rise per 10 of run)");
  if (!(spec.thickness >= 1.0) || !std::isfinite(spec.thickness)) return R::failure("Roof thickness must be at least 1");
  if (spec.eave < 0 || spec.gableEave < 0 || !std::isfinite(spec.eave) || !std::isfinite(spec.gableEave))
    return R::failure("Roof overhangs must not be negative");
  if (spec.ridge != "long" && spec.ridge != "short") return R::failure("Roof ridge: long or short");
  if (!std::isfinite(spec.height)) return R::failure("Roof height is not a number");
  // The outline without repeated points.
  std::vector<gp_Pnt> points;
  for (const gp_Pnt& p : spec.outline) {
    const gp_Pnt flat(p.X(), p.Y(), 0);
    if (points.empty() || points.back().Distance(flat) > 0.01) points.push_back(flat);
  }
  if (points.size() > 1 && points.front().Distance(points.back()) <= 0.01) points.pop_back();
  if (points.size() < 4) return R::failure("A roof outline needs at least four corners");
  // Sides with a pitch or an overhang of their own (docs/160): worked out side by side.
  if (!spec.sidePitch.empty() || !spec.sideEave.empty() || !spec.wallSides.empty()) return slantedRoof(spec, points, riseGiven);
  // Lane houses2: gable sides chosen by hand on a right-angled outline were kept on the roof but not used (the strips'
  // way below puts its gables where it likes). A rectangle whose choice is what that way makes stays as it was.
  if (spec.kind == "gable" && !spec.gableSides.empty()) {
    RoofSpec plain = spec;
    plain.gableSides.clear();
    const std::vector<int> made = roofGableSides(plain);
    if (points.size() > 4 || std::set<int>(made.begin(), made.end()) != std::set<int>(spec.gableSides.begin(), spec.gableSides.end()))
      return slantedRoof(spec, points, riseGiven);
  }
  // Its frame: along the first side. Every side must run along the frame.
  Frame frame;
  frame.u = gp_Vec(points[0], points[1]).Normalized();
  frame.v = gp_Vec(-frame.u.Y(), frame.u.X(), 0);
  std::vector<std::pair<double, double>> poly;
  for (const gp_Pnt& p : points) poly.push_back({gp_Vec(p.XYZ()).Dot(frame.u), gp_Vec(p.XYZ()).Dot(frame.v)});
  for (std::size_t i = 0; i < poly.size(); ++i) {
    const auto& p = poly[i];
    const auto& q = poly[(i + 1) % poly.size()];
    const double da = std::abs(q.first - p.first), db = std::abs(q.second - p.second);
    if (std::min(da, db) > 0.01) return slantedRoof(spec, points, riseGiven);  // a slanted side
    if (std::max(da, db) < 1.0) return R::failure("Two roof outline corners coincide");
  }
  // Snap to exact lines (a side 0.005 off would make slivers).
  const std::vector<double> as = [&] {
    std::vector<double> v;
    for (const auto& p : poly) v.push_back(p.first);
    return distinct(v);
  }();
  const std::vector<double> bs = [&] {
    std::vector<double> v;
    for (const auto& p : poly) v.push_back(p.second);
    return distinct(v);
  }();
  if (as.size() < 2 || bs.size() < 2) return R::failure("The roof outline encloses nothing");
  // Cells of the grid through its corners that lie inside it.
  const std::size_t na = as.size() - 1, nb = bs.size() - 1;
  std::vector<std::vector<bool>> in(na, std::vector<bool>(nb, false));
  double cellArea = 0.0;
  for (std::size_t i = 0; i < na; ++i)
    for (std::size_t j = 0; j < nb; ++j) {
      in[i][j] = insidePolygon(poly, (as[i] + as[i + 1]) / 2, (bs[j] + bs[j + 1]) / 2);
      if (in[i][j]) cellArea += (as[i + 1] - as[i]) * (bs[j + 1] - bs[j]);
    }
  double outlineArea = 0.0;
  for (std::size_t i = 0; i < poly.size(); ++i) {
    const auto& p = poly[i];
    const auto& q = poly[(i + 1) % poly.size()];
    outlineArea += p.first * q.second - q.first * p.second;
  }
  outlineArea = std::abs(outlineArea) / 2;
  if (outlineArea < 1.0 || std::abs(outlineArea - cellArea) > 1e-6 * std::max(1.0, outlineArea))
    return R::failure("The roof outline crosses itself");
  // The largest rectangles in it (none inside another): each gets a simple roof, and together
  // they are the roof of the whole outline, valleys included.
  auto filled = [&](std::size_t i0, std::size_t i1, std::size_t j0, std::size_t j1) {
    for (std::size_t i = i0; i <= i1; ++i)
      for (std::size_t j = j0; j <= j1; ++j)
        if (!in[i][j]) return false;
    return true;
  };
  std::vector<Rect> rects;
  for (std::size_t i0 = 0; i0 < na; ++i0)
    for (std::size_t i1 = i0; i1 < na; ++i1)
      for (std::size_t j0 = 0; j0 < nb; ++j0)
        for (std::size_t j1 = j0; j1 < nb; ++j1) {
          if (!filled(i0, i1, j0, j1)) continue;
          const bool grows = (i0 > 0 && filled(i0 - 1, i1, j0, j1)) || (i1 + 1 < na && filled(i0, i1 + 1, j0, j1)) ||
                             (j0 > 0 && filled(i0, i1, j0 - 1, j1)) || (j1 + 1 < nb && filled(i0, i1, j0, j1 + 1));
          if (!grows) rects.push_back({as[i0], as[i1 + 1], bs[j0], bs[j1 + 1]});
        }
  if (rects.empty()) return R::failure("The roof outline encloses nothing");
  if (rects.size() > 40) return R::failure("The roof outline has too many steps");

  const double slope = spec.pitch / 10.0;
  const double rise = riseGiven > 0 ? riseGiven : spec.thickness * std::sqrt(1.0 + slope * slope);  // upright
  RoofShape out;
  out.parts = static_cast<int>(rects.size());
  std::vector<TopoDS_Shape> bodies;
  double lowest = spec.height;
  if (spec.kind == "shed") {
    // One plane over everything, falling towards the side nearest the given direction.
    const gp_Vec fall(spec.fallX, spec.fallY, 0);
    if (fall.Magnitude() < 1e-9) return R::failure("Give the direction the shed roof falls towards");
    const double fa = fall.Dot(frame.u), fb = fall.Dot(frame.v);
    const bool alongA = std::abs(fa) >= std::abs(fb);  // the fall runs along a
    const double sign = (alongA ? fa : fb) > 0 ? 1.0 : -1.0;
    // The low wall line: the outline's extreme on the fall side.
    const double lowLine = alongA ? (sign > 0 ? as.back() : as.front()) : (sign > 0 ? bs.back() : bs.front());
    auto under = [&](double t) { return spec.height + slope * (lowLine - t) * sign; };  // t: coordinate along the fall
    const double t0all = (alongA ? as.front() : bs.front()) - spec.eave, t1all = (alongA ? as.back() : bs.back()) + spec.eave;
    lowest = std::min(under(t0all), under(t1all));
    // Well below the lowest edge: the lifted copy of the body must still reach under it.
    const double base = lowest - rise - 100.0;
    for (const Rect& r : rects) {
      const double t0 = (alongA ? r.a0 : r.b0) - spec.eave, t1 = (alongA ? r.a1 : r.b1) + spec.eave;
      const double c0 = (alongA ? r.b0 : r.a0) - spec.gableEave, c1 = (alongA ? r.b1 : r.a1) + spec.gableEave;
      auto p = [&](double t, double z) { return alongA ? frame.at(t, c0, z) : frame.at(c0, t, z); };
      auto body = prism({p(t0, base), p(t1, base), p(t1, under(t1)), p(t0, under(t0))}, (alongA ? frame.v : frame.u) * (c1 - c0));
      if (!body) return R::failure(body.error());
      bodies.push_back(body.value());
    }
  } else {
    lowest = spec.height - slope * spec.eave;
    // Well below the lowest edge: the lifted copy of the body must still reach under it.
    const double base = lowest - rise - 100.0;
    for (const Rect& r : rects) {
      const double la = r.a1 - r.a0, lb = r.b1 - r.b0;
      bool alongA = la >= lb - 0.01;  // the ridge along the longer side
      if (spec.kind == "gable") {
        if (rects.size() == 1 && spec.ridge == "short" && std::abs(la - lb) > 0.01) alongA = !alongA;
        // Eaves across the ridge, gable overhang along it.
        const Rect grown = alongA ? Rect{r.a0 - spec.gableEave, r.a1 + spec.gableEave, r.b0 - spec.eave, r.b1 + spec.eave}
                                  : Rect{r.a0 - spec.eave, r.a1 + spec.eave, r.b0 - spec.gableEave, r.b1 + spec.gableEave};
        auto body = ridgeBody(frame, grown, alongA, slope, lowest, base);
        if (!body) return R::failure(body.error());
        bodies.push_back(body.value());
      } else {
        // Hip: what is under both the roof ridged one way and the roof ridged the other way.
        const Rect grown{r.a0 - spec.eave, r.a1 + spec.eave, r.b0 - spec.eave, r.b1 + spec.eave};
        auto one = ridgeBody(frame, grown, true, slope, lowest, base);
        auto other = ridgeBody(frame, grown, false, slope, lowest, base);
        if (!one || !other) return R::failure(one ? other.error() : one.error());
        auto body = booleanCombine(BooleanOp::Intersect, {one.value(), other.value()});
        if (!body) return R::failure("Hip roof could not be built: " + body.error());
        bodies.push_back(body.value());
      }
    }
  }
  TopoDS_Shape under = bodies.front();
  if (bodies.size() > 1) {
    auto all = booleanCombine(BooleanOp::Union, bodies);
    if (!all) return R::failure("Roof parts could not be joined: " + all.error());
    under = all.value();
  }
  // The roof: the same body lifted by the thickness, less the body itself.
  gp_Trsf lift;
  lift.SetTranslation(gp_Vec(0, 0, rise));
  const TopoDS_Shape lifted = BRepBuilderAPI_Transform(under, lift, Standard_True).Shape();
  auto roof = booleanCombine(BooleanOp::Subtract, {lifted, under});
  if (!roof) return R::failure("Roof could not be built: " + roof.error());
  int solids = 0;
  for (TopExp_Explorer e(roof.value(), TopAbs_SOLID); e.More(); e.Next()) ++solids;
  if (solids != 1 || !BRepCheck_Analyzer(roof.value()).IsValid()) return R::failure("Roof could not be built as one solid");
  out.solid = roof.value();
  // Seen from above the roof covers the outline grown by its overhangs; every part of its
  // upper surface has the same slope.
  out.planArea = volume(out.solid) / rise;
  out.slopeArea = out.planArea * std::sqrt(1.0 + slope * slope);
  const Bnd_Box box = exactBounds(out.solid);
  out.ridgeHeight = box.CornerMax().Z();
  out.eaveHeight = box.CornerMin().Z();
  return out;
}
}  // namespace

}  // namespace sbr::geom
