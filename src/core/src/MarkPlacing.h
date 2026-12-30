// Lane sitefix2: how a construction drawing's marks are placed (taken out of PlanDetails.cpp, lane plandetail, for the framing
// plans and the services plan to place theirs the same way). One pass: what is drawn already is what a mark keeps off; the
// places of a mark are tried in order and the first with every word clear (the fewest lines crossed) is taken.
#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gp_Pnt2d.hxx>
#include <gp_Vec2d.hxx>

#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

namespace sbr::draw::placing {

inline std::string thousands(double v) {
  const long long n = std::llround(v);
  std::string s = std::to_string(std::llabs(n));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return (n < 0 ? "-" : "") + s;
}
// 「447.5」, 「455」: a pitch as it is, to the tenth of a millimetre (lane drawfix2: one writing for the marks, the notes, the table).
inline std::string tenths(double v) {
  const long long n = std::llround(v * 10.0);
  return std::to_string(n / 10) + (n % 10 ? "." + std::to_string(std::llabs(n % 10)) : "");
}
inline double wordWidth(const std::string& s, double height) {  // as the sheet's layout and check estimate it
  double n = 0;
  for (const char ch : s) {
    const unsigned char c = static_cast<unsigned char>(ch);
    if ((c & 0xC0) != 0x80) n += c >= 0xE0 ? 1.0 : 0.6;
  }
  return n * height;
}
inline bool inside(const std::vector<gp_Pnt2d>& poly, const gp_Pnt2d& p) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
    if ((poly[i].Y() > p.Y()) != (poly[j].Y() > p.Y()) &&
        p.X() < (poly[j].X() - poly[i].X()) * (p.Y() - poly[i].Y()) / (poly[j].Y() - poly[i].Y()) + poly[i].X())
      in = !in;
  return in;
}
inline Item segment(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}
inline Item word(Pen pen, const gp_Pnt2d& at, const std::string& text, double height, int vAlign = 1, double angle = 0.0) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = pen;
  i.points = {at};
  i.text = text;
  i.height = height;
  i.hAlign = 1;
  i.vAlign = vAlign;
  i.angle = angle;
  return i;
}
struct Box2 {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  void add(const gp_Pnt2d& p) { x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y()); }
  bool empty() const { return x0 > x1; }
  Box2 grown(double d) const { return {x0 - d, y0 - d, x1 + d, y1 + d}; }
  bool meets(const Box2& o) const { return x0 <= o.x1 && o.x0 <= x1 && y0 <= o.y1 && o.y0 <= y1; }
  bool has(const gp_Pnt2d& p) const { return p.X() >= x0 && p.X() <= x1 && p.Y() >= y0 && p.Y() <= y1; }
};
inline Box2 boxOf(const Item& i, double sp) {
  Box2 b;
  if (i.kind == Item::Kind::Arc) {
    b.add(i.centre.Translated(gp_Vec2d(i.radius, i.radius)));
    b.add(i.centre.Translated(gp_Vec2d(-i.radius, -i.radius)));
    return b;
  }
  for (const gp_Pnt2d& p : i.points) b.add(p);
  if (i.kind == Item::Kind::Text && !b.empty()) b = b.grown((wordWidth(i.text, i.height) + i.height) * sp);
  return b;
}

// What is drawn so far, and whether a mark may be put on it.
class Ground {
 public:
  Ground(const std::vector<Item>& items, double sp) : sp_(sp) {
    for (const Item& i : items) add(i);
  }
  void add(const Item& i) {
    // The grid lines and the dashed ones stop at the words when the sheet is laid out; the large fills have their outlines.
    if (i.kind == Item::Kind::Image || i.pen == Pen::Grid || i.pen == Pen::Hidden || i.pen == Pen::Level) return;
    if (i.kind == Item::Kind::Text && i.text.empty()) return;
    items_.push_back(i);
    boxes_.push_back(boxOf(i, sp_));
  }
  // The obstacles near a place, for the tries there.
  std::vector<Item> near(const Box2& where) const {
    std::vector<Item> out;
    for (std::size_t k = 0; k < items_.size(); ++k)
      if (boxes_[k].meets(where)) out.push_back(items_[k]);
    return out;
  }

 private:
  double sp_;
  std::vector<Item> items_;
  std::vector<Box2> boxes_;
};

