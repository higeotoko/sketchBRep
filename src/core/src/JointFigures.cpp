#include "JointFigures.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

#include "sbr/doc/FoundationRebar.h"
#include "sbr/draw/HardwareShapes.h"

namespace sbr::doc {
namespace {
namespace hw = draw::hardware;
using draw::Item;
using draw::Pen;
using json = nlohmann::json;
using Points = std::vector<gp_Pnt2d>;
constexpr double kPi = 3.14159265358979323846;
constexpr double kHeavy = 0.5, kTimber = 0.35, kThin = 0.13, kGrain = 0.09;

std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.0f", v);
  return text;
}
std::string size(double w, double d) { return mm(w) + "×" + mm(d); }
// How wide words are at 2.5 mm: a full-width character 2.5, others half.
double wide(const std::string& s, double kMm) {
  double w = 0;
  for (std::size_t i = 0; i < s.size(); ++i) {
    const auto c = static_cast<unsigned char>(s[i]);
    if (c < 0x80) w += 1.25;
    else if (c >= 0xC0) w += 2.5;
  }
  return w * kMm;
}

struct Sheet {
  double kMm = kJointScale;  // a millimetre on the paper, in the drawing's
  draw::View view;
  struct Name {
    gp_Pnt2d at;
    std::vector<std::string> lines;
  };

  void line(Pen pen, double u0, double v0, double u1, double v1, double width = 0) {
    Item i;
    i.pen = pen;
    i.width = width;
    i.points = {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v1)};
    view.items.push_back(std::move(i));
  }
  void path(Pen pen, Points points, bool closed, double width) {
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = pen;
    i.width = width;
    i.closed = closed;
    i.points = std::move(points);
    view.items.push_back(std::move(i));
  }
  void words(double u, double v, const std::string& s, double height = 2.5, int align = 0) {
    Item i;
    i.kind = Item::Kind::Text;
    i.pen = Pen::Text;
    i.text = s;
    i.height = height;
    i.hAlign = align;
    i.vAlign = 1;
    i.points = {gp_Pnt2d(u, v)};
    view.items.push_back(std::move(i));
  }
  void dot(const gp_Pnt2d& p) {
    Item i;
    i.kind = Item::Kind::Fill;
    i.pen = Pen::Text;
    for (int k = 0; k < 12; ++k) i.points.push_back(gp_Pnt2d(p.X() + 0.45 * kMm * std::cos(k * kPi / 6), p.Y() + 0.45 * kMm * std::sin(k * kPi / 6)));
    view.items.push_back(std::move(i));
  }
  void dim(double u0, double v0, double u1, double v1, double du, double dv, const std::string& text = {}) {
    view.dimensions.push_back({gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v1), gp_Vec2d(du, dv), text.empty() ? mm(std::hypot(u1 - u0, v1 - v0)) : text});
  }
  // A break line from a to b: the member goes on.
  void breaks(const gp_Pnt2d& a, const gp_Pnt2d& b) {
    gp_Vec2d t(a, b);
    const double length = t.Magnitude();
    if (length < 1) return;
    t /= length;
    const gp_Vec2d n(-t.Y(), t.X());
    const double z = std::min(1.2 * kMm, length / 6), over = 1.5 * kMm;
    const gp_Pnt2d m = a.Translated(t * (length / 2));
    path(Pen::Text, {a.Translated(t * -over), m.Translated(t * -z), m.Translated(t * (-z * 0.4) + n * z * 1.6),
                     m.Translated(t * (z * 0.4) - n * z * 1.6), m.Translated(t * z), b.Translated(t * over)}, false, 0.18);
  }
  // A timber seen or cut along its length: its two long edges, its grain. `upright`: a column. Its ends are drawn by the caller.
  void timberAlong(double u0, double v0, double u1, double v1, bool upright, bool cut) {
    const double width = cut ? kHeavy : kTimber;
    hw::hide(view, {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)});
    if (upright) line(Pen::Visible, u0, v0, u0, v1, width), line(Pen::Visible, u1, v0, u1, v1, width);
    else line(Pen::Visible, u0, v0, u1, v0, width), line(Pen::Visible, u0, v1, u1, v1, width);
    const double across = upright ? u1 - u0 : v1 - v0;
    const int n = std::max(3, static_cast<int>(across / (3.2 * kMm)));
    for (int k = 1; k <= n; ++k) {  // slightly wavy: the grain, not an edge
      const double c = across * (k - 0.5 + 0.12 * ((k * 7) % 3 - 1)) / n, a = 1.6 + 0.6 * (k % 3), from = (upright ? v0 : u0), to = (upright ? v1 : u1);
      Points p;
      const int steps = std::max(6, static_cast<int>((to - from) / 25));
      for (int s = 0; s <= steps; ++s) {
        const double l = from + (to - from) * s / steps, w = a * std::sin((l + 90.0 * k) / 85.0);
        p.push_back(upright ? gp_Pnt2d(u0 + c + w, l) : gp_Pnt2d(l, v0 + c + w));
      }
      path(Pen::Visible, std::move(p), false, kGrain);
    }
  }
  // A timber cut across: its outline and the cross of an end grain.
  void timberEnd(double u0, double v0, double u1, double v1) {
    hw::hide(view, {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)});
    path(Pen::Visible, {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)}, true, kHeavy);
    line(Pen::Visible, u0, v0, u1, v1, kThin);
    line(Pen::Visible, u1, v0, u0, v1, kThin);
  }
  // Concrete cut: groups of three slanted lines inside the loop (read in black and white, no grey under the bars).
  void concrete(const Points& loop, double step) {
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    for (const gp_Pnt2d& p : loop) u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
    for (double c = u0 - v1 + step * 0.4; c < u1 - v0; c += step)
      for (int k = -1; k <= 1; ++k) {  // u - v = c
        const double cc = c + k * 1.3 * kMm;
        std::vector<double> at;
        for (std::size_t i = 0; i < loop.size(); ++i) {
          const gp_Pnt2d &a = loop[i], &b = loop[(i + 1) % loop.size()];
          const double fa = a.X() - a.Y() - cc, fb = b.X() - b.Y() - cc;
          if ((fa > 0) != (fb > 0)) at.push_back(a.X() + (b.X() - a.X()) * fa / (fa - fb));
        }
        std::sort(at.begin(), at.end());
        for (std::size_t i = 0; i + 1 < at.size(); i += 2) line(Pen::Visible, at[i], at[i] - cc, at[i + 1], at[i + 1] - cc, kGrain);
      }
  }
  // Names in one column, their leaders to a dot on what they name: in the order of the things, so that none cross.
  void names(std::vector<Name> list, double column, bool right, double top) {
    std::sort(list.begin(), list.end(), [](const Name& a, const Name& b) { return a.at.Y() > b.at.Y(); });
    const double lineStep = 3.7 * kMm, gap = 2.2 * kMm, sign = right ? 1.0 : -1.0;
    const auto height = [&](const Name& n) { return lineStep * static_cast<double>(n.lines.size()); };
    std::vector<double> at(list.size());
    const auto lay = [&] {
      // As near their things as they may be: pushed down from the top, then up where they ran on past theirs.
      double limit = top;
      for (std::size_t i = 0; i < list.size(); ++i) {
        at[i] = std::min(limit, list[i].at.Y() + lineStep * 0.5);
        limit = at[i] - height(list[i]) - gap;
      }
      for (std::size_t round = 0; round < 40; ++round)
        for (std::size_t i = 0; i < list.size(); ++i) {
          const double want = list[i].at.Y(), up = i == 0 ? top : at[i - 1] - height(list[i - 1]) - gap;
          if (at[i] < want) at[i] = std::min(want, up);
          double pushed = 0;
          for (std::size_t k = i + 1; k < list.size(); ++k) pushed += std::max(0.0, list[k].at.Y() - at[k]);
          if (pushed > 8 * kMm && at[i] + 0.5 * kMm <= up) at[i] += 0.5 * kMm;
        }
    };
    const double elbow = column - sign * 9 * kMm;
    const auto crossing = [&](std::size_t i, std::size_t k) {
      const auto side = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& p) {
        return (b.X() - a.X()) * (p.Y() - a.Y()) - (b.Y() - a.Y()) * (p.X() - a.X());
      };
      const gp_Pnt2d a = list[i].at, b(elbow, at[i]), c = list[k].at, d(elbow, at[k]);
      return side(a, b, c) * side(a, b, d) < 0 && side(c, d, a) * side(c, d, b) < 0;
    };
    lay();
    for (std::size_t round = 0; round < list.size() * list.size(); ++round) {
      bool changed = false;
      for (std::size_t i = 0; i + 1 < list.size() && !changed; ++i)
        for (std::size_t k = i + 1; k < list.size() && !changed; ++k)
          if (crossing(i, k)) std::swap(list[i], list[k]), lay(), changed = true;
      if (!changed) break;
    }
    for (std::size_t i = 0; i < list.size(); ++i) {
      path(Pen::Text, {list[i].at, gp_Pnt2d(elbow, at[i]), gp_Pnt2d(column - sign * kMm, at[i])}, false, kThin);
      dot(list[i].at);
      for (std::size_t l = 0; l < list[i].lines.size(); ++l) words(column, at[i] - lineStep * static_cast<double>(l), list[i].lines[l], 2.5, right ? 0 : 2);
    }
  }
};

