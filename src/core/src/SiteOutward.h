#pragma once
// Lane houses3 (家 B-2): which way is out of the site at one of its boundary lines. By the way round of the outline, not by
// the middle of its corners: on a 旗竿地 (or an L) that middle is beyond some of the sides, and their dimensions were put
// inside the site and the distances to them left out.
#include <algorithm>
#include <cmath>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

namespace sbr::doc::detail {
// `outline`: the site's corners in order (either way round). a-b: one of its sides, or a line along one (a setback line): the
// side it is along and nearest to tells. Horizontal, of length 1.
inline gp_Vec siteOutward(const std::vector<gp_Pnt>& outline, const gp_Pnt& a, const gp_Pnt& b) {
  const std::size_t n = outline.size();
  double twice = 0, cx = 0, cy = 0;
  for (std::size_t i = 0; i < n; ++i) {
    const gp_Pnt &p = outline[i], &q = outline[(i + 1) % n];
    twice += p.X() * q.Y() - q.X() * p.Y();
    cx += p.X() / static_cast<double>(n), cy += p.Y() / static_cast<double>(n);
  }
  const double mx = (a.X() + b.X()) / 2, my = (a.Y() + b.Y()) / 2;
  const double ux = b.X() - a.X(), uy = b.Y() - a.Y(), ul = std::hypot(ux, uy);
  if (ul < 1e-9) return gp_Vec(0, 0, 0);
  double best = 1e300;
  gp_Vec out(uy / ul, -ux / ul, 0);
  if (out.X() * (mx - cx) + out.Y() * (my - cy) < 0) out.Reverse();  // no side along it: away from the middle
  for (std::size_t i = 0; i < n; ++i) {
    const gp_Pnt &p = outline[i], &q = outline[(i + 1) % n];
    const double ex = q.X() - p.X(), ey = q.Y() - p.Y(), el = std::hypot(ex, ey);
    if (el < 1e-6 || std::abs(ex * uy - ey * ux) / (el * ul) > 0.02) continue;
    const double t = std::clamp(((mx - p.X()) * ex + (my - p.Y()) * ey) / (el * el), 0.0, 1.0);
    const double away = std::hypot(mx - p.X() - t * ex, my - p.Y() - t * ey);
    if (away >= best - 1e-6) continue;
    best = away;
    // square to a-b itself, on the side the outline's way round puts outside
    const double ox = twice > 0 ? ey : -ey, oy = twice > 0 ? -ex : ex;
    gp_Vec square(uy / ul, -ux / ul, 0);
    if (square.X() * ox + square.Y() * oy < 0) square.Reverse();
    out = square;
  }
  return out;
}
}  // namespace sbr::doc::detail
