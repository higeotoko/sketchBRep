// Lane rebardraw1: the bars' real shapes (RebarShapes.h).
#include "sbr/draw/RebarShapes.h"

#include <algorithm>
#include <cmath>

#include <gp_Vec2d.hxx>

namespace sbr::draw {
namespace {

constexpr double kStep = M_PI / 18;  // an arc's pieces

gp_Vec2d unit(const gp_Pnt2d& a, const gp_Pnt2d& b) {
  gp_Vec2d v(a, b);
  const double l = v.Magnitude();
  return l > 1e-9 ? v / l : gp_Vec2d(1, 0);
}
gp_Vec2d leftOf(const gp_Vec2d& v) { return {-v.Y(), v.X()}; }
gp_Pnt2d plus(const gp_Pnt2d& p, const gp_Vec2d& v) { return p.Translated(v); }

// From `from` going along `way`, an arc of `radius` (to the centre line) to the left or the right by `angle`.
void arc(std::vector<gp_Pnt2d>& out, const gp_Pnt2d& from, const gp_Vec2d& way, double radius, double angle, bool left, gp_Vec2d& after) {
  const gp_Vec2d side = left ? leftOf(way) : -leftOf(way);
  const gp_Pnt2d centre = plus(from, side * radius);
  const int n = std::max(2, static_cast<int>(std::ceil(angle / kStep)));
  for (int k = 1; k <= n; ++k) {
    const double t = angle * k / n;
    out.push_back(plus(plus(centre, -side * (radius * std::cos(t))), way * (radius * std::sin(t))));
  }
  after = way * std::cos(angle) + side * std::sin(angle);
}

double hookAngle(BarEnd e) {
  return e == BarEnd::Hook90 ? M_PI / 2 : e == BarEnd::Hook135 ? M_PI * 3 / 4 : e == BarEnd::Hook180 ? M_PI : 0.0;
}

double segmentGap(const gp_Pnt2d& p, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  const gp_Vec2d ab(a, b), ap(a, p);
  const double l2 = ab.SquareMagnitude();
  const double t = l2 > 1e-12 ? std::clamp(ap.Dot(ab) / l2, 0.0, 1.0) : 0.0;
  return p.Distance(plus(a, ab * t));
}

bool inside(const gp_Pnt2d& p, const std::vector<gp_Pnt2d>& loop) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].Y() > p.Y()) != (loop[j].Y() > p.Y()) &&
        p.X() < (loop[j].X() - loop[i].X()) * (p.Y() - loop[i].Y()) / (loop[j].Y() - loop[i].Y()) + loop[i].X())
      in = !in;
  return in;
}

bool cross(const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c, const gp_Pnt2d& d) {
  const auto side = [](const gp_Pnt2d& p, const gp_Pnt2d& q, const gp_Pnt2d& r) { return gp_Vec2d(p, q).Crossed(gp_Vec2d(p, r)); };
  return side(a, b, c) * side(a, b, d) < 0 && side(c, d, a) * side(c, d, b) < 0;
}

}  // namespace

