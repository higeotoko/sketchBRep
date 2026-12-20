// Lane layout1 (docs/lanes/layout1.md): a storey's walls from its rooms' outlines (see LayoutStorey.h).
#include "sbr/LayoutStorey.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

namespace sbr::layout {
namespace {
constexpr double kEps = 0.05;  // mm: points closer than this are one

bool same(double a, double b) { return std::abs(a - b) < kEps; }
bool same(const P2& a, const P2& b) { return same(a[0], b[0]) && same(a[1], b[1]); }
long long key(double v) { return std::llround(v * 10.0); }
std::pair<long long, long long> key(const P2& p) { return {key(p[0]), key(p[1])}; }

bool insidePolygon(const P2& p, const std::vector<P2>& poly) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const P2& a = poly[i];
    const P2& b = poly[j];
    if ((a[1] > p[1]) != (b[1] > p[1]) && p[0] < (b[0] - a[0]) * (p[1] - a[1]) / (b[1] - a[1]) + a[0]) in = !in;
  }
  return in;
}

double signedArea(const std::vector<P2>& poly) {
  double s = 0.0;
  for (std::size_t i = 0; i < poly.size(); ++i) {
    const P2& a = poly[i];
    const P2& b = poly[(i + 1) % poly.size()];
    s += a[0] * b[1] - b[0] * a[1];
  }
  return s / 2.0;
}

std::vector<double> sortedUnique(std::vector<double> v) {
  std::sort(v.begin(), v.end());
  std::vector<double> out;
  for (const double x : v)
    if (out.empty() || !same(out.back(), x)) out.push_back(x);
  return out;
}

double cross(const P2& o, const P2& a, const P2& b) { return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]); }

// Corners only: the points of a run where it turns (and those asked to be kept: a wall split there).
std::vector<P2> corners(const std::vector<P2>& pts, bool cyclic, const std::vector<P2>& keep = {}) {
  if (pts.size() < 3) return pts;
  std::vector<P2> out;
  const std::size_t n = pts.size();
  for (std::size_t i = 0; i < n; ++i) {
    if (!cyclic && (i == 0 || i + 1 == n)) {
      out.push_back(pts[i]);
      continue;
    }
    const P2& prev = pts[(i + n - 1) % n];
    const P2& next = pts[(i + 1) % n];
    const bool kept = std::any_of(keep.begin(), keep.end(), [&](const P2& k) { return same(k, pts[i]); });
    if (kept || std::abs(cross(prev, pts[i], next)) > 1e-6) out.push_back(pts[i]);
  }
  return out;
}

// The split points that lie inside a segment of the run, put in as points of it.
std::vector<P2> withSplits(const std::vector<P2>& pts, bool cyclic, const std::vector<P2>& splits) {
  if (splits.empty() || pts.size() < 2) return pts;
  std::vector<P2> out;
  const std::size_t n = pts.size(), segments = cyclic ? n : n - 1;
  for (std::size_t i = 0; i < n; ++i) {
    out.push_back(pts[i]);
    if (i >= segments) break;
    const P2& a = pts[i];
    const P2& b = pts[(i + 1) % n];
    const double len = std::hypot(b[0] - a[0], b[1] - a[1]);
    std::vector<std::pair<double, P2>> on;
    for (const P2& s : splits) {
      const double t = ((s[0] - a[0]) * (b[0] - a[0]) + (s[1] - a[1]) * (b[1] - a[1])) / (len * len);
      const P2 q{a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])};
      if (t * len > kEps && (1 - t) * len > kEps && same(q, s)) on.push_back({t, s});
    }
    std::sort(on.begin(), on.end(), [](const auto& p, const auto& q) { return p.first < q.first; });
    for (const auto& [t, s] : on) out.push_back(s);
  }
  return out;
}

double runLength(const std::vector<P2>& pts) {
  double s = 0.0;
  for (std::size_t i = 0; i + 1 < pts.size(); ++i) s += std::hypot(pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1]);
  return s;
}

std::string mm(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.0f", v);
  return buf;
}
}  // namespace

double Run::length() const { return std::hypot(b[0] - a[0], b[1] - a[1]); }

