// Lane plainplan1 (docs/lanes/plainplan1.md): a wall as an 展開図 shows it: the room's inner outline thick, what is on and before
// the wall thin, nothing of what the walls and the floors are made of (that is the sections'). And the plain fronts and sides of the
// fixtures the model has as sizes alone.
#include <algorithm>
#include <cmath>

#include "InteriorRooms.h"

namespace sbr::doc::interior {
namespace {
using draw::Item;
using draw::Pen;

double apart(const gp_Pnt2d& p, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  const gp_Vec2d way(a, b);
  const double length = way.Magnitude();
  if (length < 1e-9) return p.Distance(a);
  const double t = std::clamp(gp_Vec2d(a, p).Dot(way) / (length * length), 0.0, 1.0);
  return p.Distance(a.Translated(way * t));
}
bool inside(const std::vector<gp_Pnt2d>& outline, const gp_Pnt2d& p) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt2d &a = outline[i], &b = outline[j];
    if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
}  // namespace

std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> partsOf(const gp_Pnt2d& a, const gp_Pnt2d& b, const std::vector<gp_Pnt2d>& outline, bool within) {
  std::vector<double> at{0.0, 1.0};
  const double dx = b.X() - a.X(), dy = b.Y() - a.Y();
  for (std::size_t i = 0; i < outline.size(); ++i) {
    const gp_Pnt2d &p = outline[i], &q = outline[(i + 1) % outline.size()];
    const double ex = q.X() - p.X(), ey = q.Y() - p.Y(), cross = dx * ey - dy * ex;
    if (std::abs(cross) < 1e-9) continue;
    const double t = ((p.X() - a.X()) * ey - (p.Y() - a.Y()) * ex) / cross, s = ((p.X() - a.X()) * dy - (p.Y() - a.Y()) * dx) / cross;
    if (t > 0 && t < 1 && s > -1e-9 && s < 1 + 1e-9) at.push_back(t);
  }
  std::sort(at.begin(), at.end());
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out;
  const auto point = [&](double t) { return gp_Pnt2d(a.X() + dx * t, a.Y() + dy * t); };
  for (std::size_t k = 0; k + 1 < at.size(); ++k) {
    if (at[k + 1] - at[k] < 1e-9 || inside(outline, point((at[k] + at[k + 1]) / 2)) != within) continue;
    if (!out.empty() && out.back().second.Distance(point(at[k])) < 1e-6) out.back().second = point(at[k + 1]);
    else out.push_back({point(at[k]), point(at[k + 1])});
  }
  return out;
}

void faceOnly(draw::View& view, const std::vector<gp_Pnt2d>& outline, const std::vector<bool>& drawn) {
  std::vector<Item> kept;
  const auto onEdge = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
    for (std::size_t i = 0; i < outline.size(); ++i)
      if (const gp_Pnt2d &p = outline[i], &q = outline[(i + 1) % outline.size()]; apart(a, p, q) < 6.0 && apart(b, p, q) < 6.0) return true;
    return false;
  };
  for (Item& i : view.items) {
    if (i.kind == Item::Kind::Fill || i.pen == Pen::Hatch || i.pen == Pen::Fill || i.pen == Pen::Insulation) continue;
    if (i.kind == Item::Kind::Arc) {
      if (inside(outline, i.centre)) kept.push_back(std::move(i));
      continue;
    }
    if (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) {
      if (!i.points.empty() && inside(outline, i.points.front())) kept.push_back(std::move(i));
      continue;
    }
    for (std::size_t k = 0; k + (i.closed ? 0 : 1) < i.points.size(); ++k)
      for (const auto& [a, b] : partsOf(i.points[k], i.points[(k + 1) % i.points.size()], outline, true)) {
        if (a.Distance(b) < 0.5 || onEdge(a, b)) continue;
        Item part;
        part.kind = Item::Kind::Line;
        part.pen = i.pen == Pen::Cut ? Pen::Visible : i.pen;  // what the cut meets in the room: its outline, thin
        part.width = i.pen == Pen::Cut ? 0.0 : i.width;
        part.dash = i.dash;
        part.legend = i.legend;
        part.points = {a, b};
        kept.push_back(std::move(part));
      }
  }
  for (std::size_t i = 0; i < outline.size(); ++i) {
    if (i < drawn.size() && !drawn[i]) continue;
    Item edge;
    edge.kind = Item::Kind::Line;
    edge.pen = Pen::Visible;
    edge.width = kFaceLine;
    edge.points = {outline[i], outline[(i + 1) % outline.size()]};
    if (edge.points[0].Distance(edge.points[1]) > 0.5) kept.push_back(std::move(edge));
  }
  view.items = std::move(kept);
  view.hatchPatterns.clear();
}