BarShape barFromSide(const BarPath& path, bool ribs) {
  BarShape out;
  out.dia = path.dia;
  std::vector<gp_Pnt2d> corners;
  for (const gp_Pnt2d& p : path.points)
    if (corners.empty() || corners.back().Distance(p) > 1e-6) corners.push_back(p);
  if (corners.size() < 2 || path.dia <= 0) return out;
  const double radius = std::max(0.0, path.bendRadius) + path.dia / 2;  // to the centre line
  std::vector<gp_Pnt2d>& c = out.centre;
  c.push_back(corners.front());
  for (std::size_t k = 1; k + 1 < corners.size(); ++k) {
    const gp_Vec2d in = unit(corners[k - 1], corners[k]), on = unit(corners[k], corners[k + 1]);
    const double turn = std::atan2(in.Crossed(on), in.Dot(on)), angle = std::abs(turn);
    if (angle < 1e-6) continue;
    // The room on either side: all of an end's straight part, half of one between two bends.
    const double before = corners[k - 1].Distance(corners[k]) * (k == 1 ? 1.0 : 0.5);
    const double after = corners[k].Distance(corners[k + 1]) * (k + 2 == corners.size() ? 1.0 : 0.5);
    const double half = std::tan(std::min(angle, M_PI - 0.01) / 2);
    const double r = std::min(radius, std::min(before, after) / half);
    const gp_Pnt2d from = plus(corners[k], -in * (r * half));
    if (c.back().Distance(from) > 1e-6) c.push_back(from);
    gp_Vec2d way;
    arc(c, from, in, r, angle, turn > 0, way);
  }
  if (c.back().Distance(corners.back()) > 1e-6) c.push_back(corners.back());
  const auto hook = [&](std::vector<gp_Pnt2d>& line, BarEnd end, bool left, double tail) {
    if (end == BarEnd::Straight) return;
    const gp_Vec2d way = unit(line[line.size() - 2], line.back());
    gp_Vec2d after;
    arc(line, gp_Pnt2d(line.back()), way, radius, hookAngle(end), left, after);
    if (tail > 1e-6) line.push_back(plus(line.back(), after * tail));
  };
  hook(c, path.end, path.endLeft, path.endTail);
  if (path.start != BarEnd::Straight) {
    std::reverse(c.begin(), c.end());
    hook(c, path.start, path.startLeft, path.startTail);
    std::reverse(c.begin(), c.end());
  }
  // The two sides, square to the centre line (to the middle of the turn at a piece's end).
  std::vector<gp_Pnt2d> left, right;
  const double h = path.dia / 2;
  for (std::size_t k = 0; k < c.size(); ++k) {
    const gp_Vec2d in = k > 0 ? unit(c[k - 1], c[k]) : unit(c[0], c[1]);
    const gp_Vec2d on = k + 1 < c.size() ? unit(c[k], c[k + 1]) : in;
    gp_Vec2d n = leftOf(in) + leftOf(on);
    const double l = n.Magnitude();
    n = l > 1e-9 ? n / l : leftOf(in);
    const double reach = h / std::max(0.5, n.Dot(leftOf(in)));
    left.push_back(plus(c[k], n * reach));
    right.push_back(plus(c[k], -n * reach));
    if (k > 0) out.length += c[k - 1].Distance(c[k]);
  }
  out.outline = left;
  out.outline.insert(out.outline.end(), right.rbegin(), right.rend());
  if (ribs && path.deformed) {
    // The ribs' spacing here is only how the drawing tells a deformed bar from a round one, not a measure of it.
    const double pitch = path.dia * 0.7, lean = path.dia * 0.12;
    double next = pitch, at = 0.0;
    for (std::size_t k = 1; k < c.size(); ++k) {
      const double l = c[k - 1].Distance(c[k]);
      const gp_Vec2d way = unit(c[k - 1], c[k]), n = leftOf(way);
      for (; next <= at + l; next += pitch) {
        if (next > out.length - pitch / 2) break;
        const gp_Pnt2d p = plus(c[k - 1], way * (next - at));
        out.ribs.push_back({plus(p, n * h - way * lean), plus(p, -n * h + way * lean)});
      }
      at += l;
    }
  }
  return out;
}

BarShape barCut(const gp_Pnt2d& at, double dia) {
  BarShape out;
  out.dia = dia;
  out.cut = true;
  out.centre = {at};
  constexpr int n = 24;
  for (int k = 0; k < n; ++k) out.outline.push_back(gp_Pnt2d(at.X() + dia / 2 * std::cos(2 * M_PI * k / n), at.Y() + dia / 2 * std::sin(2 * M_PI * k / n)));
  return out;
}

double barGap(const BarShape& a, const BarShape& b) {
  double least = 1e300;
  const auto pieces = [](const BarShape& s) {
    std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out;
    if (s.centre.size() == 1) out.push_back({s.centre[0], s.centre[0]});
    for (std::size_t k = 0; k + 1 < s.centre.size(); ++k) out.push_back({s.centre[k], s.centre[k + 1]});
    return out;
  };
  for (const auto& [p, q] : pieces(a))
    for (const auto& [r, t] : pieces(b)) {
      if (cross(p, q, r, t)) return -(a.dia + b.dia) / 2;
      least = std::min({least, segmentGap(p, r, t), segmentGap(q, r, t), segmentGap(r, p, q), segmentGap(t, p, q)});
    }
  return least - (a.dia + b.dia) / 2;
}

double barCover(const BarShape& bar, const std::vector<gp_Pnt2d>& concrete, const std::vector<std::size_t>& open) {
  double least = 1e300;
  bool out = false;
  for (const gp_Pnt2d& p : bar.centre) {
    // (an end on an open edge is where the drawing is broken off, not out of the concrete)
    const bool onward = std::any_of(open.begin(), open.end(), [&](std::size_t k) { return segmentGap(p, concrete[k], concrete[(k + 1) % concrete.size()]) < 1e-6; });
    out = out || (!onward && !inside(p, concrete));
    for (std::size_t i = 0; i < concrete.size(); ++i) {
      if (std::find(open.begin(), open.end(), i) != open.end()) continue;
      least = std::min(least, segmentGap(p, concrete[i], concrete[(i + 1) % concrete.size()]));
    }
  }
  return out ? -least - bar.dia / 2 : least - bar.dia / 2;
}

}  // namespace sbr::draw
