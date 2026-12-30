// Lane rebardraw1: SectionInk.h.
#include "SectionInk.h"
#include "sbr/draw/SheetCheck.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace sbr::draw {
namespace {
constexpr int kInk = 0x000000, kConcrete = 0xE2E2E2, kPlain = 0xEEEEEE, kWhite = 0xFFFFFF, kSteel = 0xFFFFFF;
double crossed(const gp_Pnt2d& o, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  return (a.X() - o.X()) * (b.Y() - o.Y()) - (a.Y() - o.Y()) * (b.X() - o.X());
}
bool crossing(const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c, const gp_Pnt2d& d) {
  return crossed(a, b, c) * crossed(a, b, d) < -1e-9 && crossed(c, d, a) * crossed(c, d, b) < -1e-9;
}
}  // namespace

double inkTextWidth(const std::string& text, double height) {
  double n = 0;
  for (const char ch : text) {
    const unsigned char c = static_cast<unsigned char>(ch);
    if ((c & 0xC0) == 0x80) continue;
    n += c >= 0xE0 ? 1.0 : 0.6;
  }
  return n * height;
}

std::vector<std::string> inkWrap(const std::string& text, double width, double height) {
  std::vector<std::string> out;
  std::string line, word;
  const auto closes = [](const std::string& c) {
    for (const char* m : {"。", "、", "）", "」", "・", "：", ")"})
      if (c == m) return true;
    return false;
  };
  const auto put = [&](const std::string& piece) {
    if (!line.empty() && !closes(piece) && inkTextWidth(line + piece, height) > width) {
      // An opening bracket does not end a line.
      std::string carry;
      if (line.size() > 3 && line.compare(line.size() - 3, 3, "（") == 0) carry = "（", line.erase(line.size() - 3);
      while (!line.empty() && line.back() == ' ') line.pop_back();
      out.push_back(line);
      line = carry;
      if (piece == " ") return;
    }
    line += piece;
  };
  for (std::size_t i = 0; i < text.size();) {
    std::size_t n = 1;
    while (i + n < text.size() && (static_cast<unsigned char>(text[i + n]) & 0xC0) == 0x80) ++n;
    const std::string c = text.substr(i, n);
    i += n;
    if (n == 1 && c != " ") {  // a run of half-width letters and figures stays whole
      word += c;
      continue;
    }
    if (!word.empty()) put(word), word.clear();
    put(c);
  }
  if (!word.empty()) put(word);
  if (!line.empty()) out.push_back(line);
  return out;
}

SectionInk::Mask SectionInk::maskOf(const Loop& loop) {
  Mask m{loop, 1e300, 1e300, -1e300, -1e300};
  for (const gp_Pnt2d& p : loop) {
    m.x0 = std::min(m.x0, p.X()), m.x1 = std::max(m.x1, p.X());
    m.y0 = std::min(m.y0, p.Y()), m.y1 = std::max(m.y1, p.Y());
  }
  return m;
}

bool SectionInk::holds(const Mask& m, const gp_Pnt2d& p) {
  if (p.X() < m.x0 || p.X() > m.x1 || p.Y() < m.y0 || p.Y() > m.y1) return false;
  bool in = false;
  const Loop& l = m.loop;
  for (std::size_t i = 0, j = l.size() - 1; i < l.size(); j = i++)
    if ((l[i].Y() > p.Y()) != (l[j].Y() > p.Y()) && p.X() < (l[j].X() - l[i].X()) * (p.Y() - l[i].Y()) / (l[j].Y() - l[i].Y()) + l[i].X()) in = !in;
  return in;
}

