// Lane marks1: MaterialMark.h.
#include "MaterialMark.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace sbr::draw {
namespace {

constexpr double kShortest = 0.25;  // paper mm: a shorter piece is a speck

double dot(const gp_Vec2d& a, const gp_Pnt2d& p) { return a.X() * p.X() + a.Y() * p.Y(); }

struct Box {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
};
Box boxOf(const MarkLoop& loop) {
  Box b;
  for (const gp_Pnt2d& p : loop) b.x0 = std::min(b.x0, p.X()), b.y0 = std::min(b.y0, p.Y()), b.x1 = std::max(b.x1, p.X()), b.y1 = std::max(b.y1, p.Y());
  return b;
}

// How thick a part is: of a long one (straight or bent) its width.
double thicknessOf(const MarkLoop& loop) {
  double area = 0, round = 0;
  for (std::size_t i = 0; i < loop.size(); ++i) {
    const gp_Pnt2d &a = loop[i], &b = loop[(i + 1) % loop.size()];
    area += a.X() * b.Y() - b.X() * a.Y(), round += a.Distance(b);
  }
  area = std::abs(area) / 2;
  const double half = round / 2, root = half * half / 4 - area;
  return root > 0 ? half / 2 - std::sqrt(root) : std::sqrt(area);
}

// The pieces of the line n . p = c (n a unit vector) in the loops, even-odd. Its ends are on the loops' edges.
void across(const std::vector<MarkLoop>& loops, const gp_Vec2d& n, double c, double shortest, MarkLines& out) {
  const gp_Vec2d d(n.Y(), -n.X());
  std::vector<std::pair<double, gp_Pnt2d>> at;
  for (const MarkLoop& loop : loops)
    for (std::size_t i = 0; i < loop.size(); ++i) {
      const gp_Pnt2d &a = loop[i], &b = loop[(i + 1) % loop.size()];
      const double fa = dot(n, a) - c, fb = dot(n, b) - c;
      if ((fa > 0) == (fb > 0)) continue;  // (half-open: a corner on the line counts once)
      const double t = fa / (fa - fb);
      const gp_Pnt2d p(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t);
      at.push_back({dot(d, p), p});
    }
  std::sort(at.begin(), at.end(), [](const auto& l, const auto& r) { return l.first < r.first; });
  for (std::size_t k = 0; k + 1 < at.size(); k += 2)
    if (at[k + 1].first - at[k].first > shortest) out.push_back({at[k].second, at[k + 1].second});
}

// The pieces of a-b in the loops, even-odd.
void segment(const std::vector<MarkLoop>& loops, const gp_Pnt2d& a, const gp_Pnt2d& b, double shortest, MarkLines& out) {
  const gp_Vec2d d(a, b);
  const double length = d.Magnitude();
  if (length < 1e-9) return;
  const gp_Vec2d unit = d / length, n(-unit.Y(), unit.X());
  const double c = dot(n, a), from = dot(unit, a);
  MarkLines whole;
  across(loops, n, c, 0, whole);
  for (const auto& [p, q] : whole) {
    double t0 = dot(unit, p) - from, t1 = dot(unit, q) - from;
    if (t0 > t1) std::swap(t0, t1);
    t0 = std::max(t0, 0.0), t1 = std::min(t1, length);
    if (t1 - t0 > shortest) out.push_back({a.Translated(unit * t0), a.Translated(unit * t1)});
  }
}

// Lines at 45 degrees (`up`: up to the right) in groups of `lines`, `apart` from one another, `step` from group to group.
void slants(const std::vector<MarkLoop>& loops, bool up, int lines, double apart, double step, double shortest, MarkLines& out) {
  const double r = std::sqrt(0.5);
  const gp_Vec2d n = up ? gp_Vec2d(r, -r) : gp_Vec2d(r, r);
  double c0 = 1e300, c1 = -1e300;
  for (const gp_Pnt2d& p : loops.front()) c0 = std::min(c0, dot(n, p)), c1 = std::max(c1, dot(n, p));
  if (step <= 0 || (c1 - c0) / step > 20000) return;
  const std::size_t before = out.size();
  for (double k = std::floor(c0 / step); k * step <= c1; ++k)
    for (int i = 0; i < lines; ++i) across(loops, n, k * step + i * apart, shortest, out);
  // (a part so small that it lies between two groups: one in its middle)
  if (out.size() == before)
    for (int i = 0; i < lines; ++i) across(loops, n, (c0 + c1) / 2 + (i - (lines - 1) / 2.0) * apart, shortest, out);
}

gp_Vec2d longestSide(const MarkLoop& loop) {
  gp_Vec2d best(1, 0);
  double length = 0;
  for (std::size_t i = 0; i < loop.size(); ++i) {
    const gp_Vec2d d(loop[i], loop[(i + 1) % loop.size()]);
    if (d.Magnitude() > length + 1e-9) length = d.Magnitude(), best = d;
  }
  if (best.X() < -1e-9 || (std::abs(best.X()) <= 1e-9 && best.Y() < 0)) best.Reverse();
  return best.Magnitude() > 1e-12 ? best.Normalized() : gp_Vec2d(1, 0);
}

// A layer straight along `u`: where its faces are, across and along it.
struct Straight {
  gp_Vec2d u, n;
  double t0 = 1e300, t1 = -1e300, v0 = 1e300, v1 = -1e300;
  Straight(const MarkLoop& loop, const gp_Vec2d& along) : u(along), n(-along.Y(), along.X()) {
    for (const gp_Pnt2d& p : loop) t0 = std::min(t0, dot(u, p)), t1 = std::max(t1, dot(u, p)), v0 = std::min(v0, dot(n, p)), v1 = std::max(v1, dot(n, p));
  }
  gp_Pnt2d at(double t, double v) const { return gp_Pnt2d(u.X() * t + n.X() * v, u.Y() * t + n.Y() * v); }
};

// The line's length to each of its points.
std::vector<double> lengths(const std::vector<gp_Pnt2d>& line) {
  std::vector<double> out{0};
  for (std::size_t i = 0; i + 1 < line.size(); ++i) out.push_back(out.back() + line[i].Distance(line[i + 1]));
  return out;
}

void gravel(const std::vector<MarkLoop>& loops, const std::vector<gp_Pnt2d>& top, double thick, double scale, MarkLines& out) {
  const double step = 2.5 * scale, shortest = kShortest * scale;
  const std::vector<double> l = lengths(top);
  for (std::size_t i = 0; i + 1 < top.size(); ++i) {
    const double length = l[i + 1] - l[i];
    if (length < 1e-6) continue;
    const gp_Vec2d u = gp_Vec2d(top[i], top[i + 1]) / length, down(u.Y(), -u.X());
    // From the drawing's origin on a straight one, along the line where it turns: the same turn goes on round a corner.
    const double begin = top.size() == 2 ? std::floor(dot(u, top[0]) / step) * step - dot(u, top[0]) : -l[i];
    const double lean = std::min(thick, 4.0 * scale), small = std::min({thick * 0.55, step * 0.7, 1.6 * scale});
    for (int k = static_cast<int>(std::floor(-begin / step)) - 1; begin + k * step < length; ++k) {
      const double t = begin + k * step;
      const auto at = [&](double along, double under) { return top[i].Translated(u * along + down * under); };
      const auto put = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) { segment(loops, a, b, shortest, out); };
      if (const long long n = top.size() == 2 ? static_cast<long long>(std::floor(dot(u, top[0]) / step)) + k : k; n % 2 == 0) put(at(t, 0), at(t + lean * 0.7, thick));
      else put(at(t + step * 0.3, 0), at(t + step * 0.3 + small * 0.6, small)), put(at(t + step * 0.3 + small * 0.6, small), at(t + step * 0.3 + small * 1.2, 0));
    }
  }
}

}  // namespace

