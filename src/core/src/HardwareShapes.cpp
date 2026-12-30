#include "sbr/draw/HardwareShapes.h"

#include <algorithm>
#include <cmath>

namespace sbr::draw::hardware {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kOutline = 0.25, kThin = 0.13;
using Points = std::vector<gp_Pnt2d>;

bool within(const Points& loop, const gp_Pnt2d& p) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++) {
    const gp_Pnt2d &a = loop[i], &b = loop[j];
    if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

// The parts of a segment outside the loop, as ranges of it. A line on the loop's own edge stays.
std::vector<std::pair<double, double>> outside(const Points& loop, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  std::vector<double> at{0.0, 1.0};
  const double dx = b.X() - a.X(), dy = b.Y() - a.Y();
  for (std::size_t i = 0; i < loop.size(); ++i) {
    const gp_Pnt2d &p = loop[i], &q = loop[(i + 1) % loop.size()];
    const double ex = q.X() - p.X(), ey = q.Y() - p.Y(), det = dx * ey - dy * ex;
    if (std::abs(det) < 1e-12) continue;
    const double t = ((p.X() - a.X()) * ey - (p.Y() - a.Y()) * ex) / det, s = ((p.X() - a.X()) * dy - (p.Y() - a.Y()) * dx) / det;
    if (t > 0 && t < 1 && s > -1e-9 && s < 1 + 1e-9) at.push_back(t);
  }
  std::sort(at.begin(), at.end());
  const double length = std::hypot(dx, dy);
  std::vector<std::pair<double, double>> kept;
  for (std::size_t i = 0; i + 1 < at.size(); ++i) {
    const double m = (at[i] + at[i + 1]) / 2;
    if ((at[i + 1] - at[i]) * length < 1e-6) continue;
    const double nx = length > 0 ? -dy / length * 0.01 : 0, ny = length > 0 ? dx / length * 0.01 : 0;
    const gp_Pnt2d c(a.X() + dx * m, a.Y() + dy * m);
    // Hidden only when both its sides are inside.
    if (within(loop, gp_Pnt2d(c.X() + nx, c.Y() + ny)) && within(loop, gp_Pnt2d(c.X() - nx, c.Y() - ny))) continue;
    if (!kept.empty() && std::abs(kept.back().second - at[i]) < 1e-12) kept.back().second = at[i + 1];
    else kept.push_back({at[i], at[i + 1]});
  }
  return kept;
}

void hideIn(std::vector<Item>& items, const Points& outline, std::size_t from);

struct Maker {
  Shape s;
  void line(double x0, double y0, double x1, double y1, double width = kOutline) {
    Item i;
    i.pen = Pen::Visible;
    i.width = width;
    i.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1)};
    s.items.push_back(std::move(i));
  }
  void body(Points loop, double width = kOutline) {  // over what of the part is drawn already
    hideIn(s.items, loop, 0);
    s.bodies.push_back(loop);
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = Pen::Visible;
    i.width = width;
    i.closed = true;
    i.points = std::move(loop);
    s.items.push_back(std::move(i));
  }
  void box(double x0, double y0, double x1, double y1, double width = kOutline) {
    body({gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y0), gp_Pnt2d(x1, y1), gp_Pnt2d(x0, y1)}, width);
  }
  void solid(double x0, double y0, double x1, double y1) {  // a thin plate cut across: black
    const Points loop{gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y0), gp_Pnt2d(x1, y1), gp_Pnt2d(x0, y1)};
    s.bodies.push_back(loop);
    Item i;
    i.kind = Item::Kind::Fill;
    i.pen = Pen::Visible;
    i.points = loop;
    s.items.push_back(std::move(i));
  }
  void circle(double x, double y, double r, double width = kOutline) {
    Item i;
    i.kind = Item::Kind::Arc;
    i.pen = Pen::Visible;
    i.width = width;
    i.centre = gp_Pnt2d(x, y);
    i.radius = r;
    i.sweep = 2 * kPi;
    s.items.push_back(std::move(i));
  }
  // An upright round shaft and its thread (x: its axis).
  void shaft(double x, double y0, double y1, double d, double thread, double threadD, double scale) {
    const double t0 = y1 - thread, c = threadD * 0.12;
    if (thread <= 0) {
      box(x - d / 2, y0, x + d / 2, y1);
      return;
    }
    box(x - d / 2, y0, x + d / 2, t0);
    body({gp_Pnt2d(x - threadD / 2, t0), gp_Pnt2d(x + threadD / 2, t0), gp_Pnt2d(x + threadD / 2, y1 - c), gp_Pnt2d(x + threadD / 2 - c, y1),
          gp_Pnt2d(x - threadD / 2 + c, y1), gp_Pnt2d(x - threadD / 2, y1 - c)});
    if (scale <= 10.0) threadLines(x, t0, y1 - c, threadD);
  }
  // The thread's ridges, one in three millimetres: read as a thread at 1:10 and 1:5.
  void threadLines(double x, double y0, double y1, double d) {
    for (double y = y0 + 3.0; y < y1 - 0.5; y += 3.0) line(x - d / 2, y - 0.8, x + d / 2, y + 0.8, 0.09);
  }
};

