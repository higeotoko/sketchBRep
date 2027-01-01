// Lane sashshape1 (docs/lanes/sashshape1.md). See SashSection.h.
#include "sbr/InputGuard.h"  // lane importfuzz1
#include "sbr/doc/SashSection.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <tuple>

#include <nlohmann/json.hpp>

namespace sbr::doc {
namespace {
namespace fs = std::filesystem;
using nlohmann::json;
using Loop = std::vector<gp_Pnt2d>;

double areaOf(const Loop& l) {
  double a = 0;
  for (std::size_t i = 0; i < l.size(); ++i) a += l[i].X() * l[(i + 1) % l.size()].Y() - l[(i + 1) % l.size()].X() * l[i].Y();
  return a / 2;
}
double roundOf(const Loop& l) {
  double r = 0;
  for (std::size_t i = 0; i < l.size(); ++i) r += l[i].Distance(l[(i + 1) % l.size()]);
  return r;
}

// ---- The standard sash: every extrusion a set of plates (rectangles), joined into one outline with its hollows ----
struct Plate {
  double a0, a1, d0, d1;
};
// The outlines of the plates of `on` less those of `off`: the outer loops anticlockwise, the hollows clockwise.
std::vector<Loop> joined(const std::vector<Plate>& on, const std::vector<Plate>& off) {
  std::vector<double> as, ds;
  for (const auto* list : {&on, &off})
    for (const Plate& p : *list) as.insert(as.end(), {p.a0, p.a1}), ds.insert(ds.end(), {p.d0, p.d1});
  for (auto* v : {&as, &ds}) {
    std::sort(v->begin(), v->end());
    v->erase(std::unique(v->begin(), v->end(), [](double x, double y) { return std::abs(x - y) < 1e-6; }), v->end());
  }
  const int n = static_cast<int>(as.size()) - 1, m = static_cast<int>(ds.size()) - 1;
  const auto filled = [&](int i, int j) {
    if (i < 0 || j < 0 || i >= n || j >= m) return false;
    const double a = (as[static_cast<std::size_t>(i)] + as[static_cast<std::size_t>(i) + 1]) / 2, d = (ds[static_cast<std::size_t>(j)] + ds[static_cast<std::size_t>(j) + 1]) / 2;
    const auto in = [&](const Plate& p) { return a > p.a0 && a < p.a1 && d > p.d0 && d < p.d1; };
    return std::any_of(on.begin(), on.end(), in) && std::none_of(off.begin(), off.end(), in);
  };
  // The sides between a filled cell and an empty one, the filled one on the left of the way they go.
  using Node = std::pair<int, int>;
  std::multimap<Node, Node> sides;
  for (int i = 0; i < n; ++i)
    for (int j = 0; j < m; ++j) {
      if (!filled(i, j)) continue;
      if (!filled(i, j - 1)) sides.insert({{i, j}, {i + 1, j}});
      if (!filled(i + 1, j)) sides.insert({{i + 1, j}, {i + 1, j + 1}});
      if (!filled(i, j + 1)) sides.insert({{i + 1, j + 1}, {i, j + 1}});
      if (!filled(i - 1, j)) sides.insert({{i, j + 1}, {i, j}});
    }
  std::vector<Loop> out;
  while (!sides.empty()) {
    const Node first = sides.begin()->first;
    Node from = first, to = sides.begin()->second;
    sides.erase(sides.begin());
    std::vector<Node> nodes{from};
    while (to != first) {
      nodes.push_back(to);
      const auto [lo, hi] = sides.equal_range(to);
      if (lo == hi) break;
      auto next = lo;
      // Where two corners touch, the way that turns left stays with its own body.
      for (auto it = lo; it != hi; ++it) {
        const int turn = (to.first - from.first) * (it->second.second - to.second) - (to.second - from.second) * (it->second.first - to.first);
        if (turn > 0) next = it;
      }
      from = to, to = next->second;
      sides.erase(next);
    }
    Loop loop;
    for (std::size_t k = 0; k < nodes.size(); ++k) {  // only its corners
      const Node &p = nodes[(k + nodes.size() - 1) % nodes.size()], &q = nodes[k], &r = nodes[(k + 1) % nodes.size()];
      if ((p.first == q.first && q.first == r.first) || (p.second == q.second && q.second == r.second)) continue;
      loop.push_back(gp_Pnt2d(as[static_cast<std::size_t>(q.first)], ds[static_cast<std::size_t>(q.second)]));
    }
    if (loop.size() >= 4) out.push_back(std::move(loop));
  }
  return out;
}

constexpr double kMetal = 1.3, kResin = 1.8;
// The plate's hollow box: what is taken out of it.
Plate inside(const Plate& p, double t) { return {p.a0 + t, p.a1 - t, p.d0 + t, p.d1 - t}; }

// What one end is made at: a counted from `origin` the way of `sign`.
struct End {
  SashSide side;
  double origin, sign;
};

struct Make {
  SashSection& s;
  void add(const End& e, SashRole role, int leaf, SashMaterial material, const std::vector<Plate>& on, const std::vector<Plate>& off = {}) {
    std::vector<Loop> loops = joined(on, off);
    std::vector<SashProfile> made;
    for (const Loop& l : loops)
      if (areaOf(l) > 0) made.push_back({role, e.side, leaf, material, l, {}});
    for (const Loop& l : loops)
      if (areaOf(l) < 0) {
        // Its body: the smallest outline round it.
        SashProfile* best = nullptr;
        for (SashProfile& p : made) {
          bool in = false;
          const gp_Pnt2d q = l.front();
          for (std::size_t i = 0, j = p.outline.size() - 1; i < p.outline.size(); j = i++) {
            const gp_Pnt2d &x = p.outline[i], &y = p.outline[j];
            if ((x.Y() > q.Y() + 1e-7) != (y.Y() > q.Y() + 1e-7) && q.X() + 1e-7 < (y.X() - x.X()) * (q.Y() + 1e-7 - x.Y()) / (y.Y() - x.Y()) + x.X()) in = !in;
          }
          if (in && (!best || areaOf(p.outline) < areaOf(best->outline))) best = &p;
        }
        if (best) best->holes.push_back(l);
      }
    for (SashProfile& p : made) {
      const auto put = [&](Loop& l) {
        for (gp_Pnt2d& q : l) q.SetX(e.origin + e.sign * q.X());
        if (e.sign < 0) std::reverse(l.begin(), l.end());
      };
      put(p.outline);
      for (Loop& h : p.holes) put(h);
      s.profiles.push_back(std::move(p));
    }
  }
};

struct Glazing {
  std::vector<double> panes, gaps;
  double thick() const {
    double t = 0;
    for (const double p : panes) t += p;
    for (const double g : gaps) t += g;
    return t;
  }
};
// A leaf is as deep as its glass asks: the outer wall, the pocket (1 mm of gasket at each face), the inner wall, the resin.
double leafDepth(const Glazing& g) { return g.thick() + 2.0 + 2 * kMetal + 4.7; }

// One rail or stile of a leaf: from its outer edge `a0`; a groove `groove` deep that goes over the frame's rail (0: closed
// there); the glass's edge at `edge`; the mouth of the pocket at `mouth`. Its outside face at `out`.
void rail(Make& m, const End& e, SashRole role, int leaf, const Glazing& g, double a0, double groove, double edge, double mouth, double out) {
  const double in = out - leafDepth(g), wall = in + 4.7;  // the inner metal wall
  std::vector<Plate> metal{{a0, mouth, out - kMetal, out}, {a0, edge - 4.0, wall, wall + kMetal}, {edge - 4.0 - kMetal, edge - 4.0, wall, out}};
  metal.push_back({a0 + groove, a0 + groove + kMetal, wall, out});
  metal.push_back({mouth - kMetal, mouth, out - 2.2, out});  // the lip the gasket sits behind
  m.add(e, role, leaf, SashMaterial::Aluminium, metal);
  const double joint = std::max(a0 + 6.0, edge - 9.0);
  const Plate cover{a0, joint, in, wall}, bead{joint, mouth, in, wall + kMetal};
  if (joint - a0 > 2 * kResin + 1) m.add(e, role, leaf, SashMaterial::Resin, {cover}, {inside(cover, kResin)});
  m.add(e, SashRole::Bead, leaf, SashMaterial::Resin, {bead}, {inside(bead, 1.4)});
  const double glassOut = out - kMetal - 1.0, glassIn = glassOut - g.thick();
  m.add(e, SashRole::Gasket, leaf, SashMaterial::Rubber, {{mouth - 5.0, mouth - kMetal, glassOut, glassOut + 1.0}});
  m.add(e, SashRole::Gasket, leaf, SashMaterial::Rubber, {{mouth - 5.0, mouth, glassIn - 1.0, glassIn}});
  if (e.side == SashSide::Low && m.s.upright) m.add(e, SashRole::Gasket, leaf, SashMaterial::Rubber, {{edge - 4.0, edge, glassIn + 1.0, glassOut - 1.0}});  // the setting block
  // The spacers at the panes' edges.
  double d = glassOut;
  for (std::size_t k = 0; k < g.gaps.size() && k < g.panes.size(); ++k) {
    d -= g.panes[k];
    const Plate spacer{edge + 3.0, edge + 9.5, d - g.gaps[k], d};
    m.add(e, SashRole::Spacer, leaf, SashMaterial::Aluminium, {spacer}, {inside(spacer, 0.6)});
    m.add(e, SashRole::Gasket, leaf, SashMaterial::Rubber, {{edge, edge + 3.0, d - g.gaps[k], d}});
    d -= g.gaps[k];
  }
}
void panes(Make& m, int leaf, const Glazing& g, double from, double to, double out) {
  if (to - from < 20) return;
  double d = out - kMetal - 1.0;
  for (std::size_t k = 0; k < g.panes.size(); ++k) {
    m.add({SashSide::Middle, 0, 1}, SashRole::Glass, leaf, SashMaterial::Glass, {{from, to, d - g.panes[k], d}});
    d -= g.panes[k] + (k < g.gaps.size() ? g.gaps[k] : 0);
  }
}

// The frame at one end: the metal body with its nailing fin and its outer nose, `more` (rails, stops) one with it, and the
// resin on the room's side with the angle that holds the 額縁, whose face is `inset` from the end.
// `slot`: taken out of both (a 引込み戸's leaf goes through its jamb).
void frameEnd(Make& m, const End& e, double inset, const std::vector<Plate>& more, std::vector<Plate> off = {}, double foot = 0, const std::vector<Plate>& slot = {}) {
  off.insert(off.end(), slot.begin(), slot.end());
  const double depth = m.s.depth, fin = m.s.fin;
  std::vector<Plate> metal{{foot, foot + kMetal, 25.0, depth - 2.0},                       // the web
                           {foot - 28.0, foot + kMetal, fin, fin + kMetal},                 // the nailing fin, its back at `fin`
                           {foot, foot + 14.0, depth - 2.0 - kMetal, depth - 2.0},          // the nose
                           {foot + 14.0 - kMetal, foot + 14.0, depth - 7.0, depth - 2.0}};
  metal.insert(metal.end(), more.begin(), more.end());
  m.add(e, SashRole::Frame, -1, SashMaterial::Aluminium, metal, off);
  if (inset > foot + 4)
    m.add(e, SashRole::Frame, -1, SashMaterial::Resin,
          {{foot, foot + kResin, 12.0, 25.0}, {foot, inset, 12.0, 12.0 + kResin}, {inset - kResin, inset, 0.0, 12.0 + kResin}, {foot, foot + 6.0, 25.0 - kResin, 25.0}}, slot);
}

// ---- Lane sashshape2: hung leaves, one or more, opening out or in ----
constexpr double kBarWeb = 12.0;    // between the two webs of a 無目
constexpr double kBarInset = 30.0;  // its seen edges from its webs, as the head's
// What a hung leaf of this kind is made at. Outward: it shuts from outside against the stop, its outside face just inside the
// frame's nose. Inward: from the room against the same stop turned over, its room face just inside the frame's, and clear of the
// 額縁 it opens through.
struct Hinged {
  bool door = false, solid = false, inward = false;
  double thick = 0, out = 0;     // its depth; its outside face
  double stop0 = 0, stop1 = 0;   // the stop's plate
  double side = 16, head = 16, sill = 19;  // its edges from the frame's ends
  double wide = 24;              // of its stiles and rails, to the glass
  double inside() const { return inward ? out : stop1; }  // the seal's from here, 3 thick
  std::vector<Plate> stops(double high) const {
    return inward ? std::vector<Plate>{{0.0, high, stop0, stop1}, {high - kMetal, high, stop0 - 1.5, stop1}} : std::vector<Plate>{{0.0, high, stop0, stop1}, {high - kMetal, high, stop0, stop1 + 1.5}};
  }
  double light(const Glazing& g) const { return inward ? out : stop1 + 3.0 + leafDepth(g); }  // a fixed light's outside face, on the same stop
};
Hinged hingedOf(const SashAsk& ask, const Glazing& g, double depth) {
  Hinged q;
  q.door = ask.way == SashWay::GlassDoor || ask.way == SashWay::EntranceDoor, q.solid = ask.way == SashWay::EntranceDoor, q.inward = ask.inward;
  q.thick = q.solid ? 40.0 : leafDepth(g);
  q.out = ask.inward ? 4.0 + q.thick : depth - 5.0;
  q.stop1 = ask.inward ? q.out + 3.0 + kMetal : q.out - q.thick - 3.0, q.stop0 = q.stop1 - kMetal;
  if (ask.inward) q.side = 38.0, q.head = 33.0;
  const bool folding = ask.set == SashSet::Folding;
  q.sill = q.door && ask.toFloor ? 48.0 : ask.inward ? 43.0 : folding ? 26.0 : 19.0;
  q.wide = q.solid ? 0.0 : !q.door ? 24.0 : folding ? 45.0 : 70.0;
  return q;
}
struct LeafEdges {
  int leaf;
  double lo, hi;
};
constexpr double kJointGap = 4.0;
std::vector<LeafEdges> hingedLeaves(const SashAsk& ask, const Hinged& q) {
  std::vector<double> joints;
  if (ask.set == SashSet::Pair) joints.push_back(ask.meet > 0 ? ask.meet : ask.W / 2);
  if (ask.set == SashSet::Folding)
    for (int k = 1; k < ask.folds; ++k) joints.push_back(q.side + (ask.W - 2 * q.side) * k / ask.folds);
  std::vector<LeafEdges> out;
  double from = q.side;
  for (const double j : joints) out.push_back({static_cast<int>(out.size()), from, j - kJointGap / 2}), from = j + kJointGap / 2;
  out.push_back({static_cast<int>(out.size()), from, ask.W - q.side});
  return out;
}
// 折れ戸: the groove in the head and the sill its guides run in, and the guide.
void guide(Make& m, const End& e, const Hinged& q, double base, double a0, std::vector<Plate>& more) {
  const double d = std::max(q.out - q.thick / 2, 22.0);  // (opening in: clear of the resin on the room's side)
  for (const double at : {d - 6.0 - kMetal, d + 6.0}) more.push_back({base, a0 - 5.0, at, at + kMetal});
  m.add(e, SashRole::Other, 0, SashMaterial::Steel, {{a0 - 8.0, a0, d - 2.5, d + 2.5}});
}
// 無目: the bar across between the leaves and the light over them: two webs back to back in one hollow, a nose and a stop (or the
// tracks) both ways, a cover of resin on the room's side. `web`: its lower web.
void mullion(Make& m, double web, const std::vector<Plate>& down, const std::vector<Plate>& up) {
  const double depth = m.s.depth, w = web, x = web + kBarWeb;
  std::vector<Plate> metal{{w, w + kMetal, 25.0, depth - 2.0}, {x - kMetal, x, 25.0, depth - 2.0}, {w, x, 25.0, 25.0 + kMetal}, {w, x, m.s.fin, m.s.fin + kMetal},
                           {w - 14.0, x + 14.0, depth - 2.0 - kMetal, depth - 2.0}, {w - 14.0, w - 14.0 + kMetal, depth - 7.0, depth - 2.0}, {x + 14.0 - kMetal, x + 14.0, depth - 7.0, depth - 2.0}};
  for (const Plate& p : down) metal.push_back({w - p.a1, w - p.a0, p.d0, p.d1});
  for (const Plate& p : up) metal.push_back({x + p.a0, x + p.a1, p.d0, p.d1});
  const End here{SashSide::Middle, 0, 1};
  m.add(here, SashRole::Frame, -1, SashMaterial::Aluminium, metal);
  const Plate cover{w - kBarInset, x + kBarInset, 0.0, 12.0 + kResin};
  m.add(here, SashRole::Frame, -1, SashMaterial::Resin, {cover}, {inside(cover, kResin)});
}
// The lower web of the 無目 asked for.
std::optional<double> barWeb(const SashAsk& ask) {
  if (!(ask.transom > 0)) return std::nullopt;
  return ask.H - ask.transom - kBarInset - kBarWeb;
}
// A level section with its left and right changed over.
void turnOver(SashSection& s) {
  for (SashProfile& p : s.profiles) {
    p.side = p.side == SashSide::Low ? SashSide::High : p.side == SashSide::High ? SashSide::Low : SashSide::Middle;
    const auto put = [&](Loop& l) {
      for (gp_Pnt2d& q : l) q.SetX(s.span - q.X());
      std::reverse(l.begin(), l.end());
    };
    put(p.outline);
    for (Loop& h : p.holes) put(h);
  }
  std::swap(s.insetLow, s.insetHigh);
}
Glazing glazingOf(const SashAsk& ask) {
  Glazing g{ask.panes, ask.gaps};
  // The deepest glass two leaves have room for one behind the other in the frame.
  if (g.panes.empty() || g.gaps.size() + 1 != g.panes.size() || g.thick() > (ask.way == SashWay::Sliding || ask.way == SashWay::Hung ? 26.0 : 40.0)) g = {{3, 3}, {16}};
  return g;
}

// ---- Lane sashshape3: the sliding leaves, and how deep the frame is for them ----
constexpr double kUsualDepth = 103.0, kOutside = 51.0;  // the usual frame; of any, what is outside of the fin
constexpr double kBehind = 14.0;  // 引込み: how much farther in its leaf runs: behind the board the fin is fixed to (12.5 at most), in a frame so much deeper
int tracksIn(const SashAsk& ask) { return ask.way == SashWay::Sliding && ask.set == SashSet::Triple ? 3 : 2; }
double depthOf(const SashAsk& ask, const Glazing& g) {
  if (ask.depth > 0) return ask.depth + 2.0;  // (nothing of the section is in its outermost 2 mm)
  return kUsualDepth + (tracksIn(ask) - 2) * (leafDepth(g) + 5.0) + (ask.set == SashSet::Pocket ? kBehind : 0.0);
}
// The leaves' outside faces, from the outermost track in. In a deeper frame than it must be they keep to the outside.
std::vector<double> tracksOf(const SashAsk& ask, const Glazing& g, double depth) {
  const int n = tracksIn(ask);
  const double each = leafDepth(g) + 5.0, inner = 50.0 + depth - kUsualDepth - (n - 2) * each;
  std::vector<double> outs;
  for (int k = n - 1; k >= 0; --k) outs.push_back(std::min(depth - 14.0, inner + k * each));
  if (ask.set == SashSet::Pocket) outs.back() -= kBehind;
  return outs;
}
std::pair<double, double> sashPocketOf(const std::vector<double>& outs, const Glazing& g) { return {outs.back() - leafDepth(g), outs.back()}; }
// As they stand before the section is turned over (those that shut at the right, as seen from the room).
std::vector<SashSlide> slidesOf(const SashAsk& ask) {
  constexpr double kJamb = 7.0, kOver = 18.0;  // from the frame's end; how far past the joint each of two goes
  const double W = ask.W;
  switch (ask.set) {
    case SashSet::Parting: return {{0, kJamb, W / 4 + kOver, 0, false}, {1, W / 4 - kOver, W / 2 - 2.0, 1, true}, {2, W / 2 + 2.0, W * 3 / 4 + kOver, 1, true}, {3, W * 3 / 4 - kOver, W - kJamb, 0, false}};
    case SashSet::Triple: return {{0, kJamb, W / 3 + kOver, 0, ask.active == SashSide::Middle}, {1, W / 3 - kOver, W * 2 / 3 + kOver, 1, true}, {2, W * 2 / 3 - kOver, W - kJamb, 2, true}};
    case SashSet::Pocket: return {{1, 1.0, W - kJamb, 1, true}};
    default: return {{0, kJamb, W / 2 + kOver, 0, ask.set != SashSet::Halves}, {1, W / 2 - kOver, W - kJamb, 1, true}};
  }
}
bool turned(const SashAsk& ask) { return (ask.set == SashSet::Halves || ask.set == SashSet::Triple || ask.set == SashSet::Pocket) && ask.active == SashSide::Low; }

SashSection standard(const SashAsk& ask, bool upright) {
  SashSection s;
  s.upright = upright;
  s.span = upright ? ask.H : ask.W;
  s.insetLow = upright ? (ask.toFloor ? 0.0 : 40.0) : 35.0;
  s.insetHigh = upright && !ask.raked() ? 30.0 : 35.0;  // (under a slope the head is mitred with the jambs: one section)
  const Glazing g = glazingOf(ask);
  s.depth = depthOf(ask, g), s.fin = s.depth - kOutside;
  Make m{s};
  const End low{SashSide::Low, 0, 1}, high{SashSide::High, s.span, -1};
  const double outer = tracksOf(ask, g, s.depth).front(), inner = tracksOf(ask, g, s.depth).back();  // the leaves' outside faces
  const double middle = s.span / 2;
  const auto trackAt = [&](double out) { return out - (leafDepth(g) - 4.7) / 2; };  // the frame's rail runs under a leaf's groove
  // The sill's own height: at a floor its top is the frame's low end.
  const double foot = upright && ask.toFloor ? -40.0 : 0.0;
  const End sill{SashSide::Low, foot, 1};
  const double sillInset = 40.0;
  const auto sillBody = [&](std::vector<Plate> more) {
    // A hollow sill in two steps, the outer one lower; the water leaves through its nose (水抜き).
    std::vector<Plate> body{{16.0, 16.0 + kMetal, 25.0, s.fin}, {11.0, 11.0 + kMetal, s.fin, s.depth - 2.0}, {0.0, 16.0 + kMetal, 25.0, 25.0 + kMetal}, {0.0, 16.0 + kMetal, s.fin, s.fin + kMetal},
                            {-12.0, 11.0 + kMetal, s.depth - 2.0 - kMetal, s.depth - 2.0}, {-12.0, -12.0 + kMetal, s.depth - 7.0, s.depth - 2.0}};
    body.insert(body.end(), more.begin(), more.end());
    frameEnd(m, sill, sillInset, body, {{4.0, 8.0, s.depth - 2.0 - kMetal, s.depth - 2.0}});
  };
  const std::optional<double> bar = upright ? barWeb(ask) : std::nullopt;  // 欄間付き: the leaves end under it
  switch (ask.way) {
    case SashWay::Sliding: {
      const std::vector<double> outs = tracksOf(ask, g, s.depth);
      const std::vector<SashSlide> slides = slidesOf(ask);
      std::vector<double> ts;
      for (const double out : outs) ts.push_back(trackAt(out));
      const auto thin = [&](double high, std::size_t k) { return Plate{0.0, high, ts[k] - kMetal / 2, ts[k] + kMetal / 2}; };
      if (upright) {
        // Each track a leaf is in, by the first one there (the others' rails are the same: SashSolids.cpp).
        std::map<int, const SashSlide*> in;
        for (const SashSlide& l : slides) in.emplace(l.track, &l);
        std::vector<Plate> rails, tracks;
        for (const auto& [k, l] : in) {
          const auto n = static_cast<std::size_t>(k);
          rails.push_back({ts[n] < s.fin ? 16.0 : 11.0, 31.0, ts[n] - 1.0, ts[n] + 1.0}), tracks.push_back(thin(23.0, n));
        }
        sillBody(rails);
        const End top = bar ? End{SashSide::Middle, *bar, -1} : high;
        std::vector<Plate> atHead = tracks;
        if (bar && !in.count(0)) atHead = {thin(23.0, 0)};
        frameEnd(m, high, s.insetHigh, atHead);
        if (bar) {  // the light over it in the outer track
          const End over{SashSide::Middle, *bar + kBarWeb, 1};
          mullion(m, *bar, tracks, {thin(18.0, 0)});
          rail(m, over, SashRole::Leaf, kSashLight, g, 7.0, 13.0, 31.0, 40.0, outs[0]);
          rail(m, high, SashRole::Leaf, kSashLight, g, 13.0, 12.0, 38.0, 47.0, outs[0]);
          panes(m, kSashLight, g, *bar + kBarWeb + 31.0, s.span - 38.0, outs[0]);
        }
        for (const auto& [k, l] : in) {
          const double out = outs[static_cast<std::size_t>(k)], track = ts[static_cast<std::size_t>(k)];
          rail(m, sill, SashRole::Leaf, l->leaf, g, 20.0, 30.0, 63.0, 72.0, out);
          const double half = l->slides ? 3.0 : 8.0;
          m.add(sill, SashRole::Other, l->leaf, SashMaterial::Resin, {{31.0, 47.0, track - half, track + half}});  // the roller (戸車) on the rail; under a fixed one the block it stands on
          rail(m, top, SashRole::Leaf, l->leaf, g, 13.0, 12.0, 38.0, 47.0, out);
          panes(m, l->leaf, g, foot + 63.0, top.origin - 38.0, out);
        }
      } else {
        const bool pocket = ask.set == SashSet::Pocket;
        for (const bool atLow : {true, false}) {
          const SashSlide& l = atLow ? slides.front() : slides.back();
          const auto k = static_cast<std::size_t>(l.track);
          std::vector<Plate> plates, slot;
          // (the jamb in two, the outer one with a lip to the leaf's outside face)
          if (pocket && atLow) slot.push_back({-100.0, 100.0, sashPocketOf(outs, g).first - 3.0, outs.back() + 2.0}), plates.push_back({0.0, 14.0, outs.back() + 2.0, outs.back() + 2.0 + kMetal});
          else plates.push_back(thin(18.0, k));
          if (ask.transom > 0 && (k != 0 || !slot.empty())) plates.push_back(thin(18.0, 0));  // the light's, on both jambs
          frameEnd(m, atLow ? low : high, atLow ? s.insetLow : s.insetHigh, plates, {}, 0, slot);
        }
        const double deep = leafDepth(g);
        constexpr double kFree = 27.0, kAtJamb = 24.0;  // a stile, to the glass
        for (std::size_t n = 0; n < slides.size(); ++n) {
          const SashSlide& l = slides[n];
          const double out = outs[static_cast<std::size_t>(l.track)];
          if (n > 0) rail(m, {SashSide::Middle, l.lo, 1}, SashRole::Leaf, l.leaf, g, 0.0, 0.0, kFree, kFree + 9.0, out);
          else if (pocket) rail(m, low, SashRole::Leaf, l.leaf, g, l.lo, 0.0, l.lo + kFree, l.lo + kFree + 9.0, out);
          else rail(m, low, SashRole::Leaf, l.leaf, g, l.lo, 13.0, l.lo + kAtJamb, l.lo + kAtJamb + 9.0, out);
          if (n + 1 < slides.size()) rail(m, {SashSide::Middle, l.hi, -1}, SashRole::Leaf, l.leaf, g, 0.0, 0.0, kFree, kFree + 9.0, out);
          else rail(m, high, SashRole::Leaf, l.leaf, g, s.span - l.hi, 13.0, s.span - l.hi + kAtJamb, s.span - l.hi + kAtJamb + 9.0, out);
        }
        for (std::size_t n = 0; n + 1 < slides.size(); ++n) {
          const SashSlide &l = slides[n], &r = slides[n + 1];
          if (l.track == r.track) {  // 両引き: end to end, two seals between them
            const double between = outs[static_cast<std::size_t>(l.track)] - deep / 2;
            for (const double way : {-1.0, 1.0}) m.add({SashSide::Middle, 0, 1}, SashRole::Gasket, r.leaf, SashMaterial::Rubber, {{l.hi, r.lo, between + way * 7.0 - 2.0, between + way * 7.0 + 2.0}});
            continue;
          }
          // The meeting stiles (召合せ), one over the other, hooked into each other (煙返し).
          const SashSlide &outer = l.track < r.track ? l : r, &inner = l.track < r.track ? r : l;
          const double gapIn = outs[static_cast<std::size_t>(inner.track)], gapOut = outs[static_cast<std::size_t>(outer.track)] - deep;
          const End centre{SashSide::Middle, (l.hi + r.lo) / 2, l.track < r.track ? 1.0 : -1.0};
          m.add(centre, SashRole::Leaf, outer.leaf, SashMaterial::Aluminium, {{4.0, 5.2, gapIn + 0.8, gapOut}, {-1.0, 5.2, gapIn + 0.8, gapIn + 2.0}});
          m.add(centre, SashRole::Leaf, inner.leaf, SashMaterial::Aluminium, {{-5.2, -4.0, gapIn, gapOut - 0.8}, {-5.2, 1.0, gapOut - 2.0, gapOut - 0.8}});
        }
        for (std::size_t n = 0; n < slides.size(); ++n) {
          const SashSlide& l = slides[n];
          panes(m, l.leaf, g, l.lo + (n > 0 || pocket ? kFree : kAtJamb), l.hi - (n + 1 < slides.size() ? kFree : kAtJamb), outs[static_cast<std::size_t>(l.track)]);
        }
        if (pocket) {  // the seals on both faces of the leaf where it goes through the jamb
          const auto [room, out] = sashPocketOf(outs, g);
          m.add(low, SashRole::Gasket, -1, SashMaterial::Rubber, {{20.0, 24.0, 12.0 + kResin, room}});
          m.add(low, SashRole::Gasket, -1, SashMaterial::Rubber, {{8.0, 12.0, out, out + 2.0}});
        }
      }
      break;
    }
    case SashWay::Hung: {
      const double t0 = trackAt(outer), t1 = trackAt(inner);
      if (upright) {
        sillBody({{16.0, 24.0, t1 - 1.0, t1 + 1.0}});
        frameEnd(m, high, s.insetHigh, {{0.0, 20.0, t0 - kMetal / 2, t0 + kMetal / 2}});
        rail(m, sill, SashRole::Leaf, 1, g, 19.0, 8.0, 48.0, 57.0, inner);
        rail(m, high, SashRole::Leaf, 0, g, 13.0, 9.0, 38.0, 47.0, outer);
        rail(m, {SashSide::Middle, middle + 18.0, -1}, SashRole::Leaf, 1, g, 0.0, 0.0, 27.0, 36.0, inner);
        rail(m, {SashSide::Middle, middle - 18.0, 1}, SashRole::Leaf, 0, g, 0.0, 0.0, 27.0, 36.0, outer);
        panes(m, 1, g, foot + 48.0, middle + 18.0 - 27.0, inner);
        panes(m, 0, g, middle - 18.0 + 27.0, s.span - 38.0, outer);
      } else {  // through the lower leaf
        for (const End& e : {low, high}) {
          frameEnd(m, e, s.insetLow, {{0.0, 18.0, t1 - kMetal / 2, t1 + kMetal / 2}});
          rail(m, e, SashRole::Leaf, 1, g, 7.0, 13.0, 31.0, 40.0, inner);
        }
        panes(m, 1, g, 31.0, s.span - 31.0, inner);
      }
      break;
    }
    case SashWay::Fixed: {
      const double out = outer;
      for (const End& e : {upright ? sill : low, high}) {
        const bool atSill = upright && e.side == SashSide::Low;
        const double edge = atSill ? 34.0 : 26.0;
        if (atSill) sillBody({});
        else frameEnd(m, e, e.side == SashSide::High ? s.insetHigh : s.insetLow, {});
        rail(m, e, SashRole::Frame, -1, g, atSill ? 16.0 : kMetal, 0.0, edge, edge + 9.0, out);
      }
      panes(m, -1, g, (upright ? foot + 34.0 : 26.0), s.span - 26.0, out);
      break;
    }
    case SashWay::Casement:
    case SashWay::Awning:
    case SashWay::GlassDoor:
    case SashWay::EntranceDoor: {
      const Hinged q = hingedOf(ask, g, s.depth);
      const double from = upright ? foot + q.sill : q.side, to = (bar ? *bar : s.span) - (upright ? q.head : q.side);
      std::vector<LeafEdges> leaves = hingedLeaves(ask, q);
      if (upright) leaves = {{0, from, to}};
      const auto wideOf = [&](const LeafEdges& l) { return upright ? q.wide : std::min(q.wide, std::max(24.0, (l.hi - l.lo - 40.0) / 2)); };
      const End top = bar ? End{SashSide::Middle, *bar, -1} : high;
      for (const End& e : {upright ? sill : low, top}) {
        const bool atSill = upright && e.side == SashSide::Low, atLow = e.side == SashSide::Low;
        const double a0 = atSill ? q.sill : upright ? q.head : q.side;
        std::vector<Plate> stops = q.stops(ask.inward ? a0 + 11.0 : 27.0);
        if (atSill && q.door && ask.toFloor)  // closed over, level with the floors on both sides; the stop stands up from it
          stops = {{16.0, 57.0, q.stop0, q.stop1}, {38.0, 40.0, 25.0, s.depth - 2.0}, {11.0, 40.0, s.depth - 2.0 - kMetal, s.depth - 2.0}};
        else if (atSill && q.door && !ask.inward) stops = {{16.0, 40.0, q.stop0, q.stop1}, {38.0, 40.0, 25.0, q.stop1}};
        if (upright && ask.set == SashSet::Folding) guide(m, e, q, atSill ? (q.door && ask.toFloor ? 38.0 : 11.0) : ask.inward ? kResin : 0.0, a0, stops);
        if (atSill) sillBody(stops);
        else if (bar && upright) mullion(m, *bar, stops, q.stops(ask.inward ? a0 + 11.0 : 27.0));
        else frameEnd(m, e, atLow ? s.insetLow : s.insetHigh, stops);
        const double seal = atSill && q.door && ask.toFloor ? 51.0 : atSill && q.door && !ask.inward ? 33.0 : ask.inward ? a0 + 6.0 : 22.0;
        m.add(e, SashRole::Gasket, -1, SashMaterial::Rubber, {{seal, seal + (atSill && q.door && (ask.toFloor || !ask.inward) ? 5.0 : 4.0), q.inside(), q.inside() + 3.0}});
        const LeafEdges& l = atLow ? leaves.front() : leaves.back();
        if (!q.solid) rail(m, e, SashRole::Leaf, l.leaf, g, a0, 0.0, a0 + wideOf(l), a0 + wideOf(l) + 9.0, q.out);
      }
      if (upright && bar) {
        const double out = q.light(g);
        for (const End& e : {End{SashSide::Middle, *bar + kBarWeb, 1}, high}) {
          m.add(e, SashRole::Gasket, -1, SashMaterial::Rubber, {{ask.inward ? q.head + 6.0 : 22.0, ask.inward ? q.head + 10.0 : 26.0, q.inside(), q.inside() + 3.0}});
          if (e.side == SashSide::High) frameEnd(m, e, s.insetHigh, q.stops(ask.inward ? q.head + 11.0 : 27.0));
          rail(m, e, SashRole::Leaf, kSashLight, g, q.head, 0.0, q.head + 24.0, q.head + 33.0, out);
        }
        panes(m, kSashLight, g, *bar + kBarWeb + q.head + 24.0, s.span - q.head - 24.0, out);
      }
      // Where two leaves meet: their stiles, the seals between them, and over the joint a cover (定規縁) on the one that opens
      // first, on the side it opens to. Of a 折れ戸 only where its two halves meet.
      const double middleOf = q.out - q.thick / 2;
      for (std::size_t k = 0; k + 1 < leaves.size(); ++k) {
        const LeafEdges &l = leaves[k], &r = leaves[k + 1];
        if (!q.solid) {
          rail(m, {SashSide::Middle, l.hi, -1}, SashRole::Leaf, l.leaf, g, 0.0, 0.0, wideOf(l), wideOf(l) + 9.0, q.out);
          rail(m, {SashSide::Middle, r.lo, 1}, SashRole::Leaf, r.leaf, g, 0.0, 0.0, wideOf(r), wideOf(r) + 9.0, q.out);
        }
        const End joint{SashSide::Middle, 0, 1};
        const bool activeLow = ask.active == SashSide::Low, free = ask.set == SashSet::Pair || (ask.active == SashSide::Middle && k + 1 == leaves.size() / 2);
        const int first = activeLow ? l.leaf : r.leaf;
        for (const double way : {-1.0, 1.0}) m.add(joint, SashRole::Gasket, first, SashMaterial::Rubber, {{l.hi, r.lo, middleOf + way * 7.0 - 2.0, middleOf + way * 7.0 + 2.0}});
        if (!free) continue;
        const double c0 = l.hi - (activeLow ? 6.0 : 7.0), c1 = r.lo + (activeLow ? 7.0 : 6.0);  // clear of the grips on both
        m.add(joint, SashRole::Other, first, SashMaterial::Aluminium, {ask.inward ? Plate{c0, c1, q.out - q.thick - 2.5, q.out - q.thick} : Plate{c0, c1, q.out, q.out + 2.5}});
      }
      for (std::size_t k = 0; k < leaves.size(); ++k) {
        const LeafEdges& l = leaves[k];
        if (!q.solid) {
          panes(m, l.leaf, g, l.lo + wideOf(l), l.hi - wideOf(l), q.out);
          continue;
        }
        // two steel skins on a hollow frame round the edge (小口の枠), foam between
        constexpr double kSkin = 1.0, kEdge = 34.0;
        const End body{SashSide::Middle, 0, 1};
        const double out = q.out, thick = q.thick;
        m.add(body, SashRole::Leaf, l.leaf, SashMaterial::Steel, {{l.lo, l.hi, out - kSkin, out}});
        m.add(body, SashRole::Leaf, l.leaf, SashMaterial::Steel, {{l.lo, l.hi, out - thick, out - thick + kSkin}});
        m.add(body, SashRole::Leaf, l.leaf, SashMaterial::Foam, {{l.lo + kEdge, l.hi - kEdge, out - thick + kSkin, out - kSkin}});
        const End at0 = k == 0 ? (upright ? sill : low) : End{SashSide::Middle, 0, 1}, at1 = k + 1 == leaves.size() ? top : End{SashSide::Middle, 0, 1};
        for (const auto& [e, a] : {std::pair{at0, (l.lo - at0.origin) * at0.sign}, std::pair{at1, at1.sign < 0 ? (l.hi - at1.origin) * at1.sign : l.hi - kEdge}}) {
          const Plate edge{a, a + kEdge, out - thick + kSkin, out - kSkin};
          m.add(e, SashRole::Leaf, l.leaf, SashMaterial::Resin, {edge}, {inside(edge, 2.6)});
        }
      }
      break;
    }
  }
  if (turned(ask) && !upright) turnOver(s);
  return s;
}

// ---- The makers' sections on this PC ----
json fileOf(const fs::path& path) {
  const auto read = wholeJson(path.u8string());
  if (!read) return {};
  json j = json::parse(*read, nullptr, false);
  return j.is_discarded() ? json{} : j;
}
const json& kept(const std::string& folder, const std::string& name) {
  static std::mutex lock;
  static std::map<std::string, json> all;
  const std::lock_guard<std::mutex> hold(lock);
  const std::string key = folder + "/" + name;
  const auto it = all.find(key);
  return it != all.end() ? it->second : all.emplace(key, fileOf(fs::u8path(folder) / fs::u8path(name))).first->second;
}
std::string textOf(const json& j, const char* key) { return j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string(); }

// The family's drawing that fits: its direction, 「マド」 or 「テラス」, the frame chosen, the height's limits; the plain one first.
std::string drawingFor(const json& index, const SashAsk& ask, bool upright) {
  if (!index.is_object() || !index.contains("families") || !index.at("families").contains(ask.family)) return {};
  const auto has = [](const std::string& s, const char* what) { return s.find(what) != std::string::npos; };
  int best = 0;
  std::string file;
  for (const json& d : index.at("families").at(ask.family)) {
    if (textOf(d, "axis") != (upright ? "H" : "W")) continue;
    const std::string note = textOf(d, "note"), spec = textOf(d, "spec");
    if (has(note, "90°")) continue;
    int score = 100;
    if (!ask.use.empty() && (has(spec, "マド") || has(spec, "テラス"))) score += has(spec, ask.use.c_str()) ? 40 : -60;
    if (has(note, "H≦2030")) score += ask.H + ask.sunk <= 2030.0 ? 10 : -30;
    if (has(note, "H＞2030")) score += ask.H + ask.sunk > 2030.0 ? 10 : -30;
    if (has(note, "一般枠")) score += has(ask.frame, "レール間カバー") ? 20 : -20;
    if (has(note, "中桟")) score -= 15;
    if (has(note, "網戸") || has(note, "土間納まり")) score -= 5;
    if (score > best) best = score, file = textOf(d, "file");
  }
  return best > 60 ? file : std::string();
}
std::optional<Loop> loopOf(const json& j) {
  Loop out;
  if (!j.is_array() || j.size() < 3) return std::nullopt;
  for (const json& p : j) {
    if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number()) return std::nullopt;
    out.push_back(gp_Pnt2d(p[0].get<double>(), p[1].get<double>()));
  }
  return out;
}

std::optional<SashSection> makers(const SashAsk& ask, bool upright) {
  if (ask.family.empty() || ask.set != SashSet::Usual || ask.inward || ask.transom > 0) return std::nullopt;
  const std::string folder = sashSectionsFolder();
  if (folder.empty()) return std::nullopt;
  const std::string file = drawingFor(kept(folder, "index.json"), ask, upright);
  if (file.empty()) return std::nullopt;
  const json& j = kept(folder, file);
  if (textOf(j, "schema") != "sbr-sash-section/1" || !j.contains("profiles") || !j.contains("glass")) return std::nullopt;
  SashSection s;
  s.upright = upright, s.maker = true;
  s.span = upright ? ask.H : ask.W;
  const double sunk = upright && ask.toFloor ? ask.sunk : 0;  // docs/lanes/codereview18.md: the drawing's low end is that much under the floor
  s.source = textOf(j, "drawing");
  const auto number = [&](const char* key, double other) { return j.contains(key) && j.at(key).is_number() ? j.at(key).get<double>() : other; };
  s.depth = number("depth", s.depth), s.fin = number("fin", s.fin);
  s.insetLow = number("inset_low", upright ? (ask.toFloor ? sunk : 40.0) : 35.0) - sunk, s.insetHigh = number("inset_high", upright ? 30.0 : 35.0);
  const auto sideOf = [](const std::string& w) { return w == "low" ? SashSide::Low : w == "high" ? SashSide::High : SashSide::Middle; };
  const auto along = [&](SashSide side, double a) { return side == SashSide::Low ? a - sunk : side == SashSide::High ? s.span - a : (s.span - sunk) / 2 + a; };
  for (const json& p : j.at("profiles")) {
    SashProfile made;
    const std::string role = textOf(p, "role");
    made.role = role == "frame" ? SashRole::Frame : role == "sash" ? SashRole::Leaf : role == "bead" ? SashRole::Bead : SashRole::Other;
    made.side = sideOf(textOf(p, "side"));
    if (p.contains("leaf") && p.at("leaf").is_number_integer()) made.leaf = p.at("leaf").get<int>();
    const auto outline = p.contains("outline") ? loopOf(p.at("outline")) : std::nullopt;
    if (!outline) return std::nullopt;
    const auto put = [&](Loop l) {
      for (gp_Pnt2d& q : l) q.SetX(along(made.side, q.X()));
      if (made.side == SashSide::High) std::reverse(l.begin(), l.end());
      return l;
    };
    // base520: what stands in the room clear of the frame (a door closer, a handle) is no part of the section: it is put on or not.
    if (made.role == SashRole::Other && std::all_of(outline->begin(), outline->end(), [](const gp_Pnt2d& q) { return q.Y() < 0.5; })) continue;
    made.outline = put(*outline);
    if (p.contains("holes"))
      for (const json& h : p.at("holes"))
        if (const auto hole = loopOf(h)) made.holes.push_back(put(*hole));
    s.profiles.push_back(std::move(made));
  }
  for (const json& g : j.at("glass")) {
    if (!g.contains("outside") || !g.contains("panes") || !g.contains("gaps") || !g.contains("from") || !g.contains("to")) return std::nullopt;
    const auto end = [&](const json& e) { return along(sideOf(textOf(e, "side")), e.value("a", 0.0)); };
    const double a0 = end(g.at("from")), a1 = end(g.at("to"));
    double d = g.at("outside").get<double>();
    const auto& ps = g.at("panes");
    const auto& gs = g.at("gaps");
    if (a1 - a0 < 20) continue;
    for (std::size_t k = 0; k < ps.size(); ++k) {
      const double t = ps[k].get<double>();
      s.profiles.push_back({SashRole::Glass, SashSide::Middle, g.value("leaf", -1), SashMaterial::Glass,
                            {gp_Pnt2d(a0, d - t), gp_Pnt2d(a1, d - t), gp_Pnt2d(a1, d), gp_Pnt2d(a0, d)}, {}});
      d -= t;
      if (k < gs.size()) {
        const double gap = gs[k].get<double>();
        for (const double at : {a0 + 2.0, a1 - 9.0})
          s.profiles.push_back({SashRole::Spacer, SashSide::Middle, g.value("leaf", -1), SashMaterial::Aluminium,
                                {gp_Pnt2d(at, d - gap), gp_Pnt2d(at + 7.0, d - gap), gp_Pnt2d(at + 7.0, d), gp_Pnt2d(at, d)}, {}});
        d -= gap;
      }
    }
  }
  return s;
}
}  // namespace