StoreyLayout::StoreyLayout(std::vector<Region> regions) : regions_(std::move(regions)) {
  if (regions_.empty()) {
    error_ = "室がありません（rooms に 1 つ以上）";
    return;
  }
  std::vector<double> xs, ys;
  for (Region& r : regions_) {
    if (r.outline.size() > 1 && same(r.outline.front(), r.outline.back())) r.outline.pop_back();
    r.outline = corners(r.outline, true);
    if (r.outline.size() < 4) {
      error_ = "室「" + r.name + "」の形が閉じていません（4 点以上の直角の外形、または矩形）";
      return;
    }
    for (std::size_t i = 0; i < r.outline.size(); ++i) {
      const P2& a = r.outline[i];
      const P2& b = r.outline[(i + 1) % r.outline.size()];
      if (!same(a[0], b[0]) && !same(a[1], b[1])) {
        error_ = "室「" + r.name + "」の辺が斜めです（今は X・Y に沿った直角の形だけ。斜めの壁は create_wall で）";
        return;
      }
      xs.push_back(a[0]);
      ys.push_back(a[1]);
    }
    if (std::abs(signedArea(r.outline)) < 1.0) {
      error_ = "室「" + r.name + "」の面積が 0 です";
      return;
    }
  }
  xs_ = sortedUnique(xs);
  ys_ = sortedUnique(ys);
  const std::size_t nx = xs_.size() - 1, ny = ys_.size() - 1;
  cells_.assign(nx * ny, -1);
  for (std::size_t i = 0; i < nx; ++i)
    for (std::size_t j = 0; j < ny; ++j) {
      const P2 c{(xs_[i] + xs_[i + 1]) / 2, (ys_[j] + ys_[j + 1]) / 2};
      for (std::size_t r = 0; r < regions_.size(); ++r) {
        if (!insidePolygon(c, regions_[r].outline)) continue;
        int& cell = cells_[i * ny + j];
        if (cell >= 0) {
          error_ = "室「" + regions_[static_cast<std::size_t>(cell)].name + "」と「" + regions_[r].name + "」が重なっています（x " +
                   mm(xs_[i]) + "〜" + mm(xs_[i + 1]) + "、y " + mm(ys_[j]) + "〜" + mm(ys_[j + 1]) + "）";
          return;
        }
        cell = static_cast<int>(r);
      }
    }
  // The stretches between cells of different owners.
  for (std::size_t i = 0; i <= nx; ++i)
    for (std::size_t j = 0; j < ny; ++j) {
      const int w = i > 0 ? owner(i - 1, j) : -1, e = i < nx ? owner(i, j) : -1;
      if (w != e) units_.push_back({{xs_[i], ys_[j]}, {xs_[i], ys_[j + 1]}, w, e});
    }
  for (std::size_t j = 0; j <= ny; ++j)
    for (std::size_t i = 0; i < nx; ++i) {
      const int s = j > 0 ? owner(i, j - 1) : -1, n = j < ny ? owner(i, j) : -1;
      if (s != n) units_.push_back({{xs_[i], ys_[j]}, {xs_[i + 1], ys_[j]}, s, n});
    }
}

int StoreyLayout::owner(std::size_t i, std::size_t j) const { return cells_[i * (ys_.size() - 1) + j]; }