MarkOf insulationMarkOf(const std::string& words) {
  for (const char* word : {"フォーム", "ポリスチレン", "ウレタン", "フェノール", "発泡"})
    if (words.find(word) != std::string::npos) return MarkOf::Board;
  for (const char* word : {"断熱", "グラスウール", "ロックウール", "ウール", "セルロース"})
    if (words.find(word) != std::string::npos) return MarkOf::Fibre;
  return MarkOf::None;
}

MarkOf finishMarkOf(const std::string& words) {
  const auto has = [&](std::initializer_list<const char*> all) { return std::any_of(all.begin(), all.end(), [&](const char* w) { return words.find(w) != std::string::npos; }); };
  if (has({"ボード", "クロス", "カーペット", "塩ビ", "ビニル", "コンクリート"})) return MarkOf::None;  // (boards and sheets of other things: by name only)
  if (has({"防水層", "FRP防水", "ＦＲＰ防水", "防湿", "防水シート", "防水紙", "ルーフィング"})) return MarkOf::Sheet;
  if (has({"畳"})) return MarkOf::Tatami;
  if (has({"モルタル", "左官", "漆喰", "しっくい", "珪藻土", "プラスター"})) return MarkOf::Plaster;
  if (has({"フロアタイル"})) return MarkOf::None;
  if (has({"タイル", "大理石", "御影石", "石貼", "石張"})) return MarkOf::Tile;
  if (has({"フローリング", "羽目板", "縁甲板", "無垢板", "化粧材"})) return MarkOf::TimberFinish;
  return MarkOf::None;
}