double SashProfile::wall() const {
  double area = std::abs(areaOf(outline)), round = roundOf(outline);
  for (const Loop& h : holes) area -= std::abs(areaOf(h)), round += roundOf(h);
  return round > 0 ? 2 * area / round : 0;
}

std::string sashSectionsFolder() {
  if (const char* env = std::getenv("SBR_SASH_SECTIONS_DIR"); env && *env) return std::string(env) == "none" ? std::string() : std::string(env);
#ifdef _WIN32
  // As the catalog's folder: the path as the system has it, kept in UTF-8.
  if (const wchar_t* local = _wgetenv(L"LOCALAPPDATA"); local && *local) {
    std::error_code e;
    const fs::path folder = fs::path(local) / "SketchBRep" / "sash-sections";
    if (fs::exists(folder / "index.json", e)) return folder.u8string();
  }
#endif
  return {};
}

SashSection sashSection(const SashAsk& ask, bool upright, bool withMakers) {
  if (withMakers)
    if (auto made = makers(ask, upright)) return std::move(*made);
  return standard(ask, upright);
}

std::vector<SashProfile> sashTrim(const SashSection& s, bool toFloor, double into, double thick) {
  std::vector<SashProfile> out;
  const auto board = [&](SashSide side, double a0, double a1) {
    out.push_back({SashRole::Trim, side, -1, SashMaterial::Timber, {gp_Pnt2d(a0, -into), gp_Pnt2d(a1, -into), gp_Pnt2d(a1, 0), gp_Pnt2d(a0, 0)}, {}});
  };
  if (!(s.upright && toFloor)) board(SashSide::Low, s.insetLow - thick, s.insetLow);
  board(SashSide::High, s.span - s.insetHigh, s.span - s.insetHigh + thick);
  return out;
}