std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> SectionInk::shown(const gp_Pnt2d& a, const gp_Pnt2d& b, const Mask* within) const {
  std::vector<const Mask*> around;
  const double x0 = std::min(a.X(), b.X()), x1 = std::max(a.X(), b.X()), y0 = std::min(a.Y(), b.Y()), y1 = std::max(a.Y(), b.Y());
  for (const Mask& m : masks_)
    if (x1 >= m.x0 && x0 <= m.x1 && y1 >= m.y0 && y0 <= m.y1) around.push_back(&m);
  if (around.empty() && !within) return {{a, b}};
  std::vector<double> at{0.0, 1.0};
  const gp_Vec2d d(a, b);
  const auto meet = [&](const Loop& l) {
    for (std::size_t i = 0; i < l.size(); ++i) {
      const gp_Pnt2d &p = l[i], &q = l[(i + 1) % l.size()];
      const gp_Vec2d e(p, q);
      const double den = d.Crossed(e);
      if (std::abs(den) < 1e-12) continue;
      const double t = gp_Vec2d(a, p).Crossed(e) / den, u = gp_Vec2d(a, p).Crossed(d) / den;
      if (t > 0 && t < 1 && u > -1e-9 && u < 1 + 1e-9) at.push_back(t);
    }
  };
  for (const Mask* m : around) meet(m->loop);
  if (within) meet(within->loop);
  std::sort(at.begin(), at.end());
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out;
  double from = -1;
  const auto point = [&](double t) { return a.Translated(d * t); };
  for (std::size_t k = 0; k + 1 < at.size(); ++k) {
    if (at[k + 1] - at[k] < 1e-9) continue;
    const gp_Pnt2d mid = point((at[k] + at[k + 1]) / 2);
    const bool seen = (!within || holds(*within, mid)) && std::none_of(around.begin(), around.end(), [&](const Mask* m) { return holds(*m, mid); });
    if (seen && from < 0) from = at[k];
    if (!seen && from >= 0) out.push_back({point(from), point(at[k])}), from = -1;
  }
  if (from >= 0) out.push_back({point(from), b});
  return out;
}

void SectionInk::line(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b, double width, int dash) {
  for (const auto& [p, q] : shown(a, b)) {
    if (p.Distance(q) < 0.02 * s_) continue;
    Item i;
    i.kind = Item::Kind::Line;
    i.pen = pen;
    i.points = {p, q};
    i.width = width;
    i.dash = dash;
    lines_.push_back(std::move(i));
  }
}

void SectionInk::path(Pen pen, const Loop& points, bool closed, double width, int dash) {
  // One item where nothing hides it (a CAD user moves it as one), else its pieces.
  bool whole = points.size() > 2;
  const std::size_t n = points.size() - (closed ? 0 : 1);
  std::vector<std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>> pieces;
  for (std::size_t k = 0; k < n; ++k) {
    pieces.push_back(shown(points[k], points[(k + 1) % points.size()]));
    whole = whole && pieces.back().size() == 1 && pieces.back()[0].first.IsEqual(points[k], 1e-9) &&
            pieces.back()[0].second.IsEqual(points[(k + 1) % points.size()], 1e-9);
  }
  const auto push = [&](Loop run, bool close) {
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = pen;
    i.points = std::move(run);
    i.closed = close;
    i.width = width;
    i.dash = dash;
    lines_.push_back(std::move(i));
  };
  if (whole) return push(points, closed);
  Loop run;
  for (const auto& side : pieces)
    for (const auto& [p, q] : side) {
      if (!run.empty() && !run.back().IsEqual(p, 1e-9)) {
        if (run.size() > 1) push(run, false);
        run.clear();
      }
      if (run.empty()) run.push_back(p);
      run.push_back(q);
    }
  if (run.size() > 1) push(run, false);
}

void SectionInk::hide(const Loop& loop) { masks_.push_back(maskOf(loop)); }

void SectionInk::fill(const Loop& loop, int rgb) {
  Item i;
  i.kind = Item::Kind::Fill;
  i.pen = Pen::Fill;
  i.points = loop;
  i.rgb = rgb;
  fills_.push_back(std::move(i));
}

void SectionInk::inside(const Mask& m, Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b, double width) {
  for (const auto& [p, q] : shown(a, b, &m)) {
    if (p.Distance(q) < 0.15 * s_) continue;
    Item i;
    i.kind = Item::Kind::Line;
    i.pen = pen;
    i.points = {p, q};
    i.width = width;
    lines_.push_back(std::move(i));
  }
}