// A mark's items at one place: nullopt when a word of it is not clear; else what its lines cross.
inline std::optional<int> tryPlace(const std::vector<Item>& mark, const std::vector<Item>& around, double sp, double gap) {
  int crossed = 0;
  std::vector<Item> words, lines;
  for (const Item& i : mark) (i.kind == Item::Kind::Text ? words : lines).push_back(i);
  for (std::size_t k = 0; k < words.size(); ++k) {
    if (!draw::textIsClear(words[k], around, sp, gap)) return std::nullopt;
    for (std::size_t j = 0; j < k; ++j)
      if (!draw::textIsClear(words[k], {words[j]}, sp, 0.2)) return std::nullopt;
    if (!draw::textIsClear(words[k], lines, sp, 0.0)) return std::nullopt;
  }
  for (const Item& a : around) {
    if (a.kind == Item::Kind::Text) {
      if (!draw::textIsClear(a, lines, sp, 0.2)) return std::nullopt;
      continue;
    }
    if (a.kind != Item::Kind::Line || a.points.size() != 2) continue;
    for (const Item& l : lines) {
      if (l.kind != Item::Kind::Line || l.points.size() != 2) continue;
      const gp_Vec2d r(l.points[0], l.points[1]), s(a.points[0], a.points[1]), q(l.points[0], a.points[0]);
      const double den = r.Crossed(s);
      if (std::abs(den) < 1e-9) {  // along one another: a dimension line on a drawn line is not read
        if (r.Magnitude() > 1e-9 && std::abs(q.Crossed(r.Normalized())) < 0.4 * sp) {
          const double t0 = q.Dot(r) / r.SquareMagnitude(), t1 = t0 + s.Dot(r) / r.SquareMagnitude();
          if (std::max(t0, t1) > 0.02 && std::min(t0, t1) < 0.98) crossed += 6;
        }
        continue;
      }
      const double t = q.Crossed(s) / den, u = q.Crossed(r) / den;
      if (t > 0.01 && t < 0.99 && u > 0 && u < 1) ++crossed;
    }
  }
  return crossed;
}
// A dimension's line and values: `points` along `d` from `origin` (sorted), the line `off` to the side `n` of it, the ends
// drawn from `foot`. A value wider than its span goes under the line, or past an end. All its layouts are tried.
struct Chain {
  gp_Pnt2d origin;
  gp_Vec2d d, n;
  std::vector<double> points;
  std::vector<std::string> words{};  // lane sitefix3: what a span says instead of its length (「240×5段＝1,200」); empty: the length
};
inline std::vector<Item> chainLines(const Chain& c, double off, std::optional<double> foot, double sp) {
  std::vector<Item> out;
  const auto P = [&](double s, double t) { return c.origin.Translated(c.d * s + c.n * t); };
  out.push_back(segment(Pen::Dimension, P(c.points.front(), off), P(c.points.back(), off)));
  const gp_Vec2d tick = (c.d + gp_Vec2d(-c.d.Y(), c.d.X())).Normalized() * (0.9 * sp);
  const double side = foot ? (off > *foot ? 1.0 : -1.0) : 0.0;
  for (const double s : c.points) {
    const gp_Pnt2d p = P(s, off);
    out.push_back(segment(Pen::Dimension, p.Translated(-tick), p.Translated(tick)));
    if (foot && std::abs(off - *foot) > 2.0 * sp)
      out.push_back(segment(Pen::Dimension, P(s, *foot + side * 0.8 * sp), P(s, off + side * 0.8 * sp)));
  }
  return out;
}
inline double readAngle(const gp_Vec2d& d) {
  double angle = std::atan2(d.Y(), d.X());
  if (angle > M_PI / 2 + 1e-9) angle -= M_PI;
  if (angle < -M_PI / 2 + 1e-9) angle += M_PI;
  return angle;
}
// The values of a chain put at their places clear of everything, one after another; nullopt when one has none.
inline std::optional<std::vector<Item>> chainValues(const Chain& c, double off, const std::vector<Item>& lines, const std::vector<Item>& around,
                                             double sp, double height, double gap, bool slide) {
  const double angle = readAngle(c.d);
  const gp_Vec2d up(-std::sin(angle), std::cos(angle)), read(std::cos(angle), std::sin(angle));
  const double forward = read.Dot(c.d) > 0 ? 1.0 : -1.0;
  std::vector<Item> placed;
  for (std::size_t k = 0; k + 1 < c.points.size(); ++k) {
    const double a = c.points[k], b = c.points[k + 1];
    const std::string value = k < c.words.size() && !c.words[k].empty() ? c.words[k] : thousands(b - a);
    const double wide = wordWidth(value, height) * sp;
    const bool fits = b - a > wide + 1.2 * sp;
    std::vector<std::pair<double, bool>> spots;  // (its middle along, over the line)
    if (fits) {
      spots.push_back({(a + b) / 2, true});
      if (slide)
        for (const double f : {0.35, 0.65, 0.2, 0.8})
          if (const double m = a + (b - a) * f; m - wide / 2 > a + 0.5 * sp && m + wide / 2 < b - 0.5 * sp) spots.push_back({m, true});
      spots.push_back({(a + b) / 2, false});
    } else {
      const double beside = wide / 2 + 1.2 * sp;
      if (k == 0) spots.push_back({a - beside, true});
      if (k + 2 == c.points.size()) spots.push_back({b + beside, true});
      spots.push_back({(a + b) / 2, false});
      spots.push_back({a - beside + 0.8 * sp, false});
      spots.push_back({b + beside - 0.8 * sp, false});
    }
    bool done = false;
    for (const auto& [m, over] : spots) {
      const gp_Pnt2d on = c.origin.Translated(c.d * m + c.n * off);
      Item v = word(Pen::Dimension, on.Translated(up * ((over ? 0.9 : -0.9) * sp)), value, height, over ? 0 : 2, angle);
      if (!draw::textIsClear(v, around, sp, gap) || !draw::textIsClear(v, lines, sp, 0.05) || !draw::textIsClear(v, placed, sp, 0.3)) continue;
      placed.push_back(std::move(v));
      done = true;
      break;
    }
    if (!done) return std::nullopt;
  }
  (void)forward;
  return placed;
}


