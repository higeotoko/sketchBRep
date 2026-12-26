// Lane sameid1 (docs/lanes/sameid1.md): which part of a frame made again is which part it had. A part's frame_key counts grid
// lines from one end, so a line added between them gave every part after it the next one's key: named by the key alone, a saved
// selection and what followed a column went on to the column beside it without a word. Here a part is found by where it stands,
// seen from the grid lines: the same line (the grid's own ids, or for a grid drawn anew the same place, or between two lines
// that stayed the only ones that moved), the same kind and stage. What is not found is a new part.
#pragma once

#include <gp_Pnt.hxx>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace sbr::construction {
// One family of grid lines before and after: their places (in one plan system, increasing) and, for each before, the one after.
struct AxisMoves {
  std::vector<double> was, now;
  std::vector<int> to;  // index in `now`, or -1: taken away
  bool moved = false;   // some line went elsewhere
  double at(double v) const {  // where a place seen from the lines is now
    if (!moved) return v;
    int low = -1, high = -1;
    for (std::size_t i = 0; i < was.size(); ++i) {
      if (to[i] < 0) continue;
      if (was[i] <= v + 1e-6) low = static_cast<int>(i);
      else if (high < 0) high = static_cast<int>(i);
    }
    const auto shift = [&](int i) { return now[static_cast<std::size_t>(to[static_cast<std::size_t>(i)])] - was[static_cast<std::size_t>(i)]; };
    if (low < 0 && high < 0) return v;
    if (low < 0) return v + shift(high);
    if (high < 0) return v + shift(low);
    const double a = was[static_cast<std::size_t>(low)], b = was[static_cast<std::size_t>(high)];
    return v + shift(low) + (shift(high) - shift(low)) * (v - a) / (b - a);
  }
  bool sameLines() const {  // every line is the one of its own number
    if (was.size() != now.size()) return false;
    for (std::size_t i = 0; i < to.size(); ++i)
      if (to[i] != static_cast<int>(i)) return false;
    return true;
  }
};
// The lines of a grid drawn anew: at the same place the same line; between two of those, as many before as after, the same ones
// in their order, moved; any others are new or gone.
inline AxisMoves axisMoves(std::vector<double> was, std::vector<double> now) {
  AxisMoves m;
  m.was = std::move(was), m.now = std::move(now);
  m.to.assign(m.was.size(), -1);
  std::vector<std::pair<int, int>> fixed{{-1, -1}};
  for (std::size_t i = 0, j = 0; i < m.was.size() && j < m.now.size();) {
    if (std::abs(m.was[i] - m.now[j]) <= 1.0) fixed.push_back({static_cast<int>(i++), static_cast<int>(j++)});
    else if (m.was[i] < m.now[j]) ++i;
    else ++j;
  }
  fixed.push_back({static_cast<int>(m.was.size()), static_cast<int>(m.now.size())});
  for (std::size_t k = 0; k + 1 < fixed.size(); ++k) {
    const auto [i0, j0] = fixed[k];
    const auto [i1, j1] = fixed[k + 1];
    if (i0 >= 0) m.to[static_cast<std::size_t>(i0)] = j0;
    if (i1 - i0 != j1 - j0) continue;
    for (int n = 1; n < i1 - i0; ++n) m.to[static_cast<std::size_t>(i0 + n)] = j0 + n, m.moved = true;
  }
  return m;
}