std::vector<PlannedWall> StoreyLayout::walls(const std::function<bool(const P2&, const P2&)>& skip, const std::vector<P2>& splits) const {
  std::vector<PlannedWall> out;
  if (!error_.empty()) return out;
  // Outer walls: each stretch turned so the room is on its right (outside on the left), joined end to start.
  struct Edge {
    P2 a, b;
    bool used = false;
  };
  std::vector<Edge> edges;
  for (const Unit& u : units_) {
    if (u.left >= 0 && u.right >= 0) continue;
    if (skip && skip(u.a, u.b)) continue;
    const bool vertical = same(u.a[0], u.b[0]);
    // vertical: room east (left nobody) goes north; room west goes south. horizontal: room north goes west; south east.
    const bool forward = vertical ? u.left < 0 : u.right < 0;
    edges.push_back(forward ? Edge{u.a, u.b} : Edge{u.b, u.a});
  }
  std::map<std::pair<long long, long long>, std::vector<std::size_t>> from;
  std::map<std::pair<long long, long long>, int> into;
  for (std::size_t k = 0; k < edges.size(); ++k) {
    from[key(edges[k].a)].push_back(k);
    ++into[key(edges[k].b)];
  }
  const auto next = [&](const Edge& e) -> std::optional<std::size_t> {
    std::optional<std::size_t> best;
    double bestTurn = 1e300;
    const auto it = from.find(key(e.b));
    if (it == from.end()) return best;
    for (const std::size_t k : it->second) {
      if (edges[k].used) continue;
      const double turn = cross(e.a, e.b, edges[k].b);  // < 0: a right turn (kept first, the tight way round)
      if (turn < bestTurn) best = k, bestTurn = turn;
    }
    return best;
  };
  const auto follow = [&](std::size_t start) {
    std::vector<P2> pts{edges[start].a, edges[start].b};
    edges[start].used = true;
    std::size_t at = start;
    while (const auto k = next(edges[at])) {
      edges[*k].used = true;
      at = *k;
      if (same(edges[at].b, pts.front())) {
        return std::make_pair(pts, true);
      }
      pts.push_back(edges[at].b);
    }
    return std::make_pair(pts, false);
  };
  // Open runs (a stretch left out breaks a ring) from their free starts, then the rings, lowest-left first.
  std::vector<std::size_t> order(edges.size());
  for (std::size_t k = 0; k < order.size(); ++k) order[k] = k;
  std::sort(order.begin(), order.end(), [&](std::size_t p, std::size_t q) {
    return std::make_pair(edges[p].a[1], edges[p].a[0]) < std::make_pair(edges[q].a[1], edges[q].a[0]);
  });
  std::vector<PlannedWall> outer;
  for (const std::size_t k : order)
    if (!edges[k].used && into[key(edges[k].a)] == 0) {
      auto [pts, ring] = follow(k);
      PlannedWall w{corners(withSplits(pts, false, splits), false, splits), true, 0.0};
      w.length = runLength(w.points);
      outer.push_back(std::move(w));
    }
  for (const std::size_t k : order) {
    if (edges[k].used) continue;
    auto [pts, ring] = follow(k);
    if (!ring) {
      PlannedWall w{corners(withSplits(pts, false, splits), false, splits), true, 0.0};
      w.length = runLength(w.points);
      outer.push_back(std::move(w));
      continue;
    }
    std::vector<P2> loop = corners(withSplits(pts, true, splits), true, splits);
    const auto low = std::min_element(loop.begin(), loop.end(), [](const P2& p, const P2& q) {
      return std::make_pair(p[1], p[0]) < std::make_pair(q[1], q[0]);
    });
    std::rotate(loop.begin(), low, loop.end());
    if (signedArea(loop) < 0) {  // clockwise: an outline's outside ring
      loop.push_back(loop.front());
      PlannedWall w{loop, true, 0.0};
      w.length = runLength(loop);
      outer.push_back(std::move(w));
    } else {  // a ring round a hole (a courtyard): two open runs, so the wall tool does not turn it to face the hole's inside
      const std::size_t half = loop.size() / 2;
      std::vector<P2> first(loop.begin(), loop.begin() + static_cast<std::ptrdiff_t>(half) + 1);
      std::vector<P2> second(loop.begin() + static_cast<std::ptrdiff_t>(half), loop.end());
      second.push_back(loop.front());
      for (auto* part : {&first, &second}) {
        PlannedWall w{*part, true, 0.0};
        w.length = runLength(*part);
        outer.push_back(std::move(w));
      }
    }
  }
  out = std::move(outer);
  // Inner walls: the stretches between two rooms, one wall for each straight line of them.
  std::map<std::pair<int, long long>, std::vector<const Unit*>> lines;  // (0 vertical / 1 horizontal, x or y)
  for (const Unit& u : units_) {
    if (u.left < 0 || u.right < 0) continue;
    if (skip && skip(u.a, u.b)) continue;
    const bool vertical = same(u.a[0], u.b[0]);
    lines[{vertical ? 0 : 1, key(vertical ? u.a[0] : u.a[1])}].push_back(&u);
  }
  std::vector<PlannedWall> inner;
  for (auto& [line, list] : lines) {
    const int axis = line.first == 0 ? 1 : 0;  // along y for a vertical line
    std::sort(list.begin(), list.end(), [axis](const Unit* p, const Unit* q) { return p->a[axis] < q->a[axis]; });
    std::vector<P2> run;
    const auto flush = [&] {
      if (run.size() == 2) {
        const std::vector<P2> pieces = withSplits(run, false, splits);
        for (std::size_t k = 0; k + 1 < pieces.size(); ++k) {
          const std::vector<P2> piece{pieces[k], pieces[k + 1]};
          inner.push_back({piece, false, runLength(piece)});
        }
      }
      run.clear();
    };
    for (const Unit* u : list) {
      const bool split = std::any_of(splits.begin(), splits.end(), [&](const P2& k) { return same(k, u->a); });
      if (!run.empty() && same(run.back(), u->a) && !split) {
        run.back() = u->b;
      } else {
        flush();
        run = {u->a, u->b};
      }
    }
    flush();
  }
  std::stable_sort(inner.begin(), inner.end(), [](const PlannedWall& p, const PlannedWall& q) { return p.length > q.length + kEps; });
  for (auto& w : inner) out.push_back(std::move(w));
  return out;
}