double markWidth(MarkOf material) { return material == MarkOf::TimberLayer ? 0.25 : material == MarkOf::Plaster ? 0.2 : material == MarkOf::Sheet ? 0.35 : 0; }

MarkLines materialMark(const std::vector<MarkLoop>& loops, MarkOf material, double scale, const gp_Vec2d& along) {
  MarkLines out;
  if (loops.empty() || loops.front().size() < 3 || !(scale > 0)) return out;
  const MarkLoop& loop = loops.front();
  const double shortest = kShortest * scale;
  const auto run = [&] { return along.Magnitude() > 1e-9 ? along.Normalized() : longestSide(loop); };
  switch (material) {
    case MarkOf::None: break;
    case MarkOf::Ground:
    case MarkOf::OpenConcrete:
    case MarkOf::Concrete: slants(loops, true, 3, 0.8 * scale, (thicknessOf(loop) < 5 * scale ? 5 : 8) * scale, shortest, out); break;
    case MarkOf::PlainConcrete:
      if (thicknessOf(loop) >= 2 * scale) slants(loops, true, 3, 0.6 * scale, 4 * scale, shortest, out);
      break;
    case MarkOf::Gravel: {
      const Straight s(loop, run());
      gravel(loops, {s.at(s.t0, s.v1), s.at(s.t1, s.v1)}, s.v1 - s.v0, scale, out);
      break;
    }
    case MarkOf::Earth: {
      const Box b = boxOf(loop);
      // Under its top and once more half way down, where it is deep.
      for (const double y : {b.y1, (b.y0 + b.y1) / 2})
        if (y == b.y1 || b.y1 - b.y0 > 8 * scale)
          for (const auto& [p, q] : groundMark({gp_Pnt2d(b.x0, y), gp_Pnt2d(b.x1, y)}, scale)) segment(loops, p, q, shortest, out);
      break;
    }
    case MarkOf::Timber:
    case MarkOf::TimberMinor: {
      const Box b = boxOf(loop);
      segment(loops, gp_Pnt2d(b.x0, b.y0), gp_Pnt2d(b.x1, b.y1), 0, out);
      if (material == MarkOf::Timber) segment(loops, gp_Pnt2d(b.x0, b.y1), gp_Pnt2d(b.x1, b.y0), 0, out);
      break;
    }
    case MarkOf::TimberLayer:
      slants(loops, true, 1, 0, 3 * scale, shortest, out);
      slants(loops, false, 1, 0, 3 * scale, shortest, out);
      break;
    case MarkOf::Fibre: {
      const Straight s(loop, run());
      const double half = std::clamp((s.v1 - s.v0) / 2, 1.5 * scale, 4.0 * scale) / 2;  // a peak's distance to the next, halved
      if ((s.t1 - s.t0) / half > 20000 || s.v1 - s.v0 < 1e-6) break;
      for (double k = std::floor(s.t0 / half); k * half < s.t1; ++k) {
        const bool even = std::fmod(std::abs(k), 2.0) < 0.5;
        segment(loops, s.at(k * half, even ? s.v0 : s.v1), s.at((k + 1) * half, even ? s.v1 : s.v0), 0.02 * scale, out);
      }
      break;
    }
    case MarkOf::Board: {
      const Straight s(loop, run());
      const double thick = s.v1 - s.v0;
      if (thick >= 2 * scale) {
        slants(loops, true, 1, 0, 1.2 * scale, shortest, out);
        slants(loops, false, 1, 0, 1.2 * scale, shortest, out);
        break;
      }
      const double step = std::max(thick, 1.2 * scale);
      if (thick < 1e-6 || (s.t1 - s.t0) / step > 20000) break;
      for (double k = std::floor(s.t0 / step); k * step < s.t1; ++k)
        for (const bool up : {true, false}) segment(loops, s.at(k * step, up ? s.v0 : s.v1), s.at((k + 1) * step, up ? s.v1 : s.v0), 0.02 * scale, out);
      break;
    }
    case MarkOf::Plywood: {
      const Straight s(loop, run());
      const double thick = s.v1 - s.v0;
      const int n = thick < 1.2 * scale - 1e-6 ? 1 : 2;
      for (int k = 1; k <= n; ++k) segment(loops, s.at(s.t0 - scale, s.v0 + thick * k / (n + 1)), s.at(s.t1 + scale, s.v0 + thick * k / (n + 1)), shortest, out);
      break;
    }
    case MarkOf::Packing: slants(loops, true, 1, 0, 0.85 * scale, 0.02 * scale, out); break;
    case MarkOf::TimberFinish:
    case MarkOf::Tile:
      if (thicknessOf(loop) >= 0.8 * scale) slants(loops, true, 1, 0, 0.8 * scale, shortest, out);
      break;
    case MarkOf::Plaster: {
      // Dots 1.2 apart, every other row between those over it; one row in the middle of a thin coat.
      const Straight s(loop, run());
      const double step = 1.2 * scale, thick = s.v1 - s.v0, dot = 0.2 * scale;
      if (thick < 1e-6 || (s.t1 - s.t0) / step > 20000) break;
      const int rows = std::max(1, static_cast<int>(std::floor(thick / step)));
      for (int r = 0; r < rows; ++r) {
        const double v = s.v0 + thick * (r + 0.5) / rows, shift = r % 2 ? step / 2 : 0;
        for (double k = std::floor(s.t0 / step); k * step < s.t1; ++k) segment(loops, s.at(k * step + shift, v), s.at(k * step + shift + dot, v), dot * 0.9, out);
      }
      break;
    }
    case MarkOf::Tatami: {
      const Straight s(loop, run());
      const double step = 1.0 * scale, thick = s.v1 - s.v0, wave = 0.25 * scale;
      if (thick < 1e-6 || (s.t1 - s.t0) / step > 20000) break;
      const int turns = std::max(2, static_cast<int>(std::lround(thick / (1.2 * scale))));
      for (double k = std::floor(s.t0 / step); k * step < s.t1; ++k)
        for (int i = 0; i < turns; ++i)
          segment(loops, s.at(k * step + (i % 2 ? wave : -wave), s.v0 + thick * i / turns), s.at(k * step + (i % 2 ? -wave : wave), s.v0 + thick * (i + 1) / turns), 0.02 * scale, out);
      break;
    }
    case MarkOf::Sheet: {
      const Straight s(loop, run());
      segment(loops, s.at(s.t0 - scale, (s.v0 + s.v1) / 2), s.at(s.t1 + scale, (s.v0 + s.v1) / 2), shortest, out);
      break;
    }
  }
  return out;
}