struct PartPlace {
  std::string role, stage, key;
  gp_Pnt a, b;  // its ends, in the plan system of the lines (one point: a == b)
};
// For each of `now` the index in `was` of the part it is, or -1. No part of `was` is given twice.
inline std::vector<int> sameParts(const std::vector<PartPlace>& was, const std::vector<PartPlace>& now, const AxisMoves& x, const AxisMoves& y) {
  std::vector<int> found(now.size(), -1);
  std::vector<bool> taken(was.size(), false);
  const auto inOrder = [](gp_Pnt& a, gp_Pnt& b) {
    const double d[3] = {b.X() - a.X(), b.Y() - a.Y(), b.Z() - a.Z()};
    for (const double v : d) {
      if (std::abs(v) <= 0.5) continue;
      if (v < 0) std::swap(a, b);
      return;
    }
  };
  struct Ends { gp_Pnt a, b; };
  std::vector<Ends> stood, shifted, stands;
  std::vector<bool> shift;
  for (const auto& p : was) {
    Ends e{p.a, p.b};
    inOrder(e.a, e.b);
    stood.push_back(e);
    Ends s{gp_Pnt(x.at(e.a.X()), y.at(e.a.Y()), e.a.Z()), gp_Pnt(x.at(e.b.X()), y.at(e.b.Y()), e.b.Z())};
    shift.push_back(s.a.Distance(e.a) > 1.0 || s.b.Distance(e.b) > 1.0);
    shifted.push_back(s);
  }
  for (const auto& p : now) {
    Ends e{p.a, p.b};
    inOrder(e.a, e.b);
    stands.push_back(e);
  }
  std::map<std::pair<std::string, std::string>, std::pair<std::vector<std::size_t>, std::vector<std::size_t>>> groups;
  for (std::size_t i = 0; i < was.size(); ++i) groups[{was[i].stage, was[i].role}].first.push_back(i);
  for (std::size_t j = 0; j < now.size(); ++j) groups[{now[j].stage, now[j].role}].second.push_back(j);
  const auto plan = [](const gp_Pnt& p, const gp_Pnt& q) { return std::hypot(p.X() - q.X(), p.Y() - q.Y()); };
  const auto off = [&](const Ends& p, const Ends& q) { return std::max(plan(p.a, q.a), plan(p.b, q.b)); };
  const auto high = [](const Ends& p, const Ends& q) { return std::abs(p.a.Z() - q.a.Z()) + std::abs(p.b.Z() - q.b.Z()); };
  const auto give = [&](std::size_t i, std::size_t j) { found[j] = static_cast<int>(i), taken[i] = true; };
  // Those at one place in the plan (one over another): as many before as after, in their order of height; else the nearest height.
  const auto exact = [&](const std::vector<std::size_t>& before, const std::vector<std::size_t>& after, const std::vector<Ends>& from) {
    const auto lower = [](const Ends& p, const Ends& q) { return p.a.Z() + p.b.Z() < q.a.Z() + q.b.Z() - 0.01; };
    for (const std::size_t seed : before) {
      if (taken[seed]) continue;
      std::vector<std::size_t> olds, news;
      for (const std::size_t j : after)
        if (found[j] < 0 && off(from[seed], stands[j]) <= 1.0) news.push_back(j);
      if (news.empty()) continue;
      for (const std::size_t i : before)
        if (!taken[i] && off(from[seed], from[i]) <= 1.0) olds.push_back(i);
      std::stable_sort(olds.begin(), olds.end(), [&](std::size_t p, std::size_t q) { return lower(from[p], from[q]); });
      std::stable_sort(news.begin(), news.end(), [&](std::size_t p, std::size_t q) { return lower(stands[p], stands[q]); });
      if (olds.size() == news.size()) {
        for (std::size_t n = 0; n < olds.size(); ++n) give(olds[n], news[n]);
        continue;
      }
      while (true) {
        double best = 1e300;
        std::size_t bi = 0, bj = 0;
        for (const std::size_t i : olds)
          for (const std::size_t j : news)
            if (!taken[i] && found[j] < 0 && high(from[i], stands[j]) < best) best = high(from[i], stands[j]), bi = i, bj = j;
        if (best > 1e299) break;
        give(bi, bj);
      }
    }
  };
  for (const auto& [kind, g] : groups) exact(g.first, g.second, stood);
  // Where it stood and by its own key, of another kind now (a 通し柱 made a 管柱).
  {
    std::map<std::string, std::size_t> left;
    for (std::size_t i = 0; i < was.size(); ++i)
      if (!taken[i]) left.emplace(was[i].stage + "\n" + was[i].key, i);
    for (std::size_t j = 0; j < now.size(); ++j)
      if (found[j] < 0)
        if (const auto it = left.find(now[j].stage + "\n" + now[j].key); it != left.end() && !taken[it->second] && off(stood[it->second], stands[j]) <= 1.0) give(it->second, j);
  }
  if (x.moved || y.moved)
    for (const auto& [kind, g] : groups) exact(g.first, g.second, shifted);
  // The rest, each the other's nearest: a little aside (the pitch in a bay that changed), or on the same line, longer or shorter.
  const auto nearest = [&](const std::vector<std::size_t>& before, const std::vector<std::size_t>& after, const auto& apart) {
    std::map<std::size_t, std::pair<double, std::size_t>> of, by;  // before -> its nearest, after -> its nearest
    for (const std::size_t i : before)
      for (const std::size_t j : after) {
        if (taken[i] || found[j] >= 0) continue;
        const double d = apart(i, j);
        if (d > 1e299) continue;
        if (const auto it = of.find(i); it == of.end() || d < it->second.first - 1e-9) of[i] = {d, j};
        if (const auto it = by.find(j); it == by.end() || d < it->second.first - 1e-9) by[j] = {d, i};
      }
    for (const auto& [i, best] : of)
      if (by.at(best.second).second == i) give(i, best.second);
  };
  for (const auto& [kind, g] : groups) {
    nearest(g.first, g.second, [&](std::size_t i, std::size_t j) {
      const double d = off(shifted[i], stands[j]);
      return d <= (shift[i] ? 150.0 : 30.0) ? d + std::min(high(shifted[i], stands[j]), 1e4) * 1e-3 : 1e300;
    });
    nearest(g.first, g.second, [&](std::size_t i, std::size_t j) {
      const Ends &p = shifted[i], &q = stands[j];
      const double lp = plan(p.a, p.b), lq = plan(q.a, q.b);
      if (lp < 50 || lq < 50) return 1e300;
      const double ux = (p.b.X() - p.a.X()) / lp, uy = (p.b.Y() - p.a.Y()) / lp;
      const auto along = [&](const gp_Pnt& r) { return (r.X() - p.a.X()) * ux + (r.Y() - p.a.Y()) * uy; };
      const auto aside = [&](const gp_Pnt& r) { return std::abs((r.Y() - p.a.Y()) * ux - (r.X() - p.a.X()) * uy); };
      if (aside(q.a) > 5 || aside(q.b) > 5) return 1e300;
      const double s0 = std::min(along(q.a), along(q.b)), s1 = std::max(along(q.a), along(q.b));
      const double shared = (std::min(s1, lp) - std::max(s0, 0.0)) / std::max(lp, lq);
      return shared > 0.5 + 1e-6 ? 1 - shared + std::min(high(p, q), 1e4) * 1e-6 : 1e300;  // more than half of both: not one cut in two
    });
  }
  return found;
}
}  // namespace sbr::construction