// ---- the stem's bars -------------------------------------------------------------------------------------------------
// To be drawn with RebarShapes (lane rebardraw1) when it is here: only stemBars below draws them. A bar is as wide as its nominal
// diameter (JIS G 3112: D10 9.53, D13 12.7 ...), with its ribs.
double nominal(int name) {
  switch (name) {
    case 10: return 9.53;
    case 13: return 12.7;
    case 16: return 15.9;
    case 19: return 19.1;
    case 22: return 22.2;
    default: return name;
  }
}
void barAlong(Sheet& s, const Points& axis, double d) {
  Points left, right;
  for (std::size_t i = 0; i < axis.size(); ++i) {
    gp_Vec2d t(axis[i == 0 ? 0 : i - 1], axis[i + 1 == axis.size() ? i : i + 1]);
    t.Normalize();
    const gp_Vec2d n(-t.Y() * d / 2, t.X() * d / 2);
    left.push_back(axis[i].Translated(n)), right.push_back(axis[i].Translated(-n));
  }
  Points loop = left;
  loop.insert(loop.end(), right.rbegin(), right.rend());
  hw::hide(s.view, loop);
  s.path(Pen::Visible, loop, true, 0.2);
  double due = d * 0.7;  // the ribs' distance (D13: 8.9 at most)
  for (std::size_t i = 0; i + 1 < axis.size(); ++i) {
    gp_Vec2d t(axis[i], axis[i + 1]);
    const double length = t.Magnitude();
    t /= length;
    const gp_Vec2d n(-t.Y() * d / 2, t.X() * d / 2);
    double at = due;
    for (; at < length; at += d * 0.7) {
      const gp_Pnt2d c = axis[i].Translated(t * at);
      const gp_Pnt2d a = c.Translated(n), b = c.Translated(-n);
      s.line(Pen::Visible, a.X(), a.Y(), b.X(), b.Y(), 0.08);
    }
    due = at - length;
  }
}
void barEnd(Sheet& s, const gp_Pnt2d& at, double d) {
  Points p;
  for (int k = 0; k < 24; ++k) p.push_back(gp_Pnt2d(at.X() + d / 2 * std::cos(k * kPi / 12), at.Y() + d / 2 * std::sin(k * kPi / 12)));
  hw::hide(s.view, p);
  Item i;
  i.kind = Item::Kind::Fill;
  i.pen = Pen::Visible;
  i.points = p;
  s.view.items.push_back(std::move(i));
}
struct StemBars {
  bool drawn = false;
  std::string top, web, vertical, bottom;
  gp_Pnt2d topAt, webAt, verticalAt, bottomAt;  // on the section
};
// `a`: along the wall from u = -half to half; `b`: across it. The stem's top at v = 0, the concrete's bottom at `under`.
StemBars stemBars(Sheet& a, Sheet& b, const json& in, double half, double under, bool deeper) {
  StemBars out;
  const json r = in.is_object() ? in.value("rebar", json()) : json();
  if (!r.is_object()) return out;
  const auto bar = [&](const char* key) -> std::optional<double> {
    if (!r.contains(key) || !r.at(key).is_object()) return std::nullopt;
    const auto parsed = parseRebarBar(r.at(key).value("bar", std::string()));
    return parsed ? std::optional<double>(nominal(static_cast<int>(std::lround(parsed->dia)))) : std::nullopt;
  };
  const auto named = [&](const char* key) {
    const json& x = r.at(key);
    std::string s = x.value("bar", std::string());
    if (x.contains("count") && x.at("count").is_number()) s = mm(x.at("count").get<double>()) + "-" + s;
    if (x.contains("pitch") && x.at("pitch").is_number()) s += "@" + mm(x.at("pitch").get<double>());
    return s;
  };
  const auto top = bar("top"), web = bar("web"), up = bar("vertical"), low = bar("bottom");
  const double sw = in.value("stem_width", 150.0), cover = r.value("cover_stem", 40.0), base = r.value("cover_base", 60.0);
  const double d = up.value_or(9.53), loop = 1.5 * d;  // the bend's inside radius: 3d across (公共建築工事標準仕様書 表5.3.1, D16 以下)
  const double x0 = -(sw / 2 - cover) + d / 2;         // the upright, its outside at the cover (off the anchor bolts)
  const double cu = x0 + d / 2 + loop;                 // the hook's middle
  const bool hook = up && r.at("vertical").value("hook", false);
  const double crown = -cover - loop - d;              // the hook's middle height
  const auto inside = [&](double bigger, double want) { return std::clamp(want, x0 + d / 2 + bigger / 2, cu + loop - bigger / 2); };
  if (up) {
    const double pitch = r.at("vertical").value("pitch", 300.0), bottom = under + base + d / 2;
    const double hi = hook ? -cover - d / 2 : -cover;
    for (double u = pitch / 2 - pitch * std::ceil(half / pitch); u < half - d; u += pitch)
      if (u > -half + d) barAlong(a, {gp_Pnt2d(u, deeper ? under : bottom), gp_Pnt2d(u, hi)}, d);
    Points axis;
    if (deeper) axis.push_back(gp_Pnt2d(x0, under));
    else {
      axis.push_back(gp_Pnt2d(x0 + 2 * d + 8 * d, bottom));  // its foot turned into the slab
      for (int k = 0; k <= 8; ++k) axis.push_back(gp_Pnt2d(x0 + 2 * d - 2 * d * std::sin(k * kPi / 16), bottom + 2 * d - 2 * d * std::cos(k * kPi / 16)));
    }
    if (hook) {
      for (int k = 0; k <= 16; ++k) axis.push_back(gp_Pnt2d(cu - (loop + d / 2) * std::cos(k * kPi / 16), crown + (loop + d / 2) * std::sin(k * kPi / 16)));
      axis.push_back(gp_Pnt2d(cu + loop + d / 2, crown - 4 * d));
    } else {
      axis.push_back(gp_Pnt2d(x0, -cover));
    }
    barAlong(b, axis, d);
    out.vertical = named("vertical"), out.verticalAt = gp_Pnt2d(x0, crown - 0.36 * -under);
  }
  if (top) {
    // Under the hook, off the anchor bolts (8 mm and more from the middle).
    const double u = inside(*top, std::min(cu, -(8 + *top / 2 + 1)));
    const double reach = loop - *top / 2, v = hook ? crown + std::sqrt(std::max(0.0, reach * reach - (u - cu) * (u - cu))) : -cover - *top / 2;
    barAlong(a, {gp_Pnt2d(-half, v), gp_Pnt2d(half, v)}, *top);
    barEnd(b, gp_Pnt2d(u, v), *top);
    out.top = named("top"), out.topAt = gp_Pnt2d(u, v);
  }
  if (web) {
    const double u = x0 + d / 2 + *web / 2, v = -in.value("stem_height", 400.0) / 2;
    barAlong(a, {gp_Pnt2d(-half, v), gp_Pnt2d(half, v)}, *web);
    barEnd(b, gp_Pnt2d(u, v), *web);
    out.web = named("web"), out.webAt = gp_Pnt2d(u, v);
  }
  if (low && !deeper) {
    const double v = under + base + d + *low / 2 , u = x0 + d / 2 + *low / 2 + d;
    barAlong(a, {gp_Pnt2d(-half, v), gp_Pnt2d(half, v)}, *low);
    barEnd(b, gp_Pnt2d(u, v), *low);
    out.bottom = named("bottom"), out.bottomAt = gp_Pnt2d(u, v);
  }
  out.drawn = up || top || web || low;
  return out;
}