double acrossFlats(double d) { return d > 14 ? 24.0 : 19.0; }
double headHeight(double d) { return d > 14 ? 10.0 : 8.0; }

Points hexagon(double flats) {
  Points p;
  const double r = flats / std::sqrt(3.0);
  for (int k = 0; k < 6; ++k) p.push_back(gp_Pnt2d(r * std::cos(k * kPi / 3), r * std::sin(k * kPi / 3)));
  return p;
}

// A hexagon from the side (its corners up and down), x from a to b.
void hexagonSide(Maker& m, double a, double b, double flats) {
  const double e = flats / std::sqrt(3.0);
  m.box(a, -e, b, e);
  m.line(a, -e / 2, b, -e / 2, kThin);
  m.line(a, e / 2, b, e / 2, kThin);
}

constexpr double kGusset = 175.0;  // not published: a usual shape

void hideIn(std::vector<Item>& items, const Points& outline, std::size_t from) {
  if (outline.size() < 3) return;
  double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
  for (const gp_Pnt2d& p : outline) u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
  std::vector<Item> kept(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(std::min(from, items.size())));
  for (std::size_t n = kept.size(); n < items.size(); ++n) {
    Item& i = items[n];
    if (i.kind == Item::Kind::Text || i.kind == Item::Kind::Fill || i.kind == Item::Kind::Image || i.pen == Pen::Text) {
      kept.push_back(std::move(i));
      continue;
    }
    Points path = i.points;
    if (i.kind == Item::Kind::Arc) {
      path.clear();
      const int steps = std::max(8, static_cast<int>(std::ceil(std::abs(i.sweep) / (kPi / 18))));
      for (int k = 0; k <= steps; ++k) {
        const double a = i.start + i.sweep * k / steps;
        path.push_back(gp_Pnt2d(i.centre.X() + i.radius * std::cos(a), i.centre.Y() + i.radius * std::sin(a)));
      }
    } else if (i.closed && path.size() > 2) {
      path.push_back(path.front());
    }
    bool near = false;
    for (std::size_t k = 0; k + 1 < path.size() && !near; ++k)
      near = std::min(path[k].X(), path[k + 1].X()) <= u1 && std::max(path[k].X(), path[k + 1].X()) >= u0 &&
             std::min(path[k].Y(), path[k + 1].Y()) <= v1 && std::max(path[k].Y(), path[k + 1].Y()) >= v0;
    std::vector<Points> runs;
    bool cut = false;
    if (near) {
      for (std::size_t k = 0; k + 1 < path.size(); ++k) {
        const auto parts = outside(outline, path[k], path[k + 1]);
        if (parts.size() != 1 || parts[0].first > 0 || parts[0].second < 1) cut = true;
        for (const auto& [a, b] : parts) {
          const auto at = [&](double t) {
            return gp_Pnt2d(path[k].X() + (path[k + 1].X() - path[k].X()) * t, path[k].Y() + (path[k + 1].Y() - path[k].Y()) * t);
          };
          const gp_Pnt2d p = at(a), q = at(b);
          if (!runs.empty() && runs.back().back().Distance(p) < 1e-7) runs.back().push_back(q);
          else runs.push_back({p, q});
        }
      }
    }
    if (!cut) {
      kept.push_back(std::move(i));
      continue;
    }
    for (Points& run : runs) {
      Item piece = i;
      piece.kind = run.size() == 2 ? Item::Kind::Line : Item::Kind::Polyline;
      piece.closed = false;
      piece.points = std::move(run);
      kept.push_back(std::move(piece));
    }
  }
  items = std::move(kept);
}
}  // namespace

void hide(View& view, const Points& outline, std::size_t from) { hideIn(view.items, outline, from); }

