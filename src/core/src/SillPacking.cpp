// Lane drawfix3: see SillPacking.h.
#include "SillPacking.h"

#include <algorithm>
#include <cmath>

#include "DetailSheet.h"
#include "sbr/doc/ColumnCheck.h"

namespace sbr::doc::detail {
namespace {
constexpr double kMost = 100.0;  // the frame's own limit for its sill_packing (ConstructionFrame.cpp)
bool crosses(const std::array<double, 6>& b, const gp_Ax3& frame) {
  if (b[0] > b[3]) return false;
  const gp_Pnt at = frame.Location();
  const gp_Dir n = frame.Direction();
  double lo = 1e300, hi = -1e300;
  for (const double x : {b[0], b[3]})
    for (const double y : {b[1], b[4]})
      for (const double z : {b[2], b[5]}) {
        const double d = gp_Vec(at, gp_Pnt(x, y, z)).Dot(gp_Vec(n));
        lo = std::min(lo, d), hi = std::max(hi, d);
      }
  return lo < 1.0 && hi > -1.0;
}
}  // namespace

std::string packingKind(const Document& document) {
  const std::string vent = structuralSpecsOf(document).underfloorVent;
  return vent == "airtight" ? "気密パッキン" : vent == "packing" ? "基礎パッキン（換気）" : "基礎パッキン";
}

std::vector<SillGap> sillGaps(const Document& document, const gp_Ax3& frame) {
  std::vector<SillGap> sills, tops;  // the sills' cut boxes; the stems' level upper edges (v0 = v1)
  for (const Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind != "sill" && kind != "foundation_stem") || !document.isVisible(o.id) || !crosses(worldBox(document, o), frame)) continue;
    for (const Points& loop : cutLoops(document.worldShape(o), frame)) {
      if (loop.size() < 3) continue;
      if (kind == "sill") {
        SillGap b{1e300, 1e300, -1e300, -1e300};
        for (const gp_Pnt2d& p : loop) b.u0 = std::min(b.u0, p.X()), b.v0 = std::min(b.v0, p.Y()), b.u1 = std::max(b.u1, p.X()), b.v1 = std::max(b.v1, p.Y());
        if (b.u1 - b.u0 > 20 && b.v1 - b.v0 > 20) sills.push_back(b);
        continue;
      }
      for (std::size_t i = 0; i < loop.size(); ++i) {
        const gp_Pnt2d &p = loop[i], &q = loop[(i + 1) % loop.size()];
        if (std::abs(p.Y() - q.Y()) < 0.5 && std::abs(p.X() - q.X()) > 1.0) tops.push_back({std::min(p.X(), q.X()), p.Y(), std::max(p.X(), q.X()), p.Y()});
      }
    }
  }
  std::sort(tops.begin(), tops.end(), [](const SillGap& a, const SillGap& b) { return a.u0 < b.u0; });
  std::vector<SillGap> out;
  for (const SillGap& s : sills) {
    const std::size_t first = out.size();
    for (const SillGap& t : tops) {
      const double u0 = std::max(s.u0, t.u0), u1 = std::min(s.u1, t.u1), gap = s.v0 - t.v0;
      if (gap < 1.0 || gap > kMost || u1 - u0 < 20.0) continue;
      if (out.size() > first && std::abs(out.back().v0 - t.v0) < 0.5 && u0 <= out.back().u1 + 1.0) out.back().u1 = std::max(out.back().u1, u1);
      else out.push_back({u0, t.v0, u1, s.v0});
    }
  }
  return out;
}

std::optional<NamedPacking> drawSillPacking(const Document& document, const gp_Ax3& frame, draw::View& view, const std::array<double, 4>& window, double paperScale,
                                            const gp_Pnt2d& centre) {
  std::optional<NamedPacking> named;
  double nearest = 1e300;
  const auto add = [&](std::vector<gp_Pnt2d> points, bool closed, double width) {
    draw::Item i;
    i.kind = draw::Item::Kind::Polyline;
    i.pen = draw::Pen::Visible;
    i.width = width;
    i.closed = closed;
    i.points = std::move(points);
    view.items.push_back(std::move(i));
  };
  for (const SillGap& g : sillGaps(document, frame)) {
    if (g.v0 < window[1] || g.v1 > window[3]) continue;
    const double u0 = std::max(g.u0, window[0]), u1 = std::min(g.u1, window[2]), h = g.v1 - g.v0;
    if (u1 - u0 < 20.0) continue;
    add({gp_Pnt2d(u0, g.v0), gp_Pnt2d(u1, g.v0), gp_Pnt2d(u1, g.v1), gp_Pnt2d(u0, g.v1)}, true, 0.18);
    for (double u = u0 - h; u < u1; u += 1.2 * paperScale) {  // the foundation's own section's mark (SectionInk: Packing)
      const double a = std::max(u, u0), b = std::min(u + h, u1);
      if (b - a > 1.0) add({gp_Pnt2d(a, g.v0 + a - u), gp_Pnt2d(b, g.v0 + b - u)}, false, 0.13);
    }
    const gp_Pnt2d mid((u0 + u1) / 2, (g.v0 + g.v1) / 2);
    if (mid.Distance(centre) >= nearest) continue;
    nearest = mid.Distance(centre);
    named = NamedPacking{mid, packingKind(document) + " " + figure(std::round(h * 10) / 10)};
  }
  return named;
}
}  // namespace sbr::doc::detail