void add(draw::View& to, Sheet&& from, double du, double dv) {
  const auto move = [&](gp_Pnt2d& p) { p.SetCoord(p.X() + du, p.Y() + dv); };
  for (Item& i : from.view.items) {
    for (gp_Pnt2d& p : i.points) move(p);
    move(i.centre);
    to.items.push_back(std::move(i));
  }
  for (auto& x : from.view.dimensions) move(x.a), move(x.b), to.dimensions.push_back(std::move(x));
}

std::string placesLine(const JointUse& use, const char* what) {
  const std::string count = "（" + std::to_string(use.places.size()) + " か所）";
  if (use.places.size() > 8) return std::string("この納まりを使う") + what + "：" + std::to_string(use.places.size()) + " か所。位置は柱頭柱脚金物算定平面図の " + use.mark;
  std::string s;
  for (const auto& p : use.places) s += (s.empty() ? "" : "、") + p;
  return std::string("この納まりを使う") + what + "：" + s + count;
}

// The title, the lines under it, the marks' key.
void caption(Sheet& s, double u, double v, const std::string& title, const std::vector<std::string>& lines, bool concrete, double keyAt) {
  const double kMm = s.kMm, up = v;
  s.words(u, v, title, 3.5);
  double at = v - 6.5 * kMm;
  for (const auto& l : lines) s.words(u, at, l), at -= 4.2 * kMm;
  double k = keyAt;
  const auto box = [&](double& u0) {
    return Points{gp_Pnt2d(u0, up - 3 * kMm), gp_Pnt2d(u0 + 9 * kMm, up - 3 * kMm), gp_Pnt2d(u0 + 9 * kMm, up + 3 * kMm), gp_Pnt2d(u0, up + 3 * kMm)};
  };
  s.words(k, up, "凡例", 2.5), k += 9 * kMm;
  s.path(Pen::Visible, box(k), true, kTimber);
  s.line(Pen::Visible, k, up - 3 * kMm, k + 9 * kMm, up + 3 * kMm, kThin), s.line(Pen::Visible, k + 9 * kMm, up - 3 * kMm, k, up + 3 * kMm, kThin);
  s.words(k + 10.5 * kMm, up, "木の小口（切り口）"), k += 14.5 * kMm + wide("木の小口（切り口）", kMm);
  if (concrete) {
    const Points b = box(k);
    s.concrete(b, 6 * kMm), s.path(Pen::Visible, b, true, kTimber);
    s.words(k + 10.5 * kMm, up, "コンクリートの切り口"), k += 14.5 * kMm + wide("コンクリートの切り口", kMm);
  }
  s.breaks(gp_Pnt2d(k + 4 * kMm, up - 3 * kMm), gp_Pnt2d(k + 4 * kMm, up + 3 * kMm));
  s.words(k + 8 * kMm, up, "この先も続く（破断線）");
}

