#include "sbr/draw/HardwareShapes.h"

#include <algorithm>
#include <array>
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

// (M20 and M24: JIS B 1180's usual ones, drawn only when the bolt is given so)
double acrossFlats(double d) { return d > 22 ? 36.0 : d > 18 ? 30.0 : d > 14 ? 24.0 : 19.0; }
double headHeight(double d) { return d > 22 ? 15.0 : d > 18 ? 12.5 : d > 14 ? 10.0 : 8.0; }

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

double nutHeight(double d) { return d > 22 ? 19.0 : d > 18 ? 16.0 : d > 14 ? 13.0 : 10.0; }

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
  if (d > 18) return 0;  // no page read gives them
  static const std::vector<double> m12{400, 450, 500}, m16{600, 700, 800, 900, 1000};
  for (double l : d > 14 ? m16 : m12)
    if (l >= needed - 1e-9) return l;
  return 0;
}

Shape anchorSide(double d, double length, double scale) {
  Maker m;
  const bool hook = d > 14;
  const double shaft = hook ? std::max(16.0, d) : 10.65, inner = hook ? 32.0 : 12.0;  // M16: R32 inside (M12's bend: a usual shape)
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
  m.shaft(0, 0, length, d > 14 ? std::max(16.0, d) : 10.65, d > 14 ? 100 : 50, d, scale);
  return m.s;
}