// Where a chain by a wall may stand: the wall's face across it, and which way from it.
struct Side {
  double foot, way;
};
// A chain by a wall: at the distances (`from`..`to`, paper mm) and on the sides given, the place with the least crossed; near
// first. Its items, or nullopt when no place has every value clear. `within`: whether items stay where they may be drawn.
inline std::optional<std::vector<Item>> placeChain(const Chain& c, const std::vector<Side>& sides, double from, double to, const Ground& ground,
                                                   double sp, double height, const std::function<bool(const std::vector<Item>&)>& within,
                                                   bool slide = false) {
  Box2 area;
  for (const double s : {c.points.front(), c.points.back()})
    for (const Side& side : sides) {
      area.add(c.origin.Translated(c.d * s + c.n * side.foot));
      area.add(c.origin.Translated(c.d * s + c.n * (side.foot + side.way * to * sp)));
    }
  const std::vector<Item> around = ground.near(area.grown(10.0 * sp));
  for (const double gap : {0.5, 0.2}) {
    std::optional<std::vector<Item>> best;
    double cost = 1e300;
    for (std::size_t k = 0; k < sides.size(); ++k)
      for (double q = from; q <= to + 1e-9; q += 0.5) {
        const double off = sides[k].foot + sides[k].way * q * sp;
        std::vector<Item> lines = chainLines(c, off, sides[k].foot, sp);
        if (!within(lines)) continue;
        auto values = chainValues(c, off, lines, around, sp, height, gap, slide);
        if (!values || !within(*values)) continue;
        const auto crossed = tryPlace(lines, around, sp, gap);
        if (!crossed) continue;
        const double own = *crossed * 2.0 + q * 0.7 + static_cast<double>(k) * 2.0;
        if (own >= cost) continue;
        cost = own;
        lines.insert(lines.end(), values->begin(), values->end());
        best = std::move(lines);
      }
    if (best) return best;
  }
  return std::nullopt;
}