MarkLoop layerUnder(const std::vector<gp_Pnt2d>& top, double thickness) {
  // Each piece moved out by the thickness, the corners where two of them meet, its two ends cut upright.
  MarkLoop out(top);
  const std::size_t n = top.size();
  if (n < 2) return out;
  std::vector<gp_Pnt2d> under(n);
  const auto side = [&](std::size_t i) {
    const gp_Vec2d d(top[i], top[i + 1]);
    return d.Magnitude() > 1e-9 ? d.Normalized() : gp_Vec2d(1, 0);
  };
  for (std::size_t i = 0; i < n; ++i) {
    const gp_Vec2d a = side(i ? i - 1 : 0), b = side(i + 1 < n ? i : n - 2);
    const gp_Vec2d na(a.Y(), -a.X()), nb(b.Y(), -b.X());
    const double turn = 1 + na.Dot(nb);
    if ((i == 0 || i + 1 == n) && std::abs(a.X()) > 0.2) under[i] = top[i].Translated(gp_Vec2d(0, -thickness / std::abs(a.X())));
    else under[i] = turn > 0.2 ? top[i].Translated((na + nb) * (thickness / turn)) : top[i].Translated(na * thickness);
  }
  for (std::size_t i = n; i-- > 0;) out.push_back(under[i]);
  return out;
}