struct StemShape {
  bool known = false, mat = false;
  double width = 150, height = 400, under = 0;
  Points section;  // the concrete across, its slab going on to the right
  double slabEnd = 0, slabTop = 0, slabBottom = 0;
};
// `drop`: how much of the stem is left out (its height as drawn).
StemShape stemOf(const json& in, double depth, double drop = 0) {
  StemShape s;
  s.known = in.is_object();
  s.width = s.known ? in.value("stem_width", 150.0) : 150.0;
  if (!s.known) {
    s.height = depth, s.under = -depth;
    return s;
  }
  s.mat = in.value("type", std::string("strip")) == "mat";
  s.height = in.value("stem_height", s.mat ? 400.0 : 600.0);
  s.height -= drop;
  const double w = s.width / 2, h = -s.height;
  if (s.mat) {
    const double t = in.value("slab_thickness", 150.0), ew = in.value("edge_width", 300.0) / 2, ed = std::max(0.0, in.value("edge_depth", 150.0));
    s.slabEnd = w + 170, s.slabTop = h, s.slabBottom = h - t, s.under = h - t - ed;
    s.section = {gp_Pnt2d(-w, 0), gp_Pnt2d(-w, h - t)};
    if (ed > 0)
      for (const auto& p : {gp_Pnt2d(-ew, h - t), gp_Pnt2d(-ew, s.under), gp_Pnt2d(ew, s.under), gp_Pnt2d(ew, h - t)}) s.section.push_back(p);
    s.slabEnd = std::max(s.slabEnd, ew + 60);
    for (const auto& p : {gp_Pnt2d(s.slabEnd, h - t), gp_Pnt2d(s.slabEnd, h), gp_Pnt2d(w, h), gp_Pnt2d(w, 0)}) s.section.push_back(p);
  } else {
    const double t = in.value("footing_thickness", 150.0), f = in.value("footing_width", 450.0) / 2;
    s.under = h - t;
    s.section = {gp_Pnt2d(-w, 0), gp_Pnt2d(-w, h), gp_Pnt2d(-f, h), gp_Pnt2d(-f, h - t), gp_Pnt2d(f, h - t), gp_Pnt2d(f, h), gp_Pnt2d(w, h), gp_Pnt2d(w, 0)};
  }
  return s;
}
}  // namespace

int holdDownBolts(const std::string& mark) {
  return mark == "(へ)" ? 2 : mark == "(と)" || mark == "(ぬ)" ? 3 : mark == "(ち)" ? 4 : mark == "(り)" ? 5 : 0;
}
bool strapMark(const std::string& mark) { return mark == "(に)" || mark == "(ほ)"; }