// What is measured along one line (`spans`: from and to, the same for a point), each from the nearest of `starts`; those that
// run over one another as one chain. The points of each chain, sorted.
inline std::vector<std::vector<double>> nearestChains(const std::vector<double>& starts, const std::vector<std::pair<double, double>>& spans,
                                                      double same = 2.0) {
  std::vector<std::vector<double>> needed, chains;
  if (starts.empty()) return chains;
  for (const auto& [from, to] : spans) {
    double start = starts.front(), least = 1e300;
    for (const double s : starts) {
      const double away = s <= from + same ? from - s : s >= to - same ? s - to : 1e299;
      if (away < least) least = away, start = s;
    }
    std::vector<double> p{start, from};
    if (to - from > same) p.push_back(to);
    std::sort(p.begin(), p.end());
    needed.push_back(std::move(p));
  }
  std::sort(needed.begin(), needed.end());
  for (const auto& p : needed) {
    if (!chains.empty() && p.front() < chains.back().back() - same) chains.back().insert(chains.back().end(), p.begin(), p.end());
    else chains.push_back(p);
    std::sort(chains.back().begin(), chains.back().end());
  }
  return chains;
}

// Items' reach as the sheet reads it, inside a box: the words by their width.
inline bool insideBox(const std::vector<Item>& items, const Box2& limit, double sp) {
  for (const Item& i : items) {
    if (i.kind != Item::Kind::Text) {
      for (const gp_Pnt2d& p : i.points)
        if (!limit.has(p)) return false;
      continue;
    }
    const double w = wordWidth(i.text, i.height) * sp / 2, h = i.height * sp / 2;
    const double c = std::abs(std::cos(i.angle)), s = std::abs(std::sin(i.angle));
    const double shift = i.vAlign == 0 ? h : i.vAlign == 2 ? -h : 0;
    const gp_Pnt2d m = i.points[0].Translated(gp_Vec2d(-std::sin(i.angle), std::cos(i.angle)) * shift);
    const Box2 b{m.X() - w * c - h * s, m.Y() - w * s - h * c, m.X() + w * c + h * s, m.Y() + w * s + h * c};
    if (b.x0 < limit.x0 || b.y0 < limit.y0 || b.x1 > limit.x1 || b.y1 > limit.y1) return false;
  }
  return true;
}

// A few words by a point: beside it, or led back to it with a short line, the nearest clear place within `reach` paper mm.
inline std::optional<std::vector<Item>> placeWordNear(const gp_Pnt2d& at, const std::string& words, double height, const Ground& ground, double sp,
                                                      double reach, const std::function<bool(const std::vector<Item>&)>& within,
                                                      int crossing = 1000) {  // the most lines its own may cross (6: along one)
  const double half = wordWidth(words, height) / 2;
  Box2 area;
  area.add(at);
  const std::vector<Item> around = ground.near(area.grown((reach + 2 * half + 4.0) * sp));
  std::optional<std::vector<Item>> best;
  double cost = 1e300;
  for (double r = height / 2 + 0.8; r <= reach; r += 0.8)
    for (int k = 0; k < 24; ++k) {
      const double a = 2 * M_PI * k / 24;
      const gp_Vec2d u(std::cos(a), std::sin(a));
      const double dx = u.X() * r + (u.X() > 0.05 ? half : u.X() < -0.05 ? -half : 0.0), dy = u.Y() * r;
      const double own = r + (std::abs(u.X()) > 0.95 || std::abs(u.Y()) > 0.95 ? 0.0 : 0.5);
      if (own >= cost) continue;
      std::vector<Item> mark{word(Pen::Text, at.Translated(gp_Vec2d(dx, dy) * sp), words, height)};
      if (r > height / 2 + 2.0) {  // led back
        const gp_Pnt2d foot = at.Translated(gp_Vec2d(std::abs(u.X()) > 0.05 ? dx - (u.X() > 0 ? half + 0.5 : -half - 0.5) : dx,
                                                     std::abs(u.X()) > 0.05 ? dy : dy - (u.Y() > 0 ? 1.0 : -1.0) * (height / 2 + 0.5)) * sp);
        mark.push_back(segment(Pen::Text, at, foot));
      }
      if (within && !within(mark)) continue;
      const auto crossed = tryPlace(mark, around, sp, 0.3);
      if (!crossed || *crossed > crossing || own + *crossed * 3.0 >= cost) continue;
      cost = own + *crossed * 3.0;
      best = std::move(mark);
    }
  return best;
}
}  // namespace sbr::draw::placing