MarkLines layerMark(const std::vector<gp_Pnt2d>& top, double thickness, MarkOf material, double scale) {
  if (top.size() < 2) return {};
  const MarkLoop loop = layerUnder(top, thickness);
  if (material != MarkOf::Gravel) return materialMark({loop}, material, scale);
  MarkLines out;
  gravel({loop}, top, thickness, scale, out);
  return out;
}

MarkLines groundMark(const std::vector<gp_Pnt2d>& surface, double scale) {
  constexpr int kLines = 4;
  constexpr double kApart = 0.8, kDeep = 2.0, kGroup = 4.0;
  MarkLines out;
  if (!(scale > 0)) return out;
  for (std::size_t i = 0; i + 1 < surface.size(); ++i) {
    const gp_Pnt2d &a = surface[i], &b = surface[i + 1];
    const double length = a.Distance(b);
    if (length < 1e-6 || length / scale > 20000) continue;
    const gp_Vec2d u = gp_Vec2d(a, b) / length, down(u.Y(), -u.X());
    const double from = dot(u, a), cell = kGroup * scale;
    // Strokes 2 deep at 45 degrees, each group within its own 4 mm: the two ways meet, with no gap and none over another.
    for (double k = std::floor(from / cell); k * cell < from + length; ++k)
      for (int s = 0; s < kLines; ++s) {
        const bool right = std::fmod(std::abs(k), 2.0) < 0.5;
        const double lo = std::max(k * cell - from, 0.0), hi = std::min((k + 1) * cell - from, length), way = right ? 1.0 : -1.0;
        const double t = (right ? k * cell : (k + 1) * cell) - from + way * s * kApart * scale;
        if (t < lo - 1e-9 || t > hi + 1e-9) continue;
        const double deep = std::min(kDeep * scale, right ? hi - t : t - lo);
        if (deep < kShortest * scale) continue;
        out.push_back({a.Translated(u * t), a.Translated(u * (t + way * deep) + down * deep)});
      }
  }
  return out;
}

std::vector<gp_Pnt2d> breakLineOf(const gp_Pnt2d& a, const gp_Pnt2d& b, double scale) {
  const gp_Vec2d d(a, b);
  const double length = d.Magnitude();
  if (length < 1e-6) return {};
  const gp_Vec2d u = d / length, n(-u.Y(), u.X());
  const double past = 2.0 * scale, high = std::min(1.8 * scale, length / 3), half = high * 0.55;
  const gp_Pnt2d m = a.Translated(d * 0.5);
  return {a.Translated(u * -past), m.Translated(u * -half), m.Translated(u * (-half / 2) + n * high), m.Translated(u * (half / 2) - n * high), m.Translated(u * half),
          b.Translated(u * past)};
}