draw::View holdDownFootFigure(const JointFigureInput& in, const JointUse& use, int number) {
  constexpr double kMm = kJointScale;
  const int bolts = std::max(2, holdDownBolts(use.mark));
  const bool two = use.mark == "(ぬ)";
  const std::string part = two ? "HD-B15" : use.abbreviation;
  const double half = 400, cw = in.columnW / 2, sillTop = in.packing + in.sillD, gap = 30;
  const double foot = sillTop + gap, axis = cw + hw::kHoldDownAnchor, columnTop = foot + hw::holdDownLength(bolts) + 70;
  const double embed = hw::anchorEmbedment(16), above = foot + hw::kHoldDownBase + 6 + hw::nutHeight(16) + 8;
  const double length16 = hw::anchorLength(16, embed + above), length12 = hw::anchorLength(12, 250 + sillTop + 4.5 + hw::nutHeight(12) + 3);
  StemShape stem = stemOf(in.foundation, embed + 140);
  // A deep foundation: some of its stem, under the anchor, left out between two break lines, for the sheet to stay at 1:10.
  double drop = 0;
  if (stem.known) {
    const double tall = columnTop - stem.under + 660, room = stem.height - embed - 130;
    if (tall > 2150 && room > 0) drop = std::min(room, std::max(100.0, tall - 2150)), stem = stemOf(in.foundation, embed + 140, drop);
  }
  const double under = std::min(stem.under, -embed - 60.0);
  const bool shallow = stem.known && stem.under > -embed - 10.0;  // the anchor would come out of the concrete

  // ---- A: cut at the wall's middle ----
  Sheet a{kMm}, b{kMm};
  const double lowest = stem.known ? stem.under : under;
  const Points along{gp_Pnt2d(-half, lowest), gp_Pnt2d(half, lowest), gp_Pnt2d(half, 0), gp_Pnt2d(-half, 0)};
  a.concrete(along, 170);
  a.line(Pen::Visible, -half, 0, half, 0, kHeavy);
  if (stem.known) a.line(Pen::Visible, -half, lowest, half, lowest, kHeavy);
  // B's concrete before the bars.
  const double sw = stem.width / 2;
  Points across = stem.section;
  if (!stem.known) across = {gp_Pnt2d(-sw, 0), gp_Pnt2d(-sw, lowest), gp_Pnt2d(sw, lowest), gp_Pnt2d(sw, 0)};
  b.concrete(across, 170);
  for (std::size_t i = 0; i < across.size(); ++i) {
    const gp_Pnt2d &p = across[i], &q = across[(i + 1) % across.size()];
    const bool open = stem.known ? stem.mat && std::abs(p.X() - stem.slabEnd) < 1e-6 && std::abs(q.X() - stem.slabEnd) < 1e-6
                                 : std::abs(p.Y() - lowest) < 1e-6 && std::abs(q.Y() - lowest) < 1e-6;
    if (open) b.breaks(p, q);
    else b.line(Pen::Visible, p.X(), p.Y(), q.X(), q.Y(), kHeavy);
  }
  const StemBars bars = stemBars(a, b, in.foundation, half, lowest, !stem.known);
  if (drop > 0) {
    const double v = -embed - 80;
    for (Sheet* s : {&a, &b}) {
      const double u = s == &a ? half : sw;
      hw::hide(s->view, {gp_Pnt2d(-u - 5, v - 15), gp_Pnt2d(u + 5, v - 15), gp_Pnt2d(u + 5, v + 15), gp_Pnt2d(-u - 5, v + 15)});
      s->breaks(gp_Pnt2d(-u, v - 15), gp_Pnt2d(u, v - 15)), s->breaks(gp_Pnt2d(-u, v + 15), gp_Pnt2d(u, v + 15));
    }
  }
  a.breaks(gp_Pnt2d(-half, lowest), gp_Pnt2d(-half, 0)), a.breaks(gp_Pnt2d(half, lowest), gp_Pnt2d(half, 0));
  if (!stem.known) a.breaks(gp_Pnt2d(-half, lowest), gp_Pnt2d(half, lowest));
  // The sill on its packing.
  if (in.packing > 0) {
    for (double u : {-half + 40, -60.0, half - 160}) {
      const Points pad{gp_Pnt2d(u, 0), gp_Pnt2d(u + 120, 0), gp_Pnt2d(u + 120, in.packing), gp_Pnt2d(u, in.packing)};
      a.path(Pen::Visible, pad, true, 0.25);
      for (double k = 15; k < 120; k += 15) a.line(Pen::Visible, u + k, 0, u + k, in.packing, kGrain);
    }
  }
  a.timberAlong(-half, in.packing, half, sillTop, false, true);
  a.breaks(gp_Pnt2d(-half, in.packing), gp_Pnt2d(-half, sillTop)), a.breaks(gp_Pnt2d(half, in.packing), gp_Pnt2d(half, sillTop));
  a.timberAlong(-cw, sillTop, cw, columnTop, true, true);
  a.breaks(gp_Pnt2d(-cw, columnTop), gp_Pnt2d(cw, columnTop));
  // The tenon in its mortise (its size is not in the model).
  const double tenon = std::min(60.0, in.sillD * 0.5), tw = std::min(45.0, cw * 0.8);
  a.timberAlong(-tw, sillTop - tenon, tw, sillTop, true, true);
  a.line(Pen::Visible, -tw, sillTop - tenon, tw, sillTop - tenon, kTimber);
  a.path(Pen::Visible, {gp_Pnt2d(-tw, sillTop), gp_Pnt2d(-tw, sillTop - tenon - 5), gp_Pnt2d(tw, sillTop - tenon - 5), gp_Pnt2d(tw, sillTop)}, false, kTimber);
  a.line(Pen::Visible, -cw, sillTop, -tw, sillTop, kHeavy), a.line(Pen::Visible, tw, sillTop, cw, sillTop, kHeavy);
  // The sill's own anchor bolt, 200 from the column's middle (docs/362: as the model's).
  const double l12 = length12 > 0 ? length12 : 250 + sillTop + 30;
  const double bolt = -200;
  hw::put(a.view, hw::anchorSide(12, l12, kJointScale), {gp_Pnt2d(bolt, -250), 0, true});
  hw::put(a.view, hw::washerSide(4.5, 40), {gp_Pnt2d(bolt, sillTop), 90});
  hw::put(a.view, hw::nutSide(12), {gp_Pnt2d(bolt, sillTop + 4.5), 90});
  // The hold-down(s).
  const double l16 = length16 > 0 ? length16 : embed + above;
  const auto holes = hw::holdDownHoles(bolts);
  for (int side = 0; side < (two ? 2 : 1); ++side) {
    const double s = side == 0 ? 1.0 : -1.0;
    hw::put(a.view, hw::anchorSide(16, l16, kJointScale), {gp_Pnt2d(s * axis, -embed), 0, side == 1});
    for (double h : holes) {
      if (side == 1) continue;  // one bolt through both
      const double grip = 2 * cw + hw::kHoldDownPlate + (two ? hw::kHoldDownPlate : 0.0) + 4.5;
      hw::put(a.view, hw::boltSide(12, grip + hw::nutHeight(12) + 6, 30, kJointScale), {gp_Pnt2d(cw + hw::kHoldDownPlate, foot + h), 180});
      const double far = -cw - (two ? hw::kHoldDownPlate : 0.0);
      hw::put(a.view, hw::washerSide(4.5, 40), {gp_Pnt2d(far, foot + h), 180});
      hw::put(a.view, hw::nutSide(12), {gp_Pnt2d(far - 4.5, foot + h), 180});
    }
    hw::put(a.view, hw::holdDownCut(bolts), {gp_Pnt2d(s * cw, foot), 0, side == 1}, false);
    hw::put(a.view, hw::anchorEdge(16, 60 + l16 - embed - foot, kJointScale), {gp_Pnt2d(s * axis, foot - 60)});
    hw::put(a.view, hw::washerSide(6, 54), {gp_Pnt2d(s * axis, foot + hw::kHoldDownBase), 90});
    hw::put(a.view, hw::nutSide(16), {gp_Pnt2d(s * axis, foot + hw::kHoldDownBase + 6), 90});
  }

  // ---- B: from the hold-down's side, cut at its anchor ----
  if (in.packing > 0) {
    const double pw = std::min(sw, in.sillW / 2) - 5;
    b.path(Pen::Visible, {gp_Pnt2d(-pw, 0), gp_Pnt2d(pw, 0), gp_Pnt2d(pw, in.packing), gp_Pnt2d(-pw, in.packing)}, true, 0.25);
  }
  b.timberAlong(-cw, sillTop, cw, columnTop, true, false);
  b.breaks(gp_Pnt2d(-cw, columnTop), gp_Pnt2d(cw, columnTop));
  b.timberEnd(-in.sillW / 2, in.packing, in.sillW / 2, sillTop);
  hw::put(b.view, hw::holdDownFront(bolts), {gp_Pnt2d(0, foot)});
  for (double h : holes) hw::put(b.view, hw::headFront(12), {gp_Pnt2d(0, foot + h), 90});
  hw::put(b.view, hw::anchorEdge(16, l16, kJointScale), {gp_Pnt2d(0, -embed)});
  hw::put(b.view, hw::washerSide(6, 54), {gp_Pnt2d(0, foot + hw::kHoldDownBase), 90});
  hw::put(b.view, hw::nutSide(16), {gp_Pnt2d(0, foot + hw::kHoldDownBase + 6), 90});

  // ---- sizes and names ----
  const double low = std::min(lowest, -embed) - 4 * kMm;
  a.dim(-200, low, 0, low, 0, -60), a.dim(0, low, axis, low, 0, -60);
  a.line(Pen::Grid, 0, low - 30, 0, columnTop + 40, kThin);
  a.words(0, columnTop + 58, "柱の芯", 2.5, 1);
  const std::vector<Sheet::Name> left{
      {gp_Pnt2d(-cw - 2.2, foot + holes.back() + 14), {"角座金 W4.5×40"}},
      {gp_Pnt2d(-cw - 4.5 - 5, foot + holes[holes.size() - 2]), {"六角ナット M12"}},
      {gp_Pnt2d(-cw * 0.45, foot + 42), {"柱 " + (in.columnKnown ? size(in.columnW, in.columnW) : std::string("（断面 未入力）"))}},
      {gp_Pnt2d(bolt + 4, sillTop + 4.5 + 5), {"六角ナット M12・角座金 W4.5×40"}},
      {gp_Pnt2d(-tw + 14, sillTop - tenon * 0.55), {"ほぞ（寸法 未入力）"}},
      {gp_Pnt2d(-half + 100, in.packing / 2), {in.packingName + " " + mm(in.packing)}},
      {gp_Pnt2d(bolt, -150), {"アンカーボルト M12", "（埋込み 250 以上）"}}};
  a.names(left, -half - 10 * kMm, false, columnTop);
  std::vector<Sheet::Name> right{{gp_Pnt2d(cw + 2, foot + holes.back() + 28), {two ? "引き寄せ金物 HD-B15×2" : "引き寄せ金物 " + part, "（同等以上）"}},
                                 {gp_Pnt2d(cw + hw::kHoldDownPlate + 4, foot + holes.back()), {"六角ボルト M12　" + std::to_string(bolts) + " 本"}},
                                 {gp_Pnt2d(axis + 5, foot + hw::kHoldDownBase + 6 + 7), {"六角ナット M16"}},
                                 {gp_Pnt2d(axis + 22, foot + hw::kHoldDownBase + 3), {"角座金 W6.0×54"}},
                                 {gp_Pnt2d(half - 90, sillTop - 30), {"土台 " + (in.sillKnown ? size(in.sillW, in.sillD) : std::string("（断面 未入力）"))}},
                                 {gp_Pnt2d(axis, -190), {"アンカーボルト M16", "（ホールダウン用）"}}};
  a.names(right, half + 10 * kMm, true, columnTop);

  const double tier = -std::max(sw, in.sillW / 2) - 6 * kMm;
  const auto rise = [&](double v0, double v1, double at, const std::string& text = {}) { b.dim(tier + 6 * kMm, v0, tier + 6 * kMm, v1, at, 0, text); };
  rise(-embed, 0, -90, "埋込み 360"), rise(0, sillTop, -90, mm(sillTop));
  double from = foot;
  for (double h : holes) rise(from, foot + h, -90), from = foot + h;
  b.dim(-sw, lowest, sw, lowest, 0, -90);
  std::vector<Sheet::Name> far{{gp_Pnt2d(28, foot + holes.back() + 22), {two ? "引き寄せ金物 HD-B15" : "引き寄せ金物 " + part}},
                               {gp_Pnt2d(6, foot + holes[0]), {"六角ボルト M12"}},
                               {gp_Pnt2d(in.sillW / 2 - 16, sillTop - 20), {"土台の小口"}},
                               {gp_Pnt2d(3, -embed + 25), {"アンカーボルト M16"}},
                               {gp_Pnt2d(cw - 14, sillTop + 15), {"土台とのすき間 30 以上（締めしろ）"}},
                               {gp_Pnt2d(sw - 12, -70), {"基礎の立上り", stem.known ? "（幅 " + mm(stem.width) + "・高さ " + mm(stem.height + drop) + "）" : "（幅・高さ 未入力）"}}};
  if (!bars.top.empty()) far.push_back({bars.topAt, {"上端主筋 " + bars.top}});
  if (!bars.vertical.empty()) far.push_back({bars.verticalAt, {"縦筋 " + bars.vertical}});
  if (!bars.web.empty()) far.push_back({bars.webAt, {"腹筋 " + bars.web}});
  if (!bars.bottom.empty()) far.push_back({bars.bottomAt, {"下端主筋 " + bars.bottom}});
  const double namesAt = std::max({sw, in.sillW / 2, stem.known ? (stem.mat ? stem.slabEnd : in.foundation.value("footing_width", 450.0) / 2) : 0.0}) + 12 * kMm;
  b.names(far, namesAt, true, columnTop);

  draw::View view;
  view.spec.kind = draw::ViewKind::Section;
  const double leftWide = 32 * kMm * 2.5 / 1.0;
  const double bAt = half + 10 * kMm + 21 * kMm * 2.5 + 230 + std::max(sw, in.sillW / 2);
  Sheet title{kMm};
  const double at = low - 150, start = -half - 10 * kMm - std::min(leftWide, wide("六角ナット M12・角座金 W4.5×40", kMm));
  title.words(0, at + 40, "A　壁の芯で切った図", 3.0, 1);
  title.words(bAt, at + 40, "B　金物の側から見た図（アンカーの芯で切る）", 3.0, 1);
  std::vector<std::string> lines{placesLine(use, "柱脚"),
                                 "部品（1 か所）：" + std::string(two ? "引き寄せ金物 2、六角ボルト M12 " : "引き寄せ金物 1、六角ボルト M12 ") + std::to_string(bolts) + "・ナット " +
                                     std::to_string(bolts) + "・角座金 W4.5×40 " + std::to_string(bolts) + "、アンカーボルト M16 " + (two ? "2" : "1") + "・ナット・角座金 W6.0×54",
                                 "土台のアンカーボルト M12 は柱の芯から 200（国交省マニュアル 図3-41）"};
  lines.push_back("アンカーボルトの埋込み（M16 は 360、M12 は 250 以上）は金物の公開の仕様。長さは" +
                  std::string(length16 > 0 ? "届く物で描いた：M16 " + mm(length16) : "未入力（公開の長さ 600〜1000 では届かない）：M16") + (length12 > 0 ? "、M12 " + mm(length12) : ""));
  if (!bars.drawn) lines.push_back("立上りの配筋：未入力（図に描いていない）");
  if (drop > 0) lines.push_back("立上りの中ほどは省略した（破断線の間）");
  if (shallow) lines.push_back("注意：立上りと底盤の丈が、M16 の埋込み 360 に足りない");
  caption(title, start, at - 60, std::to_string(number) + "　柱脚 " + use.mark + "　" + use.name + "（" + use.abbreviation + " 同等以上）", lines, true, bAt - 700);
  add(view, std::move(a), 0, 0);
  add(view, std::move(b), bAt, 0);
  add(view, std::move(title), 0, 0);
  view.calculationNotes.push_back("金物は公開されている寸法の Zマーク表示金物の形で描いた（製品は同等以上から選ぶ）。引き寄せ金物のリブ、六角ボルトの頭、ほぞの形は標準的な例。");
  if (bars.drawn)
    view.calculationNotes.push_back("立上りの鉄筋は入力の径・本数・間隔で描いた。かぶりは" + std::string(in.foundation.at("rebar").contains("cover_stem") ? "入力" : "未入力（40 mm で描いた）") +
                                    "。フックの余長と定着の長さは形だけ（未入力）。底盤の配筋は基礎の断面図による。");
  return view;
}