void put(View& view, const Shape& shape, const Place& place, bool covers, std::size_t from) {
  const double c = std::cos(place.turn * kPi / 180), s = std::sin(place.turn * kPi / 180), m = place.mirror ? -1.0 : 1.0;
  const auto moved = [&](const gp_Pnt2d& p) {
    return gp_Pnt2d(place.at.X() + c * m * p.X() - s * p.Y(), place.at.Y() + s * m * p.X() + c * p.Y());
  };
  if (covers)
    for (const Points& b : shape.bodies) {
      Points loop;
      for (const gp_Pnt2d& p : b) loop.push_back(moved(p));
      hide(view, loop, from);
    }
  for (Item i : shape.items) {
    for (gp_Pnt2d& p : i.points) p = moved(p);
    if (i.kind == Item::Kind::Arc) {
      i.centre = moved(i.centre);
      if (place.mirror) i.start = kPi - i.start - i.sweep;
      i.start += place.turn * kPi / 180;
    }
    view.items.push_back(std::move(i));
  }
}

double nutHeight(double d) { return d > 14 ? 13.0 : 10.0; }

Shape boltSide(double d, double length, double thread, double scale) {
  Maker up;
  up.shaft(0, 0, length, d, thread, d, scale);
  // Turned to lie along +x.
  Maker m;
  for (Points& b : up.s.bodies) {
    for (gp_Pnt2d& p : b) p = gp_Pnt2d(p.Y(), -p.X());
    m.s.bodies.push_back(std::move(b));
  }
  for (Item& i : up.s.items) {
    for (gp_Pnt2d& p : i.points) p = gp_Pnt2d(p.Y(), -p.X());
    m.s.items.push_back(std::move(i));
  }
  hexagonSide(m, -headHeight(d), 0, acrossFlats(d));
  return m.s;
}

Shape headFront(double d) {
  Maker m;
  m.body(hexagon(acrossFlats(d)));
  m.circle(0, 0, d / 2, kThin);
  return m.s;
}

Shape nutSide(double d) {
  Maker m;
  hexagonSide(m, 0, nutHeight(d), acrossFlats(d));
  return m.s;
}

Shape washerSide(double thickness, double width) {
  Maker m;
  m.box(0, -width / 2, thickness, width / 2);
  return m.s;
}

Shape washerFront(double width, bool round, double hole) {
  Maker m;
  if (round) {
    Points p;
    for (int k = 0; k < 36; ++k) p.push_back(gp_Pnt2d(width / 2 * std::cos(k * kPi / 18), width / 2 * std::sin(k * kPi / 18)));
    m.body(std::move(p));
  } else {
    m.box(-width / 2, -width / 2, width / 2, width / 2);
  }
  m.circle(0, 0, hole / 2, kThin);
  return m.s;
}

double anchorEmbedment(double d) { return d > 14 ? 360.0 : 250.0; }

double anchorLength(double d, double needed) {
  static const std::vector<double> m12{400, 450, 500}, m16{600, 700, 800, 900, 1000};
  for (double l : d > 14 ? m16 : m12)
    if (l >= needed - 1e-9) return l;
  return 0;
}

Shape anchorSide(double d, double length, double scale) {
  Maker m;
  const bool hook = d > 14;
  const double shaft = hook ? 16.0 : 10.65, inner = hook ? 32.0 : 12.0;  // M16: R32 inside (M12's bend: a usual shape)
  const double r0 = inner, r1 = inner + shaft, cx = shaft / 2 + inner, end = hook ? kPi : kPi / 2;
  // The bent foot in one outline: round the outside, the tail, back round the inside.
  Points p;
  const int steps = hook ? 24 : 12;
  for (int k = 0; k <= steps; ++k) {
    const double a = kPi + end * k / steps;
    p.push_back(gp_Pnt2d(cx + r1 * std::cos(a), r1 + r1 * std::sin(a)));
  }
  if (hook) p.push_back(gp_Pnt2d(cx + r1, 112)), p.push_back(gp_Pnt2d(cx + r0, 112));
  else p.push_back(gp_Pnt2d(shaft / 2 + 50, 0)), p.push_back(gp_Pnt2d(shaft / 2 + 50, shaft));
  for (int k = steps; k >= 0; --k) {
    const double a = kPi + end * k / steps;
    p.push_back(gp_Pnt2d(cx + r0 * std::cos(a), r1 + r0 * std::sin(a)));
  }
  m.body(std::move(p));
  m.shaft(0, r1, length, shaft, hook ? 100 : 50, d, scale);
  return m.s;
}

Shape anchorEdge(double d, double length, double scale) {
  Maker m;
  m.shaft(0, 0, length, d > 14 ? 16.0 : 10.65, d > 14 ? 100 : 50, d, scale);
  return m.s;
}

double holdDownLength(int bolts) { return 40.0 + 90.0 * bolts; }