std::vector<std::vector<gp_Pnt2d>> fixtureFace(const std::string& kind, FixtureSide side, double w, double h) {
  std::vector<std::vector<gp_Pnt2d>> out;
  const auto box = [&](double x0, double y0, double x1, double y1) {
    out.push_back({gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y0), gp_Pnt2d(x1, y1), gp_Pnt2d(x0, y1), gp_Pnt2d(x0, y0)});
  };
  const auto line = [&](double x0, double y0, double x1, double y1) { out.push_back({gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1)}); };
  const bool front = side == FixtureSide::Front;
  if (kind == "toilet" && w > 200.0 && h > 300.0) {
    const double seat = std::min(420.0, h * 0.6);
    if (front || side == FixtureSide::Back) {
      const double half = std::min(w, 380.0) / 2, c = w / 2;
      if (h > seat + 80.0) box(c - half, seat, c + half, h);                              // the tank
      out.push_back({gp_Pnt2d(c - half, seat), gp_Pnt2d(c - half * 0.92, seat * 0.72), gp_Pnt2d(c - half * 0.6, seat * 0.3), gp_Pnt2d(c - half * 0.55, 0),
                     gp_Pnt2d(c + half * 0.55, 0), gp_Pnt2d(c + half * 0.6, seat * 0.3), gp_Pnt2d(c + half * 0.92, seat * 0.72), gp_Pnt2d(c + half, seat), gp_Pnt2d(c - half, seat)});
      line(c - half, seat - 40.0, c + half, seat - 40.0);  // the seat
    } else {  // its back at x = 0
      const double tank = w * 0.3;
      if (h > seat + 80.0) box(0, seat, tank, h);
      out.push_back({gp_Pnt2d(0, 0), gp_Pnt2d(0, seat), gp_Pnt2d(w, seat), gp_Pnt2d(w * 0.97, seat * 0.75), gp_Pnt2d(w * 0.8, seat * 0.4), gp_Pnt2d(w * 0.72, 0), gp_Pnt2d(0, 0)});
      line(tank, seat - 40.0, w, seat - 40.0);
      if (side == FixtureSide::BackRight)
        for (auto& run : out)
          for (gp_Pnt2d& p : run) p.SetX(w - p.X());
    }
    return out;
  }
  box(0, 0, w, h);
  if (kind == "kitchen" && h > 600.0) {
    line(0, h - 40.0, w, h - 40.0);  // the counter
    if (!front) return out;
    line(0, 90.0, w, 90.0);          // the toe
    const int doors = std::max(1, static_cast<int>(std::lround(w / 750.0)));
    for (int k = 1; k < doors; ++k) line(w * k / doors, 90.0, w * k / doors, h - 40.0);
    line(0, h - 240.0, w, h - 240.0);  // the upper drawers
  } else if (kind == "washbasin" && h > 500.0) {
    const double top = h > 1300.0 ? 780.0 : h;
    if (h > 1300.0) line(0, top, w, top);
    line(0, top - 150.0, w, top - 150.0);  // the bowl's front
    if (!front) return out;
    line(0, 80.0, w, 80.0);
    line(w / 2, 80.0, w / 2, top - 150.0);
    if (h > 1300.0) box(40.0, top + 200.0, std::max(80.0, w - 40.0), h - 60.0);  // the mirror
  }
  return out;
}
}  // namespace sbr::doc::interior