draw::View strapHeadFigure(const JointFigureInput& in, const JointUse& use, int number) {
  const bool screw = use.mark == "(ほ)";
  const double kMm = kHeadScale, q = kMm / 10;
  const double half = 260, cw = in.columnW / 2, deep = in.beamD, foot = 4.5 + hw::nutHeight(12);
  // The plate under the beam, the rod through it: the shortest one sold that passes the washer and the nut by 3 mm.
  const double sold = hw::strapLength(hw::kStrapPlate + deep + foot + 8), length = sold > 0 ? sold : hw::kStrapPlate + deep + foot + 12;
  const double end = deep + foot + std::min(12.0, length - hw::kStrapPlate - deep - foot), plate = end - length;  // the plate's lower end
  const double down = plate - 110;
  Sheet a{kMm}, b{kMm};
  // ---- A ----
  a.timberAlong(-half, 0, half, deep, false, true);
  a.breaks(gp_Pnt2d(-half, 0), gp_Pnt2d(-half, deep)), a.breaks(gp_Pnt2d(half, 0), gp_Pnt2d(half, deep));
  a.timberAlong(-cw, down, cw, 0, true, true);
  a.breaks(gp_Pnt2d(-cw, down), gp_Pnt2d(cw, down));
  const double tenon = std::min(60.0, deep * 0.4), tw = std::min(45.0, cw * 0.8);
  a.timberAlong(-tw, 0, tw, tenon, true, true);
  a.line(Pen::Visible, -tw, tenon, tw, tenon, kTimber);
  a.path(Pen::Visible, {gp_Pnt2d(-tw, 0), gp_Pnt2d(-tw, tenon + 5), gp_Pnt2d(tw, tenon + 5), gp_Pnt2d(tw, 0)}, false, kTimber);
  a.line(Pen::Visible, -cw, 0, -tw, 0, kHeavy), a.line(Pen::Visible, tw, 0, cw, 0, kHeavy);
  const double hole = plate + hw::kStrapHole, axis = cw + hw::kStrapAxis;
  hw::put(a.view, hw::boltSide(12, 2 * cw + 3.2 + 4.5 + hw::nutHeight(12) + 6, 30, kHeadScale), {gp_Pnt2d(cw + 3.2, hole), 180});
  hw::put(a.view, hw::washerSide(4.5, 40), {gp_Pnt2d(-cw, hole), 180});
  hw::put(a.view, hw::nutSide(12), {gp_Pnt2d(-cw - 4.5, hole), 180});
  if (screw) hw::put(a.view, hw::screwSide(50, 4.5), {gp_Pnt2d(cw + 3.2, plate + hw::kStrapScrew), 180});
  hw::put(a.view, hw::strapSide(length, kHeadScale), {gp_Pnt2d(cw, plate)});
  hw::put(a.view, hw::washerSide(4.5, 40), {gp_Pnt2d(axis, deep), 90});
  hw::put(a.view, hw::nutSide(12), {gp_Pnt2d(axis, deep + 4.5), 90});
  // ---- B ----
  const double bw = in.beamW / 2;
  b.timberAlong(-cw, down, cw, 0, true, false);
  b.breaks(gp_Pnt2d(-cw, down), gp_Pnt2d(cw, down));
  b.timberEnd(-bw, 0, bw, deep);
  hw::put(b.view, hw::strapFront(length, screw, kHeadScale), {gp_Pnt2d(0, plate)});
  hw::put(b.view, hw::headFront(12), {gp_Pnt2d(0, hole), 90});
  hw::put(b.view, hw::washerSide(4.5, 40), {gp_Pnt2d(0, deep), 90});
  hw::put(b.view, hw::nutSide(12), {gp_Pnt2d(0, deep + 4.5), 90});
  // ---- sizes and names ----
  a.line(Pen::Grid, 0, down - 30, 0, deep + 60, kThin);
  a.words(0, deep + 72, "柱の芯", 2.5, 1);
  a.dim(-cw, down, cw, down, 0, -90 * q);
  const std::string strap = screw ? "SB-F" : "SB-F2";
  std::vector<Sheet::Name> left{{gp_Pnt2d(-half + 60, deep * 0.62), {"横架材 " + (in.beamKnown ? size(in.beamW, in.beamD) : std::string("（断面 未入力）"))}},
                                {gp_Pnt2d(-tw + 14, tenon * 0.55), {"ほぞ（寸法 未入力）"}},
                                {gp_Pnt2d(-cw - 2.2, hole + 14), {"角座金 W4.5×40"}},
                                {gp_Pnt2d(-cw - 4.5 - 5, hole - 3), {"六角ナット M12"}},
                                {gp_Pnt2d(-cw * 0.45, down + 35), {"柱 " + (in.columnKnown ? size(in.columnW, in.columnW) : std::string("（断面 未入力）"))}}};
  a.names(left, -half - 10 * kMm, false, deep + 40);
  std::vector<Sheet::Name> right{{gp_Pnt2d(axis + 4, deep + 4.5 + 5), {"六角ナット M12"}},
                                 {gp_Pnt2d(axis + 15, deep + 2.2), {"角座金 W4.5×40"}},
                                 {gp_Pnt2d(axis, deep * 0.4), {"羽子板ボルト " + strap, "（同等以上）"}},
                                 {gp_Pnt2d(cw + 3.2 + 4, hole), {"六角ボルト M12"}}};
  if (screw) right.push_back({gp_Pnt2d(cw + 3.2 + 1.5, plate + hw::kStrapScrew), {"スクリューくぎ ZS50"}});
  a.names(right, half + 10 * kMm, true, deep + 40);
  const double edge = -std::max(bw, cw);
  b.dim(edge, 0, edge, deep, -90 * q, 0), b.dim(edge, plate, edge, 0, -90 * q, 0);
  if (screw) b.dim(edge, plate, edge, plate + hw::kStrapHole, -45 * q, 0), b.dim(edge, plate + hw::kStrapHole, edge, plate + hw::kStrapScrew, -45 * q, 0);
  std::vector<Sheet::Name> far{{gp_Pnt2d(bw - 18, deep - 30), {"横架材の小口"}},
                               {gp_Pnt2d(0, deep * 0.35), {"羽子板ボルト " + strap, "（板 3.2×40）"}},
                               {gp_Pnt2d(6, hole), {"六角ボルト M12"}}};
  if (screw) far.push_back({gp_Pnt2d(1.5, plate + hw::kStrapScrew), {"スクリューくぎ ZS50"}});
  b.names(far, std::max(bw, cw) + 12 * kMm, true, deep + 40);

  draw::View view;
  view.spec.kind = draw::ViewKind::Section;
  const double bAt = half + 10 * kMm + 21 * kMm * 2.5 + 230 * q + std::max(bw, cw);
  Sheet title{kMm};
  const double at = down - 230 * q;
  title.words(0, at + 40 * q, "A　壁の芯で切った図", 3.0, 1);
  title.words(bAt, at + 40 * q, "B　金物の側から見た図（ボルトの芯で切る）", 3.0, 1);
  std::vector<std::string> lines{placesLine(use, "柱頭"), "部品（1 か所）：羽子板ボルト 1、六角ボルト M12 1・ナット 2・角座金 W4.5×40 2" + std::string(screw ? "、スクリューくぎ ZS50 1" : "")};
  lines.push_back(sold > 0 ? "羽子板ボルトの長さは横架材の丈から：" + mm(sold) + " で描いた（公開の長さ 280〜430 のうち届く物）"
                           : "羽子板ボルトの長さ：公開の長さ 280〜430 では横架材の丈 " + mm(deep) + " に届かない。長さ・座掘りは未入力");
  caption(title, -half - 10 * kMm - wide("横架材 120×240（断面 未入力）", kMm), at - 60 * q,
          std::to_string(number) + "　柱頭 " + use.mark + "　" + use.name + "（" + strap + " 同等以上）", lines, false, bAt - 500 * q);
  add(view, std::move(a), 0, 0);
  add(view, std::move(b), bAt, 0);
  add(view, std::move(title), 0, 0);
  view.calculationNotes.push_back("金物は公開されている寸法の Zマーク表示金物の形で描いた（製品は同等以上から選ぶ）。六角ボルトの頭、くぎの太さ、ほぞの形は標準的な例。");
  return view;
}
}  // namespace sbr::doc