Shape anchorFoot(double d, double length, double scale) {
  Maker m;
  const bool hook = d > 14;
  const double shaft = hook ? std::max(16.0, d) : 10.65, r = shaft / 2;
  m.shaft(0, r, length, shaft, hook ? 100 : 50, d, scale);
  // The bent end in front of the shaft: M12's lies level (a circle), M16's comes up again to 112.
  Points end;
  for (int k = 0; k <= 12; ++k) end.push_back(gp_Pnt2d(-r * std::cos(k * kPi / 12), r - r * std::sin(k * kPi / 12)));
  if (hook) end.push_back(gp_Pnt2d(r, 112)), end.push_back(gp_Pnt2d(-r, 112));
  else
    for (int k = 1; k < 12; ++k) end.push_back(gp_Pnt2d(r * std::cos(k * kPi / 12), r + r * std::sin(k * kPi / 12)));
  m.body(std::move(end));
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

Shape nailFront(double head) {
  Maker m;
  Points p;
  for (int k = 0; k < 12; ++k) p.push_back(gp_Pnt2d(head / 2 * std::cos(k * kPi / 6), head / 2 * std::sin(k * kPi / 6)));
  m.s.bodies.push_back(p);
  m.circle(0, 0, head / 2, 0.15);
  m.line(-0.8, 0, 0.8, 0, 0.15), m.line(0, -0.8, 0, 0.8, 0.15);
  return m.s;
}

namespace {
void nails(Shape& to, const Points& at, double head) {
  for (const gp_Pnt2d& p : at) {
    const Shape nail = nailFront(head);
    for (Item i : nail.items) {
      for (gp_Pnt2d& q : i.points) q.SetCoord(q.X() + p.X(), q.Y() + p.Y());
      i.centre.SetCoord(i.centre.X() + p.X(), i.centre.Y() + p.Y());
      to.items.push_back(std::move(i));
    }
  }
}
}  // namespace

Shape cornerPlate(bool tee) {
  // 2.3×150×200, 25 wide; the foot's band on the lower member, just under the joint.
  Maker m;
  const double low = -32, top = low + 200, l = tee ? -12.5 : 0, r = l + 25, end = tee ? 75 : 150, start = tee ? -75 : 0;
  Points p{gp_Pnt2d(start, low), gp_Pnt2d(end, low), gp_Pnt2d(end, low + 25), gp_Pnt2d(r, low + 25), gp_Pnt2d(r, top), gp_Pnt2d(l, top)};
  if (tee) p.push_back(gp_Pnt2d(l, low + 25)), p.push_back(gp_Pnt2d(start, low + 25));
  m.body(std::move(p));
  Points at;
  for (int k = 0; k < 5; ++k) {  // five in each, in two lines
    at.push_back(gp_Pnt2d(l + (k % 2 ? 17.5 : 7.5), 25 + 32.0 * k));
    at.push_back(gp_Pnt2d(start + 12 + (150.0 - 24) / 4 * k, low + (k % 2 ? 17.5 : 7.5)));
  }
  nails(m.s, at, kZn65Head);
  return m.s;
}

Shape gablePlate() {
  // 2.3×70×115: two legs from a point; the mark on it at the joint, 50 over the feet.
  Maker m;
  const double low = -50, top = 65;
  m.body({gp_Pnt2d(-7, top), gp_Pnt2d(7, top), gp_Pnt2d(35, low + 24), gp_Pnt2d(35, low + 8), gp_Pnt2d(30, low), gp_Pnt2d(21, low), gp_Pnt2d(3, low + 70),
          gp_Pnt2d(-3, low + 70), gp_Pnt2d(-21, low), gp_Pnt2d(-30, low), gp_Pnt2d(-35, low + 8), gp_Pnt2d(-35, low + 24)});
  m.line(-7, top - 5, 7, top - 5, kThin);  // the claw on the column
  Points at;
  for (double s : {-1.0, 1.0})
    for (const auto& [x, y] : {std::pair{7.5, 45.0}, {14.5, 18.0}, {22.0, -14.0}, {27.0, -37.0}}) at.push_back(gp_Pnt2d(s * x, s < 0 ? y : y - 6));
  nails(m.s, at, kZn90Head);
  return m.s;
}

Shape clampFront(double length) {
  Maker m;
  m.box(-3, -length / 2, 3, length / 2);
  for (double s : {-1.0, 1.0}) m.line(-3, s * (length / 2 - 6), 3, s * (length / 2 - 6), kThin);  // where its legs go in
  return m.s;
}

double stripLength(double needed) {
  for (double l : {300.0, 330.0, 360.0, 390.0, 420.0, 450.0})
    if (l >= needed - 1e-9) return l;
  return 0;
}

Shape stripFront(double length, bool screws) {
  Maker m;
  const double e = length / 2;
  m.box(-20, -e, 20, e);
  for (double s : {-1.0, 1.0}) m.circle(0, s * (e - 30), 7, kThin);
  if (screws) nails(m.s, {gp_Pnt2d(0, e - 60), gp_Pnt2d(0, 0), gp_Pnt2d(0, -(e - 60))}, kZs50Head);
  return m.s;
}

Shape plateWasherBolt(double length, double scale) {
  Maker m;
  m.shaft(0, 0, length, 16, 50, 16, scale);
  m.box(-40, -9, 40, 0);
  return m.s;
}

BracePlate bracePlate(bool two, double angle, double braceWidth) {
  BracePlate out;
  Maker m;
  const double a = std::clamp(angle, 30.0, 80.0) * kPi / 180, c = std::cos(a), s = std::sin(a);
  const Points shape = two ? Points{gp_Pnt2d(-62, -75), gp_Pnt2d(98, -75), gp_Pnt2d(143, -20), gp_Pnt2d(143, 95), gp_Pnt2d(90, 205), gp_Pnt2d(-62, 205)}
                           : Points{gp_Pnt2d(-55, -62), gp_Pnt2d(85, -62), gp_Pnt2d(120, -20), gp_Pnt2d(120, 85), gp_Pnt2d(78, 150), gp_Pnt2d(-55, 150)};
  m.body(shape);
  // Along the brace's own middle: the bolt, then the nails round it, as many as the notice asks, where the plate has them.
  const auto on = [&](double along, double across) {
    return gp_Pnt2d(braceWidth / 2 / s + along * c - across * s, along * s + across * c);
  };
  const auto fits = [&](const gp_Pnt2d& p) {  // 10 inside the plate, off the column and the sill
    for (int k = 0; k < 8; ++k)
      if (!within(shape, gp_Pnt2d(p.X() + 10 * std::cos(k * kPi / 4), p.Y() + 10 * std::sin(k * kPi / 4)))) return false;
    return p.X() > 8 && p.Y() > 8;
  };
  double bolt = 85;
  while (bolt > 45 && !fits(on(bolt + 12, 0))) bolt -= 5;
  out.bolt = on(bolt, 0);
  const std::size_t want = two ? 7 : 3;
  for (double step : {0.0, 9.0})
    for (double t = 25 + step; t < 230 && out.brace.size() < want; t += 24)
      for (double w : {-26.0, 0.0, 26.0}) {
        const gp_Pnt2d p = on(t + (w == 0 ? 10 : w > 0 ? 6 : 0), w);
        bool clear = fits(p) && p.Distance(out.bolt) > 24 && out.brace.size() < want;
        for (const gp_Pnt2d& q : out.brace) clear = clear && p.Distance(q) > 17;
        if (clear) out.brace.push_back(p);
      }
  const int col = two ? 5 : 3, sill = two ? 5 : 4;
  const double high = two ? 185 : 130, wide = two ? 78 : 72;
  for (int k = 0; k < col; ++k) out.column.push_back(gp_Pnt2d(k % 2 ? -22 : -42, 22 + (high - 22) * k / (col - 1)));
  for (int k = 0; k < sill; ++k) out.sill.push_back(gp_Pnt2d(-30 + (wide + 30) * k / (sill - 1), k % 2 ? -24 : -48));
  const double head = two ? kZs50Head : kZn65Head;
  nails(m.s, out.column, head), nails(m.s, out.sill, head), nails(m.s, out.brace, head);
  m.circle(out.bolt.X(), out.bolt.Y(), 14);  // the square-necked bolt's flat round head
  m.circle(out.bolt.X(), out.bolt.Y(), 6, kThin);
  out.front = m.s;
  return out;
}

Shape twistStrap(double length) {
  Maker m;
  const double h = length / 2, t = 0.8;
  m.body({gp_Pnt2d(-10, -h), gp_Pnt2d(10, -h), gp_Pnt2d(10, -14), gp_Pnt2d(8, -6), gp_Pnt2d(t, 10), gp_Pnt2d(t, h), gp_Pnt2d(-t, h), gp_Pnt2d(-t, 10), gp_Pnt2d(-8, -6),
          gp_Pnt2d(-10, -14)});
  m.line(-9, -9, 3, 5, kThin);  // the twist
  Points at;
  const int n = length > 130 ? 3 : 2;
  for (int k = 0; k < n; ++k) at.push_back(gp_Pnt2d(k % 2 ? 3 : -3, -h + 9 + (h - 9 - 20) * k / (n - 1)));
  nails(m.s, at, kZn40Head);
  return m.s;
}
double twistLength(double plumb) {
  for (double l : {150.0, 120.0, 90.0})
    if (l / 2 <= plumb - 3) return l;
  return 0;
}

bool saddleFits(double rafterWidth, double plumb) { return rafterWidth <= 50 + 1e-6 && plumb <= 100 + 1e-6; }
namespace {
constexpr double kSaddleBend = 4;  // under the joint: from here the leg lies on the bearer's face
double saddleOpen(double plumb, double room) {  // the legs' angle from upright
  const double leg = 175 - plumb - kSaddleBend, down = std::clamp((room - 10 - kSaddleBend) / leg, 0.35, std::cos(15 * kPi / 180));
  return std::acos(down);
}
}  // namespace
Shape saddleFront(double plumb, double room) {
  Maker m;
  const double t = 1.2, in = 25, open = saddleOpen(plumb, room), leg = 175 - plumb - kSaddleBend, flat = std::max(leg - 75, 8.0);
  Points at;
  for (double s : {-1.0, 1.0}) {
    // Down the rafter's side on edge, turned onto the bearer's face, opened.
    const gp_Pnt2d a(s * (in + t / 2), -kSaddleBend);
    const double du = s * std::sin(open), dv = -std::cos(open), nu = std::cos(open), nv = s * std::sin(open);
    const auto on = [&](double l, double w) { return gp_Pnt2d(a.X() + du * l + nu * w, a.Y() + dv * l + nv * w); };
    m.body({gp_Pnt2d(a.X() - t / 2, plumb), gp_Pnt2d(a.X() - t / 2, -kSaddleBend), on(flat, -9), on(leg, -9), on(leg, 9), on(flat, 9), gp_Pnt2d(a.X() + t / 2, -kSaddleBend),
            gp_Pnt2d(a.X() + t / 2, plumb)});
    for (double l : {63.0, 37.5, 12.0}) at.push_back(on(leg - l, 0));
  }
  m.solid(-in - t, plumb, in + t, plumb + t);
  m.box(-kZn40Head / 2, plumb + t, kZn40Head / 2, plumb + t + 1.5, 0.18);
  nails(m.s, at, kZn40Head);
  return m.s;
}
Shape saddleSide(double plumb, double slope, double room) {
  Maker m;
  const double t = 1.2, leg = 175 - plumb - kSaddleBend, turn = -kSaddleBend - 12, low = -kSaddleBend - leg * std::cos(saddleOpen(plumb, room));
  const double l = -9.6, r = 8.4;
  m.body({gp_Pnt2d(l, plumb + slope * l + t), gp_Pnt2d(r, plumb + slope * r + t), gp_Pnt2d(r, 8), gp_Pnt2d(0, turn), gp_Pnt2d(0, low), gp_Pnt2d(-t, low), gp_Pnt2d(-t, turn),
          gp_Pnt2d(l, 8)});
  m.line(l, plumb + slope * l, r, plumb + slope * r, kThin);
  return m.s;
}

Shape cornerSide() {
  Maker m;
  const double t = 2.3;
  for (const auto& [x, y, turn, length] : {std::array{t, 70.0, 180.0, 65.0}, {41.5, t, -90.0, 90.0}}) {
    Shape screw = screwSide(length, 5.5);
    const double c = std::cos(turn * kPi / 180), s = std::sin(turn * kPi / 180);
    const auto move = [&, x = x, y = y](gp_Pnt2d& p) { p = gp_Pnt2d(x + p.X() * c - p.Y() * s, y + p.X() * s + p.Y() * c); };
    for (Item& i : screw.items) {
      for (gp_Pnt2d& p : i.points) move(p);
      m.s.items.push_back(std::move(i));
    }
    for (Points& b : screw.bodies) {
      for (gp_Pnt2d& p : b) move(p);
      m.s.bodies.push_back(std::move(b));
    }
  }
  const Points plate{gp_Pnt2d(0, 80), gp_Pnt2d(0, 60), gp_Pnt2d(33, 0), gp_Pnt2d(50, 0), gp_Pnt2d(50, t), gp_Pnt2d(34.4, t), gp_Pnt2d(t, 60.6), gp_Pnt2d(t, 80)};
  m.s.bodies.push_back(plate);
  Item i;
  i.kind = Item::Kind::Fill;
  i.pen = Pen::Visible;
  i.points = plate;
  m.s.items.push_back(std::move(i));
  return m.s;
}
Shape cornerFront() {
  Maker m;
  m.box(-25, 0, 25, 80);
  m.line(-25, 60, 25, 60, kThin), m.line(-25, 2.3, 25, 2.3, kThin);
  Points slot{gp_Pnt2d(-8, 2.3)};
  for (int k = 0; k <= 8; ++k) slot.push_back(gp_Pnt2d(-8 * std::cos(k * kPi / 8), 34 + 8 * std::sin(k * kPi / 8)));
  slot.push_back(gp_Pnt2d(8, 2.3));
  for (std::size_t k = 0; k + 1 < slot.size(); ++k) m.line(slot[k].X(), slot[k].Y(), slot[k + 1].X(), slot[k + 1].Y(), kThin);
  nails(m.s, {gp_Pnt2d(-16, 70), gp_Pnt2d(0, 70), gp_Pnt2d(16, 70)}, 9);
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
      {"スクリューくぎ ZS50、太めくぎ ZN65・ZN90", "長さ（名前から）", "径と頭の形・大きさ", nikko, "2026-12-30"},
      {"かすがい C120", "径 6、長さ 120、足 45", "", nikko, "2026-12-30"},
      {"座金付きボルト M16W", "座金 80×80×9、軸 16、ねじ 50", "", nikko, "2026-12-30"},
      {"かど金物 CP-L・CP-T", "2.3×150×200、幅 25、ZN65 10 本", "くぎの位置", "https://www.tatsumi-web.com/wp-content/uploads/2025/03/5-Z-CP.VP_.pdf", "2026-12-30"},
      {"山形プレート VP", "2.3×70×115、足の先から印まで 50、ZN90 8 本", "くぎの位置、足の幅", "https://www.tatsumi-web.com/wp-content/uploads/2025/03/5-Z-CP.VP_.pdf", "2026-12-30"},
      {"短ざく金物 S", "3.2×40、L 300〜450、M12 2 本（端から 30）、ZS50 3 本", "くぎの位置", "https://www.tatsumi-web.com/wp-content/uploads/2020/03/z-mark-06.pdf", "2026-12-30"},
      {"筋かいプレート BP・BP-2", "使う物と本数：BP（30×90 用）ZN65 10 本、BP-2（45×90 用）ZS50 17 本（柱 5・横架材 5・筋かい 7）、角根平頭ボルト M12 1 本、小型角座金 W2.3×30",
       "板の形と大きさ、くぎの位置、ボルトの頭", "https://catalog.mitsuboshi-shoji.co.jp/catalog/1869", "2026-12-30"},
      {"ひねり金物 ST-9・12・15", "1.6×20×90・120・150、太めくぎ ZN40 4・4・6 本。桁の芯を峠にする時は勾配 5/10 以上、上端が垂木の上から出ない", "ひねりの長さ、くぎの位置",
       "https://www.tatsumi-web.com/wp-content/uploads/2020/03/z-mark-08.pdf", "2026-12-31"},
      {"くら金物 SS", "板 1.2、幅 18、上の幅 50、脚 175（100＋75）、太めくぎ ZN40 7 本", "くぎの位置、脚の開き", "https://www.tatsumi-web.com/wp-content/uploads/2020/03/z-mark-13.pdf", "2026-12-31"},
      {"コーナー金物 CP・ZS", "2.3、幅 50、背板 80（上の 20 が柱に付く）、座板の先まで 50（うち 17 が横架材に付く）、孔 φ6.7、専用ねじ STS・C65 3 本（柱の側）・STS・HC90 3 本（横架材の側）", "ねじの径と位置、中の孔の形",
       "https://www.tatsumi-web.com/wp-content/uploads/2020/03/z-mark-20.pdf", "2026-12-31"},
      {"火打金物 HB", "2.3、端の幅 65、ボルトの孔の間 990、六角ボルト M12 2 本、平くぎ ZF55 6 本（各端 3 本）、小型角座金 W2.3×30（金物の側）・角座金 W4.5×40", "棒の断面の形、端の板の長さ、くぎの位置",
       "https://www.tatsumi-web.com/wp-content/uploads/2020/03/z-mark-15.pdf", "2026-12-31"},
      {"小屋組の留め付け（標準の例）", "垂木と棟木・母屋・軒桁：くら金物 SS・太めくぎ ZN40、小屋束の上下：短ほぞ差し・コーナー金物 CP・ZS、木の火打梁：90×90 以上・かたぎ大入れ・六角ボルト締め（いずれも同等以上）",
       "かたぎ大入れの深さ、ボルトの向きと位置", "https://www.inoueshoin.co.jp/e-flat35/sample/flatd_moku2025_sample.pdf", "2026-12-31"},
      {"柱のほぞ（標準の例）", "厚さ 30、幅 85〜88、短ほぞの長さ 45〜60、長ほぞ 90", "", "https://www.pref.gifu.lg.jp/uploaded/attachment/303424.pdf", "2026-12-30"},
      {"込み栓（公開の一例）", "18 角（120 角・長ほぞ 30×90 の試験体）", "", "https://www.hro.or.jp/upload/12199/543-1.pdf", "2026-12-30"},
  };
  return all;
}
}  // namespace sbr::draw::hardware