std::vector<Run> StoreyLayout::runs(int r, const std::string& side, int other) const {
  std::vector<Run> out;
  if (!error_.empty()) return out;
  std::vector<Run> pieces;
  for (const Unit& u : units_) {
    const bool vertical = same(u.a[0], u.b[0]);
    std::string s;
    int o = -3;
    if (u.right == r) s = vertical ? "west" : "south", o = u.left;
    else if (u.left == r) s = vertical ? "east" : "north", o = u.right;
    else continue;
    if (!side.empty() && s != side) continue;
    if (other != -2 && o != other) continue;
    pieces.push_back({u.a, u.b, o, s});
  }
  std::sort(pieces.begin(), pieces.end(), [](const Run& p, const Run& q) {
    return std::make_tuple(p.side, p.other, p.a[0], p.a[1]) < std::make_tuple(q.side, q.other, q.a[0], q.a[1]);
  });
  for (const Run& p : pieces) {
    if (!out.empty() && out.back().side == p.side && out.back().other == p.other && same(out.back().b, p.a)) {
      out.back().b = p.b;
      continue;
    }
    out.push_back(p);
  }
  return out;
}

double StoreyLayout::area(int r) const {
  return r >= 0 && static_cast<std::size_t>(r) < regions_.size() ? std::abs(signedArea(regions_[static_cast<std::size_t>(r)].outline)) : 0.0;
}

P2 StoreyLayout::inside(int r) const {
  const auto& poly = regions_[static_cast<std::size_t>(r)].outline;
  double cx = 0, cy = 0, a2 = 0;
  for (std::size_t i = 0; i < poly.size(); ++i) {
    const P2& p = poly[i];
    const P2& q = poly[(i + 1) % poly.size()];
    const double c = p[0] * q[1] - q[0] * p[1];
    a2 += c, cx += (p[0] + q[0]) * c, cy += (p[1] + q[1]) * c;
  }
  if (std::abs(a2) > 1e-9) {
    const P2 centroid{cx / (3 * a2), cy / (3 * a2)};
    // In the room and not on a line between cells (where a wall of the room may stand).
    bool onLine = false;
    for (const double x : xs_) onLine = onLine || std::abs(x - centroid[0]) < 50;
    for (const double y : ys_) onLine = onLine || std::abs(y - centroid[1]) < 50;
    if (!onLine && insidePolygon(centroid, poly)) return centroid;
  }
  P2 best{poly.front()[0], poly.front()[1]};
  double bestArea = -1;
  const std::size_t nx = xs_.size() - 1, ny = ys_.size() - 1;
  for (std::size_t i = 0; i < nx; ++i)
    for (std::size_t j = 0; j < ny; ++j)
      if (owner(i, j) == r) {
        const double a = (xs_[i + 1] - xs_[i]) * (ys_[j + 1] - ys_[j]);
        if (a > bestArea + kEps) bestArea = a, best = {(xs_[i] + xs_[i + 1]) / 2, (ys_[j] + ys_[j + 1]) / 2};
      }
  return best;
}

}  // namespace sbr::layout