void SectionInk::marks(const Loop& loop, Material material) {
  const Mask m = maskOf(loop);
  const double thin = 0.1;
  switch (material) {
    case Material::Concrete: {
      // 鉄筋コンクリート: three slanted strokes, here and there.
      const double dx = paper(17), dy = paper(8.5), len = paper(4.2), gap = paper(0.9);
      int row = 0;
      for (double y = m.y0 + paper(2.0); y < m.y1; y += dy, ++row)
        for (double x = m.x0 + paper(2.5) + (row % 2) * dx / 2; x < m.x1; x += dx)
          for (int k = 0; k < 3; ++k) inside(m, Pen::Visible, {x + k * gap, y}, {x + k * gap + len * 0.707, y + len * 0.707}, thin);
      break;
    }
    case Material::PlainConcrete: {  // small rings of the aggregate as short strokes, close together
      const double dx = paper(4.0), y = (m.y0 + m.y1) / 2, r = std::min(paper(0.5), (m.y1 - m.y0) / 5);
      int k = 0;
      for (double x = m.x0 + paper(1.5); x < m.x1 - r; x += dx, ++k) {
        const double at = y + (k % 2 ? r : -r) * 0.8;
        Loop t{{x - r, at - r * 0.7}, {x + r, at - r * 0.7}, {x, at + r}};
        for (std::size_t i = 0; i < 3; ++i) inside(m, Pen::Visible, t[i], t[(i + 1) % 3], thin);
      }
      break;
    }
    case Material::Gravel: {  // 割栗・砕石: stones stood on edge, leaning each way in turn
      const double h = m.y1 - m.y0, w = std::clamp(h * 0.55, paper(1.6), paper(3.4));
      int k = 0;
      for (double x = m.x0; x < m.x1; x += w, ++k) {
        const double lean = (k % 2 ? 1 : -1) * w * 0.28, cx = x + w / 2, cy = (m.y0 + m.y1) / 2;
        Loop stone;
        for (int a = 0; a < 14; ++a) {
          const double t = 2 * M_PI * a / 14, v = std::sin(t);
          stone.emplace_back(cx + w * 0.46 * std::cos(t) + lean * v, cy + h * 0.47 * v);
        }
        for (std::size_t i = 0; i < stone.size(); ++i) inside(m, Pen::Visible, stone[i], stone[(i + 1) % stone.size()], thin);
      }
      break;
    }
    case Material::Insulation: {  // 断熱材: a zigzag from face to face along it
      const bool upright = m.y1 - m.y0 > m.x1 - m.x0;
      const double across = upright ? m.x1 - m.x0 : m.y1 - m.y0, along = upright ? m.y1 - m.y0 : m.x1 - m.x0;
      const int n = std::max(2, static_cast<int>(std::round(along / std::max(across * 0.6, paper(1.6)))));
      for (int k = 0; k < n; ++k) {
        const double a = along * k / n, b = along * (k + 1) / n, p = k % 2 ? across : 0, q = k % 2 ? 0 : across;
        if (upright) inside(m, Pen::Visible, {m.x0 + p, m.y0 + a}, {m.x0 + q, m.y0 + b}, 0.13);
        else inside(m, Pen::Visible, {m.x0 + a, m.y0 + p}, {m.x0 + b, m.y0 + q}, 0.13);
      }
      break;
    }
    case Material::Timber:  // 構造材の断面
      inside(m, Pen::Visible, {m.x0, m.y0}, {m.x1, m.y1}, 0.13);
      inside(m, Pen::Visible, {m.x0, m.y1}, {m.x1, m.y0}, 0.13);
      break;
    case Material::Packing: {
      const double step = paper(1.2), h = m.y1 - m.y0;
      for (double x = m.x0 - h; x < m.x1; x += step) inside(m, Pen::Visible, {x, m.y0}, {x + h, m.y1}, 0.13);
      break;
    }
    case Material::Steel:
    case Material::None: break;
  }
}

void SectionInk::body(const Loop& loop, Material material, const std::vector<std::size_t>& open, double width) {
  marks(loop, material);
  // The outline: the runs between the open edges.
  if (open.empty()) path(Pen::Cut, loop, true, width);
  else {
    const auto isOpen = [&](std::size_t k) { return std::find(open.begin(), open.end(), k % loop.size()) != open.end(); };
    const std::size_t first = open.front();
    Loop run;
    for (std::size_t n = 1; n <= loop.size(); ++n) {
      const std::size_t k = (first + n) % loop.size();
      if (isOpen(k)) {
        if (run.size() > 1) path(Pen::Cut, run, false, width);
        run.clear();
        continue;
      }
      if (run.empty()) run.push_back(loop[k]);
      run.push_back(loop[(k + 1) % loop.size()]);
    }
    if (run.size() > 1) path(Pen::Cut, run, false, width);
  }
  switch (material) {
    case Material::Concrete: fill(loop, kConcrete); break;
    case Material::PlainConcrete: fill(loop, kPlain); break;
    case Material::Steel: fill(loop, kSteel); break;
    case Material::None: break;
    default: fill(loop, kWhite);
  }
  hide(loop);
}