std::vector<double> holdDownHoles(int bolts) {
  std::vector<double> at;
  for (int k = 1; k <= bolts; ++k) at.push_back(90.0 * k);
  return at;
}

Shape holdDownCut(int bolts) {
  Maker m;
  m.body({gp_Pnt2d(kHoldDownPlate, kHoldDownBase), gp_Pnt2d(kHoldDownWidth, kHoldDownBase), gp_Pnt2d(kHoldDownWidth, kHoldDownBase + 10),
          gp_Pnt2d(kHoldDownPlate + 8, kGusset), gp_Pnt2d(kHoldDownPlate, kGusset)});
  m.solid(0, 0, kHoldDownPlate, holdDownLength(bolts));
  m.solid(kHoldDownPlate, 0, kHoldDownWidth, kHoldDownBase);
  return m.s;
}

Shape holdDownFront(int bolts) {
  Maker m;
  const double w = kHoldDownWidth / 2, in = w - kHoldDownPlate;
  m.box(-w, 0, w, holdDownLength(bolts));
  for (double s : {-1.0, 1.0}) {
    m.line(s * in, kHoldDownBase, s * in, kGusset, kThin);
    m.line(s * in, kGusset, s * w, kGusset, kThin);
  }
  m.line(-in, kHoldDownBase, in, kHoldDownBase, kThin);
  return m.s;
}

double strapLength(double needed) {
  for (double l : {280.0, 310.0, 340.0, 370.0, 400.0, 430.0})
    if (l >= needed - 1e-9) return l;
  return 0;
}

Shape strapSide(double length, double scale) {
  Maker m;
  m.shaft(kStrapAxis, 90, length, 10.65, 50, 12, scale);
  m.solid(0, 0, 3.2, kStrapPlate);
  return m.s;
}

Shape strapFront(double length, bool screw, double scale) {
  Maker m;
  m.box(-20, 0, 20, kStrapPlate);
  m.circle(0, kStrapHole, 7, kThin);
  if (screw) m.circle(0, kStrapScrew, 2.8, kThin);
  m.shaft(0, 90, length, 10.65, 50, 12, scale);
  return m.s;
}

Shape screwSide(double length, double d) {
  Maker m;
  m.body({gp_Pnt2d(0, -d / 2), gp_Pnt2d(length - d * 1.5, -d / 2), gp_Pnt2d(length, 0), gp_Pnt2d(length - d * 1.5, d / 2), gp_Pnt2d(0, d / 2)}, 0.18);
  m.box(-2.5, -d, 0, d, 0.18);
  for (double x = 6; x < length - d * 2; x += 5) m.line(x - 1.2, -d / 2, x + 1.2, d / 2, 0.09);
  return m.s;
}

const std::vector<Source>& hardwareSources() {
  static const std::string nikko = "https://nikko-ind.jp/wpcms/wp-content/uploads/2026/02/7966e040fbdcc1846cc23d57b4d4fdc0.pdf";
  static const std::vector<Source> all{
      {"アンカーボルト M12・M16（Zマーク）", "M12：軸 10.65、ねじ 50、足 50、埋込み 250、L 400〜500。M16：軸 16、ねじ 100、フックの内 R32、フックの高さ 112、埋込み 360、L 600〜1000",
       "M12 の足の曲げの内半径", nikko, "2026-12-30"},
      {"羽子板ボルト SB-F・SB-F2", "板 3.2×40×130、孔 φ14（端から 25）・φ5.6（端から 50）、軸 10.65（板との重なり 40）、ねじ 50、L 280〜430", "", nikko, "2026-12-30"},
      {"角座金・六角ナット", "W4.5×40、W6.0×54、W9.0×80。ナット M12：二面幅 19・高さ 10、M16：二面幅 24・高さ 13", "", nikko, "2026-12-30"},
      {"六角ボルト M12・M16", "二面幅はナットと同じ", "頭の高さ、ねじの長さ", nikko, "2026-12-30"},
      {"引き寄せ金物 HD-B10〜25", "板 3.2、幅 80、L 220・310・400・490、孔の間隔 90（上端から 40）、底の板 9.2・奥行 80・孔は柱の面から 40、締めしろ 30 以上、M12 ボルト 2・3・4・5 本",
       "両側のリブの高さと形", "https://www.tatsumi-web.com/wp-content/uploads/2020/03/z-mark-01.pdf", "2026-12-30"},
      {"スクリューくぎ ZS50", "長さ 50（名前から）", "径と頭の形", nikko, "2026-12-30"},
  };
  return all;
}
}  // namespace sbr::draw::hardware
