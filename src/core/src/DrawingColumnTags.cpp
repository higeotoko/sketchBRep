// Lane drawlabels (docs/454 §3, docs/lanes/drawlabels.md): where the column numbers of the 耐力壁配置図 and the
// 柱頭柱脚金物算定平面図 are written.
//
// The rule, as such plans are drawn by hand: a column's number is written in a small square on the column (a through
// column's square ringed). Where two columns stand so close that their squares (or a ring) would touch - a 窓柱・戸の柱
// beside a column, two columns of a short wall between openings - the main column keeps its number on it (a through
// column first, then a column, then the 窓柱・戸の柱) and the other's number is taken out to the nearest place clear of
// the lines and words of the drawing and of the other numbers, with a leader (引出線) back to a small square on its
// column. Where no such place is found near it, it stays on its column as before.
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "DrawingInternal.h"

namespace sbr::draw::detail {
namespace {

struct Box {
  double x0, y0, x1, y1;
  bool overlaps(const Box& o, double gap) const {
    return x0 - gap < o.x1 && o.x0 - gap < x1 && y0 - gap < o.y1 && o.y0 - gap < y1;
  }
  Box grown(double g) const { return {x0 - g, y0 - g, x1 + g, y1 + g}; }
};

// Whether the segment a-b passes through the box (Liang-Barsky).
bool crosses(const Box& b, const gp_Pnt2d& a, const gp_Pnt2d& c) {
  double t0 = 0.0, t1 = 1.0;
  const double dx = c.X() - a.X(), dy = c.Y() - a.Y();
  const double p[4] = {-dx, dx, -dy, dy};
  const double q[4] = {a.X() - b.x0, b.x1 - a.X(), a.Y() - b.y0, b.y1 - a.Y()};
  for (int k = 0; k < 4; ++k) {
    if (std::abs(p[k]) < 1e-12) {
      if (q[k] < 0) return false;
      continue;
    }
    const double r = q[k] / p[k];
    if (p[k] < 0) t0 = std::max(t0, r);
    else t1 = std::min(t1, r);
    if (t0 > t1) return false;
  }
  return true;
}

Item square(const gp_Pnt2d& c, double hw, double hh) {
  Item s;
  s.kind = Item::Kind::Polyline;
  s.pen = Pen::Visible;
  s.closed = true;
  s.points = {gp_Pnt2d(c.X() - hw, c.Y() - hh), gp_Pnt2d(c.X() + hw, c.Y() - hh), gp_Pnt2d(c.X() + hw, c.Y() + hh),
              gp_Pnt2d(c.X() - hw, c.Y() + hh)};
  return s;
}

}  // namespace

void placeColumnTags(View& view, std::vector<ColumnTag> tags, double sp) {
  if (tags.empty()) return;
  constexpr double kHalfHeight = 1.2;  // paper mm, the squares' half height (docs/333)
  const double gap = 0.3 * sp;
  const auto halfWidth = [&](const ColumnTag& t) { return std::max(1.2, 0.5 * static_cast<double>(t.number.size()) + 0.4) * sp; };
  const auto ringOf = [&](const ColumnTag& t) { return std::hypot(halfWidth(t), kHalfHeight * sp) * 1.1; };
  const auto footprint = [&](const ColumnTag& t, const gp_Pnt2d& c) {
    const double hw = t.through ? ringOf(t) : halfWidth(t), hh = t.through ? ringOf(t) : kHalfHeight * sp;
    return Box{c.X() - hw, c.Y() - hh, c.X() + hw, c.Y() + hh};
  };

  // What a moved number keeps off: the drawing's lines (as segments), arcs and words (as boxes).
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> segments;
  std::vector<Box> obstacles;
  for (const Item& i : view.items) {
    if (i.kind == Item::Kind::Line && i.points.size() == 2) segments.push_back({i.points[0], i.points[1]});
    else if (i.kind == Item::Kind::Polyline && i.points.size() >= 2) {
      for (std::size_t k = 0; k + 1 < i.points.size(); ++k) segments.push_back({i.points[k], i.points[k + 1]});
      if (i.closed) segments.push_back({i.points.back(), i.points.front()});
    } else if (i.kind == Item::Kind::Arc) {
      obstacles.push_back({i.centre.X() - i.radius, i.centre.Y() - i.radius, i.centre.X() + i.radius, i.centre.Y() + i.radius});
    } else if (i.kind == Item::Kind::Text && !i.text.empty() && !i.points.empty()) {
      gp_Pnt2d a, b;
      textBaseline(i, sp, a, b);
      const double h = i.height * sp;
      const double ca = std::cos(i.angle), sa = std::sin(i.angle);
      const gp_Pnt2d c(a.X() - h * sa, a.Y() + h * ca), d(b.X() - h * sa, b.Y() + h * ca);
      obstacles.push_back({std::min({a.X(), b.X(), c.X(), d.X()}), std::min({a.Y(), b.Y(), c.Y(), d.Y()}),
                           std::max({a.X(), b.X(), c.X(), d.X()}), std::max({a.Y(), b.Y(), c.Y(), d.Y()})});
    }
  }
  // The words placed on the sheet later (the walls' symbols, the N values' joints) are placed clear of these squares.

  std::vector<std::size_t> order(tags.size());
  for (std::size_t k = 0; k < order.size(); ++k) order[k] = k;
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return tags[a].rank < tags[b].rank; });

  std::vector<Box> placed;     // the numbers' squares (rings) on the drawing so far
  std::vector<std::size_t> out;  // the tags that do not fit on their columns
  // First every number that fits on its column, the main columns first.
  std::vector<bool> home(tags.size(), false);
  for (const std::size_t k : order) {
    const Box f = footprint(tags[k], tags[k].at);
    bool clear = true;
    for (const Box& p : placed) clear = clear && !f.overlaps(p, gap);
    if (!clear) {
      out.push_back(k);
      continue;
    }
    placed.push_back(f);
    home[k] = true;
  }
  // The small squares the moved numbers' columns are shown by, and the place each number goes.
  const double mark = 0.5 * sp;
  for (const std::size_t k : out) {
    placed.push_back({tags[k].at.X() - mark, tags[k].at.Y() - mark, tags[k].at.X() + mark, tags[k].at.Y() + mark});
  }
  std::vector<std::pair<std::size_t, gp_Pnt2d>> moved;
  for (const std::size_t k : out) {
    const ColumnTag& t = tags[k];
    const double hw = halfWidth(t), hh = kHalfHeight * sp;
    const double step = 0.5 * sp;
    std::vector<std::pair<double, gp_Pnt2d>> candidates;
    for (int i = -16; i <= 16; ++i)
      for (int j = -16; j <= 16; ++j) {
        const gp_Pnt2d c(t.at.X() + i * step, t.at.Y() + j * step);
        const double d = t.at.Distance(c);
        // off the column's own small square, with a leader of 1 mm at least between them (shorter, it was not seen)
        gp_Vec2d dir(t.at, c);
        if (dir.Magnitude() < 1e-9) continue;
        dir.Normalize();
        const double toEdge = std::min(std::abs(dir.X()) > 1e-9 ? hw / std::abs(dir.X()) : 1e300,
                                       std::abs(dir.Y()) > 1e-9 ? hh / std::abs(dir.Y()) : 1e300);
        const double fromMark = std::min(std::abs(dir.X()) > 1e-9 ? mark / std::abs(dir.X()) : 1e300,
                                         std::abs(dir.Y()) > 1e-9 ? mark / std::abs(dir.Y()) : 1e300);
        if (d - toEdge - fromMark < 1.0 * sp) continue;
        candidates.push_back({d, c});
      }
    std::stable_sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::optional<gp_Pnt2d> chosen;
    for (const auto& [d, c] : candidates) {
      const Box f{c.X() - hw, c.Y() - hh, c.X() + hw, c.Y() + hh};
      const Box wide = f.grown(gap);
      bool clear = true;
      for (const Box& p : placed) clear = clear && !f.overlaps(p, gap);
      for (const Box& o : obstacles) clear = clear && !f.overlaps(o, gap);
      for (std::size_t s = 0; clear && s < segments.size(); ++s) clear = !crosses(wide, segments[s].first, segments[s].second);
      if (!clear) continue;
      // The leader, from the column's small square to the number's square, passes no other number.
      for (std::size_t p = 0; clear && p < placed.size(); ++p) {
        const Box& b = placed[p];
        // (not the squares the column itself stands in: its own small one, a close neighbour's it is under)
        const bool own = t.at.X() >= b.x0 && t.at.X() <= b.x1 && t.at.Y() >= b.y0 && t.at.Y() <= b.y1;
        if (!own && crosses(b, t.at, c)) clear = false;
      }
      if (!clear) continue;
      chosen = c;
      break;
    }
    if (!chosen) {
      home[k] = true;  // nowhere clear near it: on its column, as before
      continue;
    }
    placed.push_back({chosen->X() - hw, chosen->Y() - hh, chosen->X() + hw, chosen->Y() + hh});
    moved.push_back({k, *chosen});
  }

  const auto write = [&](const ColumnTag& t, const gp_Pnt2d& c) {
    const double hw = halfWidth(t), hh = kHalfHeight * sp;
    view.items.push_back(square(c, hw, hh));
    view.blanks.push_back({gp_Pnt2d(c.X() - hw, c.Y() - hh), gp_Pnt2d(c.X() + hw, c.Y() + hh)});
    Item label;
    label.kind = Item::Kind::Text;
    label.pen = Pen::Text;
    label.points = {c};
    label.text = t.number;
    label.height = 1.8;
    label.hAlign = 1;
    label.vAlign = 1;
    view.items.push_back(std::move(label));
  };
  for (std::size_t k = 0; k < tags.size(); ++k) {
    if (!home[k]) continue;
    const ColumnTag& t = tags[k];
    write(t, t.at);
    if (t.through) {
      Item ring;
      ring.kind = Item::Kind::Arc;
      ring.pen = Pen::Visible;
      ring.centre = t.at;
      ring.radius = ringOf(t);
      ring.start = 0;
      ring.sweep = 2 * M_PI;
      view.items.push_back(std::move(ring));
      view.symbols.insert("through_column_box");
    } else {
      view.symbols.insert("column_box");
    }
  }
  for (const auto& [k, c] : moved) {
    const ColumnTag& t = tags[k];
    write(t, c);
    // The column itself: a small square (ringed for a through column), the leader from it to the number.
    Item small = square(t.at, mark, mark);
    view.items.push_back(small);
    if (t.through) {
      Item ring;
      ring.kind = Item::Kind::Arc;
      ring.pen = Pen::Visible;
      ring.centre = t.at;
      ring.radius = mark * 1.6;
      ring.start = 0;
      ring.sweep = 2 * M_PI;
      view.items.push_back(std::move(ring));
    }
    const double hw = halfWidth(t), hh = kHalfHeight * sp;
    gp_Vec2d dir(t.at, c);
    const double length = dir.Magnitude();
    if (length < 1e-9) continue;
    dir /= length;
    // Where the leader leaves the number's square and the column's small square.
    const double toEdge = std::min(std::abs(dir.X()) > 1e-9 ? hw / std::abs(dir.X()) : 1e300,
                                   std::abs(dir.Y()) > 1e-9 ? hh / std::abs(dir.Y()) : 1e300);
    const double fromMark = std::min(std::abs(dir.X()) > 1e-9 ? mark / std::abs(dir.X()) : 1e300,
                                     std::abs(dir.Y()) > 1e-9 ? mark / std::abs(dir.Y()) : 1e300);
    if (length - toEdge <= fromMark) continue;
    Item leader;
    leader.kind = Item::Kind::Line;
    leader.pen = Pen::Visible;  // (the text pen's lines are cut back at the words: a short one was taken away whole)
    leader.points = {t.at.Translated(dir * fromMark), c.Translated(-dir * toEdge)};
    view.items.push_back(std::move(leader));
    view.symbols.insert(t.through ? "through_column_box" : "column_box");
    view.symbols.insert("column_box_leader");
  }
}

}  // namespace sbr::draw::detail