void SectionInk::bar(const BarShape& b) {
  if (b.outline.size() < 3) return;
  if (b.cut) {
    fill(b.outline, kInk);
    path(Pen::Visible, b.outline, true, 0.1);
  } else {
    for (const auto& [p, q] : b.ribs) line(Pen::Visible, p, q, 0.08);
    path(Pen::Visible, b.outline, true, 0.18);
    fill(b.outline, kWhite);
  }
  hide(b.outline);
}

void SectionInk::groundMark(const gp_Pnt2d& a, const gp_Pnt2d& b) {
  const double y = a.Y(), x0 = std::min(a.X(), b.X()), x1 = std::max(a.X(), b.X());
  const double len = paper(2.2), gap = paper(0.8), step = paper(6.5);
  for (double x = x0 + paper(0.6); x < x1; x += step)
    for (int k = 0; k < 3 && x + k * gap < x1; ++k) line(Pen::Visible, {x + k * gap + len * 0.5, y}, {x + k * gap - len * 0.2, y - len * 0.7}, 0.13);
}

void SectionInk::breakLine(const gp_Pnt2d& a, const gp_Pnt2d& b) {
  const gp_Vec2d d(a, b);
  const double l = d.Magnitude();
  if (l < 1e-6) return;
  const gp_Vec2d u = d / l, n(-u.Y(), u.X());
  const double past = paper(2.0), z = std::min(paper(2.2), l / 4);
  const gp_Pnt2d m = a.Translated(d * 0.5);
  path(Pen::Visible, {a.Translated(u * -past), m.Translated(u * -z), m.Translated(u * (-z / 2) + n * z), m.Translated(u * (z / 2) - n * z), m.Translated(u * z), b.Translated(u * past)},
       false, 0.13);
}

void SectionInk::words(const gp_Pnt2d& at, const std::string& text, int hAlign, int vAlign, double height, double angle) {
  Item t;
  t.kind = Item::Kind::Text;
  t.pen = Pen::Text;
  t.text = text;
  t.height = height;
  t.hAlign = hAlign;
  t.vAlign = vAlign;
  t.angle = angle;
  t.points = {at};
  front_.push_back(std::move(t));
}

void SectionInk::leader(const gp_Pnt2d& at, const gp_Pnt2d& knee, const gp_Pnt2d& end, const std::string& text) {
  for (const auto& [p, q] : {std::pair{at, knee}, std::pair{knee, end}}) {
    if (p.Distance(q) < 1e-6) continue;
    Item l;
    l.kind = Item::Kind::Line;
    l.pen = Pen::Text;
    l.points = {p, q};
    l.width = 0.13;
    front_.push_back(std::move(l));
  }
  Item tip;
  tip.kind = Item::Kind::Arc;
  tip.pen = Pen::Text;
  tip.centre = at;
  tip.radius = paper(0.45);
  tip.sweep = 2 * M_PI;
  tip.leaderTip = true;
  tip.text = text;
  front_.push_back(std::move(tip));
  leaders_.push_back({at, knee, end});
}

