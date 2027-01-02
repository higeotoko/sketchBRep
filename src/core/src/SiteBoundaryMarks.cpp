// Lane siteplan1 (docs/lanes/siteplan1.md): the marks at the site boundary's points on the site's drawings.
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "DrawingInternal.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/SiteMarkers.h"

namespace sbr::draw::detail {
namespace {
constexpr double kPi = 3.14159265358979323846;

struct Turn {  // at a point: the circle through it and its two neighbours, and how much the outline turns there
  bool bends = false;
  gp_Pnt2d centre;
  double radius = 0, angle = 0;
};
Turn turnAt(const gp_Pnt2d& p, const gp_Pnt2d& q, const gp_Pnt2d& r) {
  Turn out;
  const gp_Vec2d a(p, q), b(q, r);
  if (a.Magnitude() < 1e-6 || b.Magnitude() < 1e-6) return out;
  out.angle = std::atan2(a.Crossed(b), a.Dot(b));
  // a curve's points: a little turn each (a straight side's own point has none, a corner more)
  if (std::abs(out.angle) < 0.5 * kPi / 180 || std::abs(out.angle) > 30.5 * kPi / 180) return out;
  const gp_Vec2d c(p, r);
  const double d = 2 * a.Crossed(c);
  if (std::abs(d) < 1e-9) return out;
  const double aa = a.SquareMagnitude(), cc = c.SquareMagnitude();
  out.centre = gp_Pnt2d(p.X() + (c.Y() * aa - a.Y() * cc) / d, p.Y() + (a.X() * cc - c.X() * aa) / d);
  out.radius = out.centre.Distance(q);
  out.bends = true;
  return out;
}
bool oneCurve(const Turn& a, const Turn& b) {
  return a.bends && b.bends && a.angle * b.angle > 0 && a.centre.Distance(b.centre) < 0.03 * std::min(a.radius, b.radius) &&
         std::abs(a.radius - b.radius) < 0.03 * std::min(a.radius, b.radius);
}
}  // namespace

std::vector<BoundaryMarkAt> boundaryMarks(const doc::Document& document, bool arcs) {
  const auto rows = doc::siteBoundaryRows(document).rows;
  const std::size_t n = rows.size();
  std::vector<BoundaryMarkAt> out;
  if (n < 3) return out;
  const auto at = [&](std::size_t i) { return gp_Pnt2d(rows[i % n].at.X(), rows[i % n].at.Y()); };
  std::vector<Turn> turns;
  for (std::size_t i = 0; i < n; ++i) turns.push_back(turnAt(at(i + n - 1), at(i), at(i + 1)));
  for (std::size_t i = 0; i < n; ++i) {
    const std::string& marker = rows[i].marker;
    // A curve given as short sides: its points between the ends have no mark (unless a marker is given there).
    if (!arcs && marker.empty() && (oneCurve(turns[i], turns[(i + 1) % n]) || oneCurve(turns[i], turns[(i + n - 1) % n]))) continue;
    BoundaryMarkAt mark;
    mark.at = at(i);
    if (marker == "concrete" || marker == "stone" || marker == "plastic") mark.kind = BoundaryMark::Post;
    if (marker == "metal" || marker == "nail" || marker == "carved") mark.kind = BoundaryMark::Metal;
    out.push_back(mark);
  }
  return out;
}

const char* boundaryMarkSymbol(BoundaryMark kind) {
  return kind == BoundaryMark::Post ? "boundary_post" : kind == BoundaryMark::Metal ? "boundary_metal" : "boundary_point";
}

std::vector<Item> boundaryMarkItems(const gp_Pnt2d& at, BoundaryMark kind, double paperScale) {
  const double r = kBoundaryMarkMm * paperScale;
  std::vector<Item> out;
  const auto add = [&](Item::Kind shape, std::vector<gp_Pnt2d> points) {
    Item i;
    i.kind = shape;
    i.pen = Pen::Visible;
    i.width = 0.18;
    i.points = std::move(points);
    i.closed = i.points.size() > 2;
    out.push_back(std::move(i));
  };
  const auto p = [&](double x, double y) { return gp_Pnt2d(at.X() + x * r, at.Y() + y * r); };
  if (kind == BoundaryMark::Post) {
    add(Item::Kind::Polyline, {p(-1, -1), p(1, -1), p(1, 1), p(-1, 1)});
    add(Item::Kind::Line, {p(-1, 0), p(1, 0)});
    add(Item::Kind::Line, {p(0, -1), p(0, 1)});
    return out;
  }
  add(Item::Kind::Arc, {});
  out.back().centre = at;
  out.back().radius = r;
  out.back().sweep = 2 * kPi;
  if (kind == BoundaryMark::Metal) {
    const double d = std::sqrt(0.5);
    add(Item::Kind::Line, {p(-d, -d), p(d, d)});
    add(Item::Kind::Line, {p(-d, d), p(d, -d)});
  }
  return out;
}

void cutLinesAtBoundaryMarks(std::vector<Item>& items, const std::vector<BoundaryMarkAt>& marks, double paperScale) {
  if (marks.empty()) return;
  const double r = kBoundaryMarkMm * paperScale;
  // The part of a side within a mark, along it (0 to 1).
  const auto within = [&](const BoundaryMarkAt& m, const gp_Pnt2d& a, const gp_Pnt2d& b) -> std::optional<std::pair<double, double>> {
    const gp_Vec2d d(a, b), f(m.at, a);
    double lo = 0, hi = 1;
    if (m.kind == BoundaryMark::Post) {
      for (const auto& [v, from] : {std::pair{d.X(), f.X()}, std::pair{d.Y(), f.Y()}}) {
        if (std::abs(v) < 1e-9) {
          if (std::abs(from) >= r) return std::nullopt;
          continue;
        }
        const double t0 = (-r - from) / v, t1 = (r - from) / v;
        lo = std::max(lo, std::min(t0, t1)), hi = std::min(hi, std::max(t0, t1));
      }
    } else {
      const double aa = d.SquareMagnitude(), bb = f.Dot(d), root = bb * bb - aa * (f.SquareMagnitude() - r * r);
      if (aa < 1e-12 || root <= 0) return std::nullopt;
      lo = std::max(lo, (-bb - std::sqrt(root)) / aa), hi = std::min(hi, (-bb + std::sqrt(root)) / aa);
    }
    if (hi - lo < 1e-9) return std::nullopt;
    return std::pair{lo, hi};
  };
  std::vector<Item> kept;
  kept.reserve(items.size());
  for (Item& i : items) {
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const gp_Pnt2d& p : i.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    const bool lines = (i.kind == Item::Kind::Line || i.kind == Item::Kind::Polyline) && i.points.size() >= 2;
    // A symbol (a mark itself, a basin, a tick of a fence) stays whole.
    const bool near = lines && std::hypot(x1 - x0, y1 - y0) > 4 * r && std::any_of(marks.begin(), marks.end(), [&](const BoundaryMarkAt& m) {
      return m.at.X() > x0 - r && m.at.X() < x1 + r && m.at.Y() > y0 - r && m.at.Y() < y1 + r;
    });
    if (!near) {
      kept.push_back(std::move(i));
      continue;
    }
    std::vector<gp_Pnt2d> path = i.points;
    if (i.closed) path.push_back(path.front());
    std::vector<std::vector<gp_Pnt2d>> runs(1, {path.front()});
    bool cut = false;
    for (std::size_t k = 0; k + 1 < path.size(); ++k) {
      const gp_Pnt2d &a = path[k], &b = path[k + 1];
      std::vector<std::pair<double, double>> gaps;
      for (const BoundaryMarkAt& m : marks)
        if (const auto gap = within(m, a, b)) gaps.push_back(*gap);
      std::sort(gaps.begin(), gaps.end());
      const auto on = [&](double t) { return gp_Pnt2d(a.XY() + (b.XY() - a.XY()) * t); };
      for (const auto& [lo, hi] : gaps) {
        cut = true;
        if (lo > 1e-9) runs.back().push_back(on(lo));
        runs.push_back({});
        if (hi < 1 - 1e-9) runs.back().push_back(on(hi));
      }
      if (gaps.empty() || gaps.back().second < 1 - 1e-9) runs.back().push_back(b);
    }
    if (!cut) {
      kept.push_back(std::move(i));
      continue;
    }
    // (a closed line's first and last runs are one where its first point is in no mark)
    if (i.closed && runs.size() > 1 && !runs.front().empty() && !runs.back().empty() && runs.back().back().Distance(path.front()) < 1e-6 &&
        runs.front().front().Distance(path.front()) < 1e-6) {
      runs.back().insert(runs.back().end(), runs.front().begin() + 1, runs.front().end());
      runs.front().clear();
    }
    for (auto& run : runs) {
      if (run.size() < 2) continue;
      double length = 0;
      for (std::size_t k = 0; k + 1 < run.size(); ++k) length += run[k].Distance(run[k + 1]);
      if (length < 1e-6) continue;
      Item piece = i;
      piece.kind = run.size() == 2 && i.kind == Item::Kind::Line ? Item::Kind::Line : Item::Kind::Polyline;
      piece.closed = false;
      piece.points = std::move(run);
      kept.push_back(std::move(piece));
    }
  }
  items = std::move(kept);
}

}  // namespace sbr::draw::detail