namespace {
struct Named {
  int pattern;
  MarkOf material;
  const char* words;
};
constexpr Named kNamed[] = {
    {7, MarkOf::Concrete, "鉄筋コンクリートの切り口"},
    {17, MarkOf::OpenConcrete, "コンクリートの切り口（配筋は未入力）"},
    {8, MarkOf::PlainConcrete, "無筋・捨てコンクリートの切り口"},
    {9, MarkOf::Gravel, "砕石・割栗"},
    {10, MarkOf::Ground, "地盤"},
    {11, MarkOf::Earth, "埋め戻しの土"},
    {2, MarkOf::TimberLayer, "構造用の木材の切り口（柱・間柱の層）"},
    {5, MarkOf::Timber, "構造材の切り口（柱・梁・桁・土台など）"},
    {4, MarkOf::TimberMinor, "補助構造材の切り口（間柱・根太・垂木など）"},
    {1, MarkOf::Plywood, "合板・野地板・面材の切り口（積層の線）"},
    {3, MarkOf::Fibre, "断熱材（繊維系）"},
    {6, MarkOf::Board, "断熱材（板状・発泡系。材料名は引出線の字）"},
    {12, MarkOf::Plaster, "モルタル・左官の切り口"},
    {13, MarkOf::TimberFinish, "化粧の木材の切り口（細かい斜線）"},
    {14, MarkOf::Tile, "石・タイルの切り口（名前は引出線の字）"},
    {15, MarkOf::Tatami, "畳"},
    {16, MarkOf::Sheet, "防水層・防湿シート（太線）"},
};
}  // namespace

int patternOf(MarkOf material) {
  for (const Named& n : kNamed)
    if (n.material == material) return n.pattern;
  return 0;
}
MarkOf markOfPattern(int pattern) {
  for (const Named& n : kNamed)
    if (n.pattern == pattern) return n.material;
  return MarkOf::None;
}
const std::vector<int>& markPatterns() {
  static const std::vector<int> all = [] {
    std::vector<int> out;
    for (const Named& n : kNamed) out.push_back(n.pattern);
    return out;
  }();
  return all;
}
const char* markName(MarkOf material) {
  for (const Named& n : kNamed)
    if (n.material == material) return n.words;
  return "";
}

std::vector<Item> markSample(MarkOf material, double x0, double y0, double x1, double y1, double scale) {
  std::vector<Item> out;
  if (material == MarkOf::Ground) {
    Item top;
    top.kind = Item::Kind::Line;
    top.pen = Pen::Ground;
    top.points = {gp_Pnt2d(x0, y1 - 0.6 * scale), gp_Pnt2d(x1, y1 - 0.6 * scale)};
    out = markItems(groundMark(top.points, scale));
    out.push_back(std::move(top));
    return out;
  }
  if (material == MarkOf::Timber || material == MarkOf::TimberMinor) {  // a member's own cut, not a layer
    const double middle = (x0 + x1) / 2, half = (y1 - y0) / 2;
    x0 = middle - half, x1 = middle + half;
  }
  Item box;
  box.kind = Item::Kind::Polyline;
  box.pen = Pen::Cut;
  box.closed = true;
  box.width = material == MarkOf::Fibre || material == MarkOf::Board || material == MarkOf::Gravel || material == MarkOf::Plywood || (patternOf(material) >= 12 && material != MarkOf::OpenConcrete) ? 0.25 : 0;
  if (material == MarkOf::Sheet) y0 = (y0 + y1) / 2 - 0.5 * scale, y1 = y0 + 1.0 * scale;
  box.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y0), gp_Pnt2d(x1, y1), gp_Pnt2d(x0, y1)};
  out = markItems(materialMark({box.points}, material, scale), markWidth(material));
  out.push_back(std::move(box));
  return out;
}

std::vector<Item> markItems(const MarkLines& lines, double width) {
  std::vector<Item> out;
  out.reserve(lines.size());
  for (const auto& [a, b] : lines) {
    Item i;
    i.kind = Item::Kind::Line;
    i.pen = Pen::Hatch;
    i.points = {a, b};
    i.width = width;
    out.push_back(std::move(i));
  }
  return out;
}

}  // namespace sbr::draw