void SectionInk::names(std::vector<Name> all, double x, double width, double top, double bottom) {
  if (all.empty()) return;
  // A name's leader ends on something drawn: one inside a part goes to that part's nearest edge (leader_off_target).
  for (Name& n : all) {
    double any = 1e300, best = 1e300;
    gp_Pnt2d edge = n.at;
    std::vector<gp_Vec2d> sides;  // to the lines round it, as the sheet's check sees them
    for (const Item& i : lines_)
      for (std::size_t k = 0; k + 1 < i.points.size() + (i.closed ? 1 : 0); ++k) {
        const gp_Pnt2d &a = i.points[k], &b = i.points[(k + 1) % i.points.size()];
        const gp_Vec2d d(a, b);
        const double l = d.SquareMagnitude(), t = l > 0 ? std::clamp(gp_Vec2d(a, n.at).Dot(d) / l, 0.0, 1.0) : 0.0;
        const gp_Pnt2d on = a.Translated(d * t);
        const double away = n.at.Distance(on);
        any = std::min(any, away);
        if (away > 1e-9 && away < paper(2.0) && t > 0 && t < 1) sides.push_back(gp_Vec2d(n.at, on) / away);
        if (i.pen == Pen::Cut && away < best) best = away, edge = on;
      }
    // (between two lines: in a bar or a layer, which is what is named)
    bool inside = false;
    for (std::size_t a = 0; a < sides.size() && !inside; ++a)
      for (std::size_t b = a + 1; b < sides.size() && !inside; ++b) inside = sides[a].Dot(sides[b]) < -0.99;
    if (any > paper(0.25) && !inside && best < paper(12)) n.at = edge;
  }
  const double h = 2.5, row = paper(h * 1.45), gap = paper(1.6), run = paper(3.0);
  std::vector<std::vector<std::string>> lines;
  for (const Name& n : all) lines.push_back(inkWrap(n.text, width / s_, h));
  std::vector<std::size_t> order(all.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return all[a].at.Y() > all[b].at.Y(); });
  std::vector<double> y(all.size());
  const auto high = [&](std::size_t k) { return lines[k].size() * row; };
  const auto place = [&] {
    // Each beside its point as near as may be: pushed down from the top, then up from the bottom.
    double total = 0;
    for (const std::size_t k : order) total += high(k) + gap;
    double lo = bottom, hi = top;
    if (total > hi - lo) hi = (hi + lo) / 2 + total / 2, lo = hi - total;
    double under = hi;
    for (const std::size_t k : order) y[k] = std::min(all[k].at.Y(), under - high(k) / 2), under = y[k] - high(k) / 2 - gap;
    double over = lo;
    for (auto it = order.rbegin(); it != order.rend(); ++it) y[*it] = std::max(y[*it], over + high(*it) / 2), over = y[*it] + high(*it) / 2 + gap;
  };
  const auto meets = [&](std::size_t a, std::size_t b) {
    const gp_Pnt2d ka(x - run, y[a]), kb(x - run, y[b]);
    return crossing(all[a].at, ka, all[b].at, kb) || crossing(all[a].at, ka, kb, {x, y[b]}) || crossing(all[b].at, kb, ka, {x, y[a]});
  };
  place();
  // Two leaders that cross change places in the column: each change makes the leaders shorter together, so it ends.
  for (std::size_t turn = 0; turn < all.size() * all.size() * 4; ++turn) {
    bool changed = false;
    for (std::size_t i = 0; i < order.size() && !changed; ++i)
      for (std::size_t j = i + 1; j < order.size() && !changed; ++j)
        if (meets(order[i], order[j])) std::swap(order[i], order[j]), changed = true;
    if (!changed) break;
    place();
  }
  for (const std::size_t k : order) {
    leader(all[k].at, {x - run, y[k]}, {x - paper(0.8), y[k]}, all[k].text);
    for (std::size_t n = 0; n < lines[k].size(); ++n) words({x, y[k] + (static_cast<double>(lines[k].size() - 1) / 2 - n) * row}, lines[k][n]);
  }
}

std::vector<Item> SectionInk::take() {
  std::vector<Item> out(fills_.rbegin(), fills_.rend());
  // The materials' marks and what is behind stop at the words.
  std::vector<const Item*> texts;
  for (const Item& i : front_)
    if (i.kind == Item::Kind::Text) texts.push_back(&i);
  for (const Item& i : lines_) {
    if (i.kind != Item::Kind::Line || i.points.size() != 2 || !(i.pen == Pen::Hidden || (i.pen == Pen::Visible && i.width > 0 && i.width < 0.11))) {
      out.push_back(i);
      continue;
    }
    for (const auto& [a, b] : clearOfText(i.points[0], i.points[1], texts, s_, 0.4)) {
      Item piece = i;
      piece.points = {a, b};
      out.push_back(std::move(piece));
    }
  }
  out.insert(out.end(), front_.begin(), front_.end());
  return out;
}

}  // namespace sbr::draw
