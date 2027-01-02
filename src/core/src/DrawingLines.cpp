// docs/lanes/drawsmall.md: two kinds of lines on the permit drawings.
// - A2-2: the 空気の流れ arrows of the ventilation paths on a plan (豊中市 シックハウス平面図記載例), movable by hand as
//   the drawings' words are (docs/365, docs/392).
// - A6-2: the 断熱ライン, the insulation drawn as one coloured thick line round the building (熊本県 省エネ仕様基準適合
//   説明図の記載例).
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <optional>

#include "DrawingLines.h"
#include "sbr/draw/Drawing.h"

namespace sbr::draw {

std::vector<Item> airflowArrow(const gp_Pnt2d& from, const gp_Pnt2d& to, double unit) {
  std::vector<Item> out;
  const gp_Vec2d along(from, to);
  const double length = along.Magnitude();
  if (length < 1e-9 || !(unit > 0)) return out;
  const gp_Vec2d f = along / length, side(-f.Y(), f.X());
  // Lane plainplan1: thin and small: it is the air's way over a plan read for its rooms.
  const double head = std::min(1.5 * unit, length * 0.5), half = std::min(0.4 * unit, head * 0.4);
  const gp_Pnt2d base = to.Translated(-f * head);
  Item shaft;
  shaft.kind = Item::Kind::Line;
  shaft.pen = Pen::Visible;
  shaft.width = 0.1;
  shaft.points = {from, base};
  out.push_back(shaft);
  Item tip;
  tip.kind = Item::Kind::Fill;
  tip.pen = Pen::Visible;
  tip.points = {to, base.Translated(side * half), base.Translated(-side * half)};
  out.push_back(tip);
  return out;
}

namespace {

struct Segment {
  gp_Pnt2d p[2];
  bool joined[2] = {false, false};
  gp_Vec2d dir() const {
    const gp_Vec2d v(p[0], p[1]);
    const double m = v.Magnitude();
    return m > 1e-12 ? v / m : gp_Vec2d(1, 0);
  }
  double length() const { return p[0].Distance(p[1]); }
};

// Where the lines through a and b meet (none when they are parallel).
std::optional<gp_Pnt2d> meet(const Segment& a, const Segment& b) {
  const gp_Vec2d u = a.dir(), v = b.dir();
  const double det = u.Crossed(v);
  if (std::abs(det) < 1e-6) return std::nullopt;
  const double t = gp_Vec2d(a.p[0], b.p[0]).Crossed(v) / det;
  return a.p[0].Translated(u * t);
}

}  // namespace

std::vector<std::vector<gp_Pnt2d>> insulationLines(const std::vector<InsulationPiece>& pieces, double reach) {
  constexpr double kSame = 0.5;  // view mm: points this close are one
  // 1. One object's pieces on one line made one (from the first to the last along it).
  std::vector<Segment> segments;
  {
    std::map<std::string, std::vector<Segment>> byOwner;
    std::vector<std::string> owners;
    for (const InsulationPiece& piece : pieces) {
      if (piece.a.Distance(piece.b) < kSame) continue;
      Segment s;
      s.p[0] = piece.a;
      s.p[1] = piece.b;
      if (!byOwner.count(piece.owner)) owners.push_back(piece.owner);
      auto& list = byOwner[piece.owner];
      bool merged = false;
      for (Segment& m : list) {
        const gp_Vec2d d = m.dir();
        if (std::abs(d.Crossed(s.dir())) > 1e-3) continue;
        if (std::abs(d.Crossed(gp_Vec2d(m.p[0], s.p[0]))) > kSame || std::abs(d.Crossed(gp_Vec2d(m.p[0], s.p[1]))) > kSame) continue;
        double lo = 0, hi = m.length();
        for (const gp_Pnt2d& q : s.p) {
          const double t = gp_Vec2d(m.p[0], q).Dot(d);
          lo = std::min(lo, t);
          hi = std::max(hi, t);
        }
        const gp_Pnt2d origin = m.p[0];
        m.p[0] = origin.Translated(d * lo);
        m.p[1] = origin.Translated(d * hi);
        merged = true;
        break;
      }
      if (!merged) list.push_back(s);
    }
    for (const std::string& owner : owners)
      for (const Segment& s : byOwner[owner]) segments.push_back(s);
  }
  if (segments.empty()) return {};
  // 2. Ends that meet already.
  for (std::size_t i = 0; i < segments.size(); ++i)
    for (int k = 0; k < 2; ++k)
      for (std::size_t j = 0; j < segments.size() && !segments[i].joined[k]; ++j)
        for (int l = 0; l < 2; ++l)
          if (j != i && segments[i].p[k].Distance(segments[j].p[l]) < kSame) segments[i].joined[k] = true;
  // 3. The loose ends, nearest first: taken to where their line meets another line near by (that one's end too when
  // it is near: a corner), else joined straight to another loose end near by.
  std::vector<Segment> bridges;
  for (;;) {
    double best = std::numeric_limits<double>::infinity();
    std::size_t bi = 0, bj = 0;
    int bk = 0, bl = -1;
    gp_Pnt2d bx;
    bool bridge = false;
    for (std::size_t i = 0; i < segments.size(); ++i)
      for (int k = 0; k < 2; ++k) {
        if (segments[i].joined[k]) continue;
        const gp_Pnt2d e = segments[i].p[k];
        for (std::size_t j = 0; j < segments.size(); ++j) {
          if (j == i) continue;
          const Segment& o = segments[j];
          if (const auto x = meet(segments[i], o)) {
            const double d = x->Distance(e);
            const double along = gp_Vec2d(o.p[0], *x).Dot(o.dir());
            // Not past the other end of this line, and on the other line or within reach of it.
            const double own = gp_Vec2d(segments[i].p[1 - k], *x).Dot(gp_Vec2d(segments[i].p[1 - k], e).Normalized());
            if (d <= reach && along >= -reach && along <= o.length() + reach && own > kSame && d < best) {
              best = d;
              bi = i, bk = k, bj = j, bx = *x, bridge = false;
              bl = -1;
              for (int l = 0; l < 2; ++l)
                if (!o.joined[l] && o.p[l].Distance(*x) <= reach &&
                    gp_Vec2d(o.p[1 - l], *x).Dot(gp_Vec2d(o.p[1 - l], o.p[l]).Normalized()) > kSame)
                  bl = l;
            }
          } else {
            for (int l = 0; l < 2; ++l) {
              const double d = o.p[l].Distance(e);
              if (!o.joined[l] && d <= reach && d < best) {
                best = d;
                bi = i, bk = k, bj = j, bl = l, bridge = true;
              }
            }
          }
        }
      }
    if (!std::isfinite(best)) break;
    Segment& s = segments[bi];
    if (bridge) {
      Segment b;
      b.p[0] = s.p[bk];
      b.p[1] = segments[bj].p[bl];
      b.joined[0] = b.joined[1] = true;
      bridges.push_back(b);
      s.joined[bk] = true;
      segments[bj].joined[bl] = true;
      continue;
    }
    s.p[bk] = bx;
    s.joined[bk] = true;
    if (bl >= 0) {
      segments[bj].p[bl] = bx;
      segments[bj].joined[bl] = true;
    }
  }
  for (const Segment& b : bridges) segments.push_back(b);
  // 4. Chained end to end into polylines (a closed one ends at its first point).
  const std::size_t n = segments.size();
  std::vector<bool> used(n, false);
  const auto degree = [&](const gp_Pnt2d& p) {
    int count = 0;
    for (const Segment& s : segments)
      for (const gp_Pnt2d& q : s.p) count += q.Distance(p) < kSame;
    return count;
  };
  const auto walk = [&](std::size_t first, int startEnd) {
    std::vector<gp_Pnt2d> line{segments[first].p[startEnd], segments[first].p[1 - startEnd]};
    used[first] = true;
    for (;;) {
      const gp_Pnt2d tail = line.back();
      if (line.size() > 2 && tail.Distance(line.front()) < kSame) break;
      if (degree(tail) != 2) break;
      bool next = false;
      for (std::size_t j = 0; j < n && !next; ++j) {
        if (used[j]) continue;
        for (int l = 0; l < 2 && !next; ++l)
          if (segments[j].p[l].Distance(tail) < kSame) {
            used[j] = true;
            line.push_back(segments[j].p[1 - l]);
            next = true;
          }
      }
      if (!next) break;
    }
    return line;
  };
  std::vector<std::vector<gp_Pnt2d>> out;
  for (std::size_t i = 0; i < n; ++i)  // open chains from their ends
    for (int k = 0; k < 2 && !used[i]; ++k)
      if (degree(segments[i].p[k]) != 2) out.push_back(walk(i, k));
  for (std::size_t i = 0; i < n; ++i)  // the loops left
    if (!used[i]) out.push_back(walk(i, 0));
  return out;
}

namespace detail {

namespace {
// A word's box on the sheet (level words: their angle is not looked at), `gap` paper mm round it.
struct WordBox {
  double x0, y0, x1, y1;
};
WordBox wordBox(const Item& word, double scale, double gap) {
  double n = 0;
  for (std::size_t i = 0; i < word.text.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(word.text[i]);
    if ((c & 0xC0) == 0x80) continue;
    n += c >= 0xE0 ? 1.0 : 0.6;
  }
  const double w = n * word.height * scale, h = word.height * scale;
  const double x = word.points.front().X() - w * word.hAlign / 2.0, y = word.points.front().Y() - h * word.vAlign / 2.0;
  return {x - gap * scale, y - gap * scale, x + w + gap * scale, y + h + gap * scale};
}
// Whether the segment a-b runs through the box (Liang-Barsky).
bool crosses(const gp_Pnt2d& a, const gp_Pnt2d& b, const WordBox& box) {
  double t0 = 0, t1 = 1;
  const double dx = b.X() - a.X(), dy = b.Y() - a.Y();
  const double p[4] = {-dx, dx, -dy, dy};
  const double q[4] = {a.X() - box.x0, box.x1 - a.X(), a.Y() - box.y0, box.y1 - a.Y()};
  for (int k = 0; k < 4; ++k) {
    if (std::abs(p[k]) < 1e-12) {
      if (q[k] < 0) return false;
      continue;
    }
    const double t = q[k] / p[k];
    if (p[k] < 0) t0 = std::max(t0, t);
    else t1 = std::min(t1, t);
    if (t0 > t1) return false;
  }
  return true;
}
}  // namespace

void placeAirflows(std::vector<Item>& items, const View& view, const std::map<std::string, gp_Vec2d>& placed, double scale) {
  std::vector<WordBox> words;  // the words already on the drawing (the rooms' names and areas, the marks)
  for (const Item& i : items)
    if (i.kind == Item::Kind::Text && !i.text.empty() && !i.points.empty()) words.push_back(wordBox(i, scale, 0.8));
  // Lane draw4 (製図レビュー 3 A-12): the doors' swings (開き勝手: the quarter circle a leaf sweeps, JIS A 0150 付表1 の開き戸)
  // are kept clear of as the words are: an arrow over a swing read as the door's line (例題H A-09, the 2 階トイレ). A swing
  // is an arc of a door's width (300 to 1,800 mm) over a quarter turn at most; the sector it sweeps is what is kept off.
  struct Swing {
    gp_Pnt2d centre;
    double radius, start, sweep;
  };
  std::vector<Swing> swings;
  for (const Item& i : items)
    if (i.kind == Item::Kind::Arc && (i.pen == Pen::Visible || i.pen == Pen::Hidden) && i.radius >= 300.0 && i.radius <= 1800.0 &&
        std::abs(i.sweep) <= M_PI / 2 + 1e-6 && std::abs(i.sweep) > 1e-3)
      swings.push_back({i.centre, i.radius, i.sweep >= 0 ? i.start : i.start + i.sweep, std::abs(i.sweep)});
  const auto inSwing = [&](const gp_Pnt2d& p) {
    for (const Swing& s : swings) {
      const gp_Vec2d d(s.centre, p);
      if (d.Magnitude() > s.radius + 0.5 * scale) continue;
      double t = std::atan2(d.Y(), d.X()) - s.start;
      while (t < 0) t += 2 * M_PI;
      while (t >= 2 * M_PI) t -= 2 * M_PI;
      if (t <= s.sweep) return true;
    }
    return false;
  };
  const auto throughSwing = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
    if (swings.empty()) return false;
    const int n = std::max(2, static_cast<int>(a.Distance(b) / (0.5 * scale)) + 1);
    for (int k = 0; k <= n; ++k)
      if (inSwing(gp_Pnt2d(a.XY() + (b.XY() - a.XY()) * (static_cast<double>(k) / n)))) return true;
    return false;
  };
  for (const View::Airflow& flow : view.airflows) {
    gp_Vec2d along(flow.a, flow.b);
    const double length = along.Magnitude();
    if (length < 1e-6) continue;
    along /= length;
    // Inside the room (its outline known): in a room that is no rectangle the straight way from where the air comes in ran
    // through the next room and its walls (例題H A-08: the hall's, out of the kitchen).
    const auto inRoom = [&](const gp_Pnt2d& p) {
      const auto& o = flow.outline;
      bool in = o.size() < 3;
      for (std::size_t i = 0, j = o.empty() ? 0 : o.size() - 1; !(o.size() < 3) && i < o.size(); j = i++)
        if ((o[i].Y() > p.Y()) != (o[j].Y() > p.Y()) &&
            p.X() < (o[j].X() - o[i].X()) * (p.Y() - o[i].Y()) / (o[j].Y() - o[i].Y()) + o[i].X())
          in = !in;
      return in;
    };
    // Clear of the symbols at its ends (the vents' and fans' are about 3 mm across), a quarter of it at most each.
    const double trim = std::min(3.0 * scale, length * 0.25);
    // Lane draftfix2 (製図レビュー A-12, 製図の慣行): a short arrow (12 mm on paper at most) into where the air leaves the
    // room (the undercut, the fan), not a line across the whole room: the long ones ran over the plan's names and walls
    // and were read as the plan's own lines.
    constexpr double kLongest = 7.0;  // paper mm (lane plainplan1: was 12)
    double drawn = std::min(length - 2 * trim, kLongest * scale);
    // Inside the room with 1 mm on paper to its walls' lines on either side.
    const auto staysIn = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
      if (a.Distance(b) < 1e-6) return false;
      gp_Vec2d side(-(b.Y() - a.Y()), b.X() - a.X());
      side *= scale / side.Magnitude();
      for (int k = 0; k <= 12; ++k) {
        const gp_Pnt2d p(a.XY() + (b.XY() - a.XY()) * (k / 12.0));
        if (!inRoom(p) || !inRoom(p.Translated(side)) || !inRoom(p.Translated(-side))) return false;
      }
      return true;
    };
    // Turned about where the air goes out, 15 degrees at a time, or shorter (3/4, a half): the least change that keeps it in
    // the room and off the words and the swings; where no way stays in the room, as it was. (Only moved aside, it went through the wall beside the door into the next room: 例題H A-08・A-09.)
    if (flow.outline.size() >= 3) {
      struct Way {
        double turn, length, cost;
      };
      // Of the ways in the room, the one whose arrow (its head too) is over the fewest words and swings; then the least change.
      std::optional<Way> best;
      for (int k = -6; k <= 6; ++k)
        for (const double part : {1.0, 0.75, 0.5, 0.35}) {
          Way way{k * M_PI / 12, drawn * part, std::abs(k) + (1 - part) * 8 + (k < 0 ? 0.01 : 0.0)};
          const gp_Vec2d d = along.Rotated(way.turn);
          const gp_Pnt2d head = flow.b.Translated(-d * trim), tail = head.Translated(-d * way.length);
          if (!staysIn(tail, head)) continue;
          for (const Item& piece : airflowArrow(tail, head, scale))
            for (std::size_t n = 0; n + 1 < piece.points.size(); ++n) {
              const gp_Pnt2d &a = piece.points[n], &b = piece.points[n + 1];
              way.cost += 100.0 * static_cast<double>(std::count_if(words.begin(), words.end(), [&](const WordBox& w) { return crosses(a, b, w); }));
              way.cost += throughSwing(a, b) ? 100.0 : 0.0;
            }
          if (!best || way.cost < best->cost) best = way;
        }
      if (best) {
        along.Rotate(best->turn);
        drawn = best->length;
      }
    }
    const gp_Pnt2d to = flow.b.Translated(-along * trim);
    const gp_Pnt2d from = to.Translated(-along * drawn);
    std::vector<Item> arrow = airflowArrow(from, to, scale);
    if (arrow.empty()) continue;
    // Movable as a whole by its line (docs/365): kept as the offset of its start from where it was made.
    const gp_Pnt2d middle((flow.a.XY() + flow.b.XY()) / 2);
    const std::string key = labelKey(view.spec.title, "airflow", "空気の流れ " + flow.room, middle);
    arrow.front().labelKey = key;
    arrow.front().labelAnchor = from;
    gp_Vec2d by(0, 0);
    if (const auto it = placed.find(key); it != placed.end()) {
      by = it->second * scale;
    } else {
      // Where it runs through words (a room's name in the way of the air), aside by 2.5 mm steps, this side then the
      // other, as far as 15 mm; where nothing is clear, where it was made.
      // Lane draftfix: the whole arrow, its head too (例題H: the shaft kept off 「(FL-180)」, its head ran through it); where
      // nothing is clear, the place where the fewest of its lines run through words.
      const gp_Vec2d side(-along.Y(), along.X());
      const auto crossings = [&](const gp_Vec2d& shift) {
        int n = 0;
        for (const Item& part : arrow)
          for (std::size_t k = 0; k + 1 < part.points.size(); ++k) {
            const gp_Pnt2d a = part.points[k].Translated(shift), b = part.points[k + 1].Translated(shift);
            n += static_cast<int>(std::count_if(words.begin(), words.end(), [&](const WordBox& w) { return crosses(a, b, w); }));
            n += throughSwing(a, b) ? 1 : 0;  // lane draw4 (A-12)
          }
        return n;
      };
      int fewest = crossings(by);
      const bool known = flow.outline.size() >= 3;  // the room known: at the door still (turned above), and in the room
      for (int step = 1; step <= (known ? 1 : 6) && fewest > 0; ++step)
        for (const double sign : {1.0, -1.0}) {
          const gp_Vec2d shift = side * (sign * step * 2.5 * scale);
          if (known && !staysIn(from.Translated(shift), to.Translated(shift))) continue;
          const int n = crossings(shift);
          if (n < fewest) {
            fewest = n;
            by = shift;
          }
          if (fewest == 0) break;
        }
      // Lane draftfix: still through words: the arrow shorter, from its head's end, then its tail's (to half its length at
      // most), where it was put, as the air's way from room to room reads as well so.
      if (fewest > 0) {
        const gp_Vec2d whole(from, to);
        for (int cut = 1; cut <= 5 && fewest > 0; ++cut)
          for (const bool head : {true, false}) {
            const double f = 0.1 * cut;
            const gp_Pnt2d a = head ? from : from.Translated(whole * f), b = head ? to.Translated(-whole * f) : to;
            std::vector<Item> shorter = airflowArrow(a, b, scale);
            if (shorter.empty()) continue;
            std::swap(arrow, shorter);
            const int n = crossings(by);
            if (n < fewest) {
              fewest = n;
              arrow.front().labelKey = key;
              arrow.front().labelAnchor = from;
              if (fewest == 0) break;
            } else {
              std::swap(arrow, shorter);
            }
          }
      }
    }
    for (Item& i : arrow)
      for (gp_Pnt2d& p : i.points) p.Translate(by);
    for (Item& i : arrow) items.push_back(std::move(i));
  }
}

}  // namespace detail

}  // namespace sbr::draw