SashWay sashWayOf(const std::string& type, const std::string& pivot, const std::string& way, bool door, bool glazed) {
  const auto says = [&](const char* w) { return way.find(w) != std::string::npos; };
  if (type == "folding") return door ? SashWay::GlassDoor : SashWay::Casement;  // lane sashshape2
  if (door && type.rfind("swing", 0) == 0) return glazed ? SashWay::GlassDoor : SashWay::EntranceDoor;
  if (says("上げ下げ") || type == "hung") return SashWay::Hung;
  if (says("FIX") || type == "fixed" || type == "fix") return SashWay::Fixed;
  if (says("横すべり")) return SashWay::Awning;
  if (says("縦すべり")) return SashWay::Casement;
  if (type == "projected") return pivot == "horizontal" ? SashWay::Awning : SashWay::Casement;
  if (type.rfind("sliding", 0) == 0) return SashWay::Sliding;
  if (type.rfind("swing", 0) == 0) return SashWay::Casement;
  return SashWay::Fixed;
}

// ---- Lane sashshape2: what the 3D and the drawings ask of the leaves ----
SashSection sashLightSection(const SashAsk& ask) {
  SashSection s;
  s.upright = false, s.span = ask.W;
  if (!(ask.transom > 0)) return s;
  s = standard(ask, false);
  s.profiles.erase(std::remove_if(s.profiles.begin(), s.profiles.end(), [](const SashProfile& p) { return p.leaf >= 0; }), s.profiles.end());
  const Glazing g = glazingOf(ask);
  Make m{s};
  const bool slides = ask.way == SashWay::Sliding;
  const Hinged q = hingedOf(ask, g, s.depth);
  const double out = slides ? tracksOf(ask, g, s.depth).front() : q.light(g), a0 = slides ? 7.0 : q.side, edge = a0 + 24.0;
  for (const End& e : {End{SashSide::Low, 0, 1}, End{SashSide::High, s.span, -1}}) rail(m, e, SashRole::Leaf, kSashLight, g, a0, slides ? 13.0 : 0.0, edge, edge + 9.0, out);
  panes(m, kSashLight, g, edge, s.span - edge, out);
  return s;
}
std::optional<SashBar> sashBar(const SashAsk& ask) {
  const auto web = barWeb(ask);
  if (!web) return std::nullopt;
  return SashBar{*web - kBarInset, *web + kBarWeb + kBarInset};
}
std::vector<SashLeafPlace> sashLeaves(const SashAsk& ask, bool hingeLow) {
  std::vector<SashLeafPlace> out;
  if (ask.way == SashWay::Fixed || ask.way == SashWay::Sliding || ask.way == SashWay::Hung) return out;
  const Hinged q = hingedOf(ask, glazingOf(ask), sashDepth(ask));
  const auto edges = hingedLeaves(ask, q);
  const int n = static_cast<int>(edges.size());
  const bool even = !(ask.meet > 0) || std::abs(ask.meet - ask.W / 2) < 1.0;
  const double inset = q.door && ask.set != SashSet::Folding ? sashGripInset(ask.way) - 16.0 : q.door ? 22.0 : 18.0;
  for (const LeafEdges& e : edges) {
    SashLeafPlace l{e.leaf, e.lo, e.hi, SashSide::Low, ask.inward, -1};
    bool low = hingeLow, grip = true;
    if (ask.set == SashSet::Pair) low = e.leaf == 0, grip = (q.door && even) || low == (ask.active == SashSide::Low);
    if (ask.set == SashSet::Folding) {
      low = ask.active == SashSide::Middle ? e.leaf < n / 2 : ask.active == SashSide::Low;
      const int from = low ? e.leaf : n - 1 - e.leaf, last = ask.active == SashSide::Middle ? n / 2 - 1 : n - 1;
      grip = from == last;
      if (from % 2 == 1) l.pinsAtRoom = !l.pinsAtRoom;  // they fold against each other
    }
    l.hinge = low ? SashSide::Low : SashSide::High;
    if (grip) l.grip = low ? e.hi - inset : e.lo + inset;
    out.push_back(l);
  }
  return out;
}
std::vector<double> sashMeets(const SashAsk& ask) {
  std::vector<double> out;
  if (ask.way == SashWay::Sliding) {
    const auto slides = sashSlides(ask);
    for (std::size_t k = 1; k < slides.size(); ++k) out.push_back((slides[k - 1].hi + slides[k].lo) / 2);
    return out;
  }
  const auto leaves = sashLeaves(ask);
  for (std::size_t k = 1; k < leaves.size(); ++k) out.push_back((leaves[k - 1].hi + leaves[k].lo) / 2);
  return out;
}
int sashFolds(double width, bool both) {
  const int by = both ? 4 : 2;
  int n = by;
  while (width / n > 1000.0 && n < 12) n += by;
  return n;
}
std::vector<SashSlide> sashSlides(const SashAsk& ask) {
  std::vector<SashSlide> out = slidesOf(ask);
  if (!turned(ask)) return out;
  for (SashSlide& l : out) std::tie(l.lo, l.hi) = std::pair{ask.W - l.hi, ask.W - l.lo};
  std::reverse(out.begin(), out.end());
  return out;
}
double sashDepth(const SashAsk& ask) { return depthOf(ask, glazingOf(ask)); }
double sashFin(const SashAsk& ask) { return sashDepth(ask) - kOutside; }
std::pair<double, double> sashPocket(const SashAsk& ask) {
  const Glazing g = glazingOf(ask);
  return sashPocketOf(tracksOf(ask, g, depthOf(ask, g)), g);
}
bool sashFits(const SashAsk& ask) { return sashWhyNot(ask).empty(); }
std::string sashWhyNot(const SashAsk& ask) {
  for (const SashLeafPlace& l : sashLeaves(ask))
    if (l.hi - l.lo < (ask.set == SashSet::Usual ? 100.0 : 120.0)) return "開口の幅が狭く、扉 1 枚の幅が取れない";
  const double least = ask.set == SashSet::Halves ? 500.0 : ask.set == SashSet::Parting ? 1000.0 : ask.set == SashSet::Triple ? 750.0 : ask.set == SashSet::Pocket ? 300.0 : 0.0;
  if (ask.W < least) return "開口の幅が狭く、障子 1 枚の幅が取れない";
  if (ask.raked()) {
    if (ask.way != SashWay::Fixed || ask.transom > 0) return "上の辺が傾いた開口で、開く建具の納まりは製品で決まる";
    if (ask.toFloor) return "上の辺が傾いた開口で、床まである物の納まりは製品で決まる";
    const double low = ask.H - std::max(ask.rakeLow, ask.rakeHigh);
    if (ask.W < 300.0 || low < 300.0) return "上の辺が傾いた開口で、低い側の辺が短く、標準の枠の隅が納まらない";
  }
  if (ask.depth > 0) {
    // What the frame's own walls leave for the leaves.
    const Glazing g = glazingOf(ask);
    const double depth = depthOf(ask, g);
    const bool slides = ask.way == SashWay::Sliding || ask.way == SashWay::Hung;
    const Hinged q = hingedOf(ask, g, depth);
    if (slides ? sashPocketOf(tracksOf(ask, g, depth), g).first < 14.0
               : depth - kOutside < 30.0 || (ask.way != SashWay::Fixed && (ask.inward ? q.stop1 > depth - 9.0 : q.stop0 < 26.0)))
      return slides ? "入れた枠の見込みが浅く、障子の溝が並ばない" : "入れた枠の見込みが浅く、標準の半外付の枠にならない";
  }
  if (ask.set == SashSet::Usual && !(ask.transom > 0)) return {};
  const auto bar = sashBar(ask);
  if ((bar ? bar->low : ask.H) < (bar ? 500.0 : 250.0)) return "開口の高さが低く、障子か扉の高さが取れない";
  if (bar && ask.H - bar->high < 90.0) return "欄間の高さが低く、ガラスが入らない";
  return {};
}
bool sashSetOf(SashAsk& ask, const std::string& fitting, double side, double head, bool fromOutside) {
  const json f = json::parse(fitting, nullptr, false);
  if (!f.is_object()) return true;
  const auto word = [&](const char* key, const char* other) { return f.contains(key) && f.at(key).is_string() ? f.at(key).get<std::string>() : std::string(other); };
  const auto number = [&](const char* key, double other) { return f.contains(key) && f.at(key).is_number() ? f.at(key).get<double>() : other; };
  const std::string type = word("type", "");
  const double w = ask.W - 2 * side, h = ask.H - head;
  // The fitting's own +u (OpeningSymbols.cpp) is the room's left when the opening is cut from outside, its right when from the room.
  const auto low = [&](bool plus) { return plus == fromOutside; };
  const bool out = word("swing", "in") == "out", right = word("hinge", "left") == "right";
  const bool hung = type.rfind("swing", 0) == 0 || type == "folding";
  const bool hingeLow = low(hung ? right == out : right);
  if (hung) ask.inward = out != fromOutside;
  if (type == "swing_double") ask.set = SashSet::Pair;
  if (type == "swing_unequal") {
    const double child = side + std::min(number("child", 300.0), w / 2 - 1.0);
    ask.set = SashSet::Pair, ask.active = hingeLow ? SashSide::Low : SashSide::High, ask.meet = hingeLow ? ask.W - child : child;
  }
  if (type == "folding") {
    const std::string fold = word("fold", "left");
    ask.set = SashSet::Folding, ask.folds = sashFolds(w, fold == "both");
    ask.active = fold == "both" ? SashSide::Middle : low(fold == "right") ? SashSide::Low : SashSide::High;
  }
  if (type == "sliding_single" || type == "sliding_triple" || type == "sliding_pocket") {
    ask.set = type == "sliding_single" ? SashSet::Halves : type == "sliding_triple" ? SashSet::Triple : SashSet::Pocket;
    ask.active = type == "sliding_triple" && word("slide", "left") == "both" ? SashSide::Middle : low(word("slide", "left") != "right") ? SashSide::Low : SashSide::High;
  }
  if (type == "sliding_bi") ask.set = SashSet::Parting;
  ask.depth = ask.family.empty() ? std::max(0.0, number("frame_depth", 0.0)) : 0.0;
  if (const double transom = number("transom", 0.0); transom > 0 && transom < h - 600.0) ask.transom = transom + head;
  return hingeLow;
}

bool sashGlassOf(const std::string& words, std::vector<double>& panes, std::vector<double>& gaps) {
  std::vector<double> all;
  bool plus = false;
  for (std::size_t i = 0; i < words.size();) {
    if (words[i] < '0' || words[i] > '9') {
      if (!all.empty() && words[i] != '+' && static_cast<unsigned char>(words[i]) < 0x80) break;  // past the first run of figures
      if (words[i] == '+') plus = true;
      ++i;
      continue;
    }
    std::size_t end = i;
    while (end < words.size() && ((words[end] >= '0' && words[end] <= '9') || words[end] == '.')) ++end;
    all.push_back(std::atof(words.substr(i, end - i).c_str()));
    i = end;
  }
  if (!plus || all.size() < 3 || all.size() % 2 == 0) return false;
  if (std::any_of(all.begin(), all.end(), [](double v) { return v <= 0 || v > 40; })) return false;
  panes.clear(), gaps.clear();
  for (std::size_t i = 0; i < all.size(); ++i) (i % 2 ? gaps : panes).push_back(all[i]);
  return true;
}
}  // namespace sbr::doc
