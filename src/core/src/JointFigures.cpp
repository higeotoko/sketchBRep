#include "JointFigures.h"

#include "PlainFraming.h"  // lane plainframe1

#include <algorithm>
#include <cctype>
#include <cmath>
#include <numeric>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <utility>

#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "MaterialMark.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/draw/HardwareShapes.h"
#include "sbr/draw/RebarShapes.h"

namespace sbr::doc {
namespace {
namespace hw = draw::hardware;
using draw::Item;
using draw::Pen;
using json = nlohmann::json;
using Points = std::vector<gp_Pnt2d>;
constexpr double kPi = 3.14159265358979323846;
// Lane jointsheet1: a millimetre on the paper in the drawing's, of the sheets being drawn: 10, or a smaller scale's (JointFigureInput::paper).
// All the spaces between words and lines go by it.
thread_local double onPaper = kJointScale;
struct OnPaper {
  double was = onPaper;
  explicit OnPaper(double scale) { onPaper = scale; }
  ~OnPaper() { onPaper = was; }
  OnPaper(const OnPaper&) = delete;
  OnPaper& operator=(const OnPaper&) = delete;
};
constexpr double kHeavy = 0.5, kTimber = 0.35, kThin = draw::kMarkWidth, kGrain = 0.09;

std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.0f", v);
  return text;
}
std::string sizeText(double v) {  // 92.5, 200
  char text[32];
  std::snprintf(text, sizeof text, "%g", std::round(v * 10) / 10);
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
  double kMm = onPaper;  // a millimetre on the paper, in the drawing's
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
  // A centre line (一点鎖線), drawn as lines: the sheet's own legend then has no row for it, the figures' key has.
  void centre(const gp_Pnt2d& a, const gp_Pnt2d& b) {
    const double length = a.Distance(b);
    if (length < 1) return;
    const gp_Vec2d t = gp_Vec2d(a, b) / length;
    for (double at = 0; at < length; at += 9.6 * kMm)
      for (const auto& [from, to] : {std::pair{0.0, 7.0}, {7.9, 8.7}})
        if (at + from * kMm < length) {
          const gp_Pnt2d p = a.Translated(t * (at + from * kMm)), q = a.Translated(t * std::min(length, at + to * kMm));
          line(Pen::Text, p.X(), p.Y(), q.X(), q.Y(), kThin);
        }
  }
  // A line behind what is seen.
  void dashes(const gp_Pnt2d& a, const gp_Pnt2d& b) {
    const double length = a.Distance(b);
    if (length < 1) return;
    const gp_Vec2d t = gp_Vec2d(a, b) / length;
    for (double at = 0; at < length; at += 2.4 * kMm) {
      const gp_Pnt2d p = a.Translated(t * at), q = a.Translated(t * std::min(length, at + 1.5 * kMm));
      line(Pen::Text, p.X(), p.Y(), q.X(), q.Y(), kThin);
    }
  }
  // A break line from a to b: the member goes on.
  void breaks(const gp_Pnt2d& a, const gp_Pnt2d& b) {
    if (Points p = draw::breakLineOf(a, b, kMm); !p.empty()) path(Pen::Text, std::move(p), false, kThin);
  }
  // A material's mark where it is cut, as every other sheet has it (MaterialMark.h).
  void mark(const Points& loop, draw::MarkOf material, double width = 0) {
    for (Item& i : draw::markItems(draw::materialMark({loop}, material, kMm), width)) view.items.push_back(std::move(i));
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
    const Points loop{gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)};
    hw::hide(view, loop);
    path(Pen::Visible, loop, true, kHeavy);
    mark(loop, draw::MarkOf::Timber);
  }
  // Concrete cut (its outline is the caller's). `bars`: bars are drawn in it, the marks a little thinner.
  void concrete(const Points& loop, bool bars = false) { mark(loop, draw::MarkOf::Concrete, bars ? draw::kMarkWidthOverBars : 0); }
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
    const double elbow = column - sign * 6.5 * kMm;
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
// Drawn with RebarShapes, as the foundation's sections are: a bar as wide as its name's number, with its ribs.
void barAlong(Sheet& s, const Points& axis, double d) {
  draw::BarPath path;
  path.dia = d;
  path.points = axis;  // (its bends are in the points)
  const draw::BarShape bar = draw::barFromSide(path, true);
  if (bar.outline.size() < 3) return;
  hw::hide(s.view, bar.outline);
  s.path(Pen::Visible, bar.outline, true, 0.18);
  for (const auto& [a, b] : bar.ribs) s.line(Pen::Visible, a.X(), a.Y(), b.X(), b.Y(), 0.08);
}
void barEnd(Sheet& s, const gp_Pnt2d& at, double d) {
  Item i;
  i.kind = Item::Kind::Fill;
  i.pen = Pen::Visible;
  i.points = draw::barCut(at, d).outline;
  hw::hide(s.view, i.points);
  s.view.items.push_back(std::move(i));
}
struct StemBars {
  bool drawn = false;
  std::string top, web, vertical, bottom;
  gp_Pnt2d topAt, webAt, verticalAt, bottomAt;  // on the section
};
// `a`: along the wall from u = -half to half; `b`: across it. The stem's top at v = 0, the concrete's bottom at `under`.
// `from`: where the wall ends (its face); else it goes on both ways.
StemBars stemBars(Sheet& a, Sheet& b, const json& in, double half, double under, bool deeper, std::optional<double> from = {}) {
  StemBars out;
  const json r = in.is_object() ? in.value("rebar", json()) : json();
  if (!r.is_object()) return out;
  const auto bar = [&](const char* key) -> std::optional<double> {
    if (!r.contains(key) || !r.at(key).is_object()) return std::nullopt;
    const auto parsed = parseRebarBar(r.at(key).value("bar", std::string()));
    return parsed ? std::optional<double>(std::round(parsed->dia)) : std::nullopt;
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
  const double left = from ? *from + cover : -half;
  const double d = up.value_or(10), loop = 1.5 * d;  // the bend's inside radius: 3d across (公共建築工事標準仕様書 表5.3.1, D16 以下)
  const double x0 = -(sw / 2 - cover) + d / 2;         // the upright, its outside at the cover (off the anchor bolts)
  const double cu = x0 + d / 2 + loop;                 // the hook's middle
  const bool hook = up && r.at("vertical").value("hook", false);
  const double crown = -cover - loop - d;              // the hook's middle height
  const auto inside = [&](double bigger, double want) { return std::clamp(want, x0 + d / 2 + bigger / 2, cu + loop - bigger / 2); };
  if (up) {
    const double pitch = r.at("vertical").value("pitch", 300.0), bottom = under + base + d / 2;
    const double hi = hook ? -cover - d / 2 : -cover;
    for (double u = pitch / 2 - pitch * std::ceil(half / pitch); u < half - d; u += pitch)
      if (u > left + d) barAlong(a, {gp_Pnt2d(u, deeper ? under : bottom), gp_Pnt2d(u, hi)}, d);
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
    barAlong(a, {gp_Pnt2d(left, v), gp_Pnt2d(half, v)}, *top);
    barEnd(b, gp_Pnt2d(u, v), *top);
    out.top = named("top"), out.topAt = gp_Pnt2d(u, v);
  }
  if (web) {
    const double u = x0 + d / 2 + *web / 2, v = -in.value("stem_height", 400.0) / 2;
    barAlong(a, {gp_Pnt2d(left, v), gp_Pnt2d(half, v)}, *web);
    barEnd(b, gp_Pnt2d(u, v), *web);
    out.web = named("web"), out.webAt = gp_Pnt2d(u, v);
  }
  if (low && !deeper) {
    const double v = under + base + d + *low / 2 , u = x0 + d / 2 + *low / 2 + d;
    barAlong(a, {gp_Pnt2d(left, v), gp_Pnt2d(half, v)}, *low);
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
  to.leftOutWords.insert(to.leftOutWords.end(), from.view.leftOutWords.begin(), from.view.leftOutWords.end());
}

// Lane plainframe1 (9): a splice whose shape is not chosen is drawn as the usual one (docs/406 その42), not as an upright line;
// that it is not chosen is for the check.
constexpr const char* kUsualSplice = "腰掛け鎌継ぎ";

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

// ---- figures on a sheet ----------------------------------------------------------------------------------------------
struct Figure {
  Sheet s;
  std::string title;                 // without its number
  std::vector<std::string> lines;
  bool concrete = false, barsOpen = false;  // barsOpen: there is a foundation, its bars are not given
  double u0 = 0, v0 = 0, u1 = 0, v1 = 0;  // what it covers, its title in it
  gp_Pnt2d head;                     // where the title goes
  double openU = 0, openV = 0;       // its words beside it: from so far right and so far down there is room for another (0: none)
};
bool barsOpen(const JointFigureInput& in) { return in.foundation.is_object() && !foundationBarsGiven(in.foundation); }
void reach(const draw::View& view, double kMm, double& u0, double& v0, double& u1, double& v1) {
  u0 = v0 = 1e300, u1 = v1 = -1e300;
  const auto at = [&](double u, double v) { u0 = std::min(u0, u), u1 = std::max(u1, u), v0 = std::min(v0, v), v1 = std::max(v1, v); };
  for (const Item& i : view.items) {
    if (i.kind == Item::Kind::Text) {
      const double w = wide(i.text, kMm) * i.height / 2.5, u = i.points[0].X() - w * i.hAlign / 2;
      at(u, i.points[0].Y() - i.height * kMm * 0.7), at(u + w, i.points[0].Y() + i.height * kMm * 0.7);
    } else if (i.kind == Item::Kind::Arc) {
      at(i.centre.X() - i.radius, i.centre.Y() - i.radius), at(i.centre.X() + i.radius, i.centre.Y() + i.radius);
    } else {
      for (const gp_Pnt2d& p : i.points) at(p.X(), p.Y());
    }
  }
  for (const auto& d : view.dimensions)
    for (const gp_Pnt2d& p : {d.a, d.b}) at(p.X() + d.offset.X() * 1.4, p.Y() + d.offset.Y() * 1.4);
}
// Words broken where a line is full (at a mark where there is one near).
std::vector<std::string> wrapped(const std::string& s, double width, double kMm) {
  std::vector<std::string> out;
  std::string line, tail;  // the tail: since the last place to break at
  double w = 0;
  for (std::size_t i = 0; i < s.size();) {
    const auto c = static_cast<unsigned char>(s[i]);
    const std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    const std::string one = s.substr(i, n);
    i += n;
    line += one, tail += one;
    w = wide(line, kMm);
    if (one == "、" || one == "。" || one == "　" || one == "：") tail.clear();
    const std::string next = s.substr(i, 3);  // never first on a line
    if (w > width && i < s.size() && next != "）" && next != "、" && next != "。" && next != "・" && s[i] != ')') {
      if (tail.size() < line.size() && wide(tail, kMm) < width * 0.4) {
        out.push_back(line.substr(0, line.size() - tail.size()));
        line = tail;
      } else {
        const bool opens = one == "（" && line.size() > 3;  // nor an opening one last
        if (opens) line.resize(line.size() - 3);
        std::string kept;  // lane jointsheet1: nor a number or a size in two (「120×12」, 「0 が 1 か所」)
        const auto inWord = [](unsigned char b) { return std::isalnum(b) != 0 || b == '.' || b == ',' || b == '-' || b == 0xC3 || b == 0x97; };
        if (!opens && inWord(static_cast<unsigned char>(s[i]))) {
          std::size_t from = line.size();
          while (from > 0 && inWord(static_cast<unsigned char>(line[from - 1])) && !(line[from - 1] == static_cast<char>(0x97) && (from < 2 || line[from - 2] != static_cast<char>(0xC3)))) --from;
          if (from > line.size() / 2) kept = line.substr(from), line.resize(from);
        }
        out.push_back(line), line = opens ? one : kept;
      }
      tail = line;
    }
  }
  if (!line.empty()) out.push_back(line);
  return out;
}
// The title and its lines under all that is drawn; the figure's size. `beside`: the lines on its right instead (a tall figure on a low sheet).
void finish(Figure& f, double least = 0, bool beside = false) {
  const double kMm = f.s.kMm;
  double u0, v0, u1, v1;
  reach(f.s.view, kMm, u0, v0, u1, v1);
  const double width = std::max({u1 - u0, least, 78 * kMm});
  f.head = gp_Pnt2d(u0, v0 - 5.5 * kMm);
  double at = beside ? v1 - 3 * kMm : f.head.Y() - 6.0 * kMm;
  const double from = beside ? u1 + 8 * kMm : u0, room = beside ? std::clamp(kJointSheetWide / kJointScale - (from - u0) / kMm, 60.0, 110.0) * kMm : width;
  std::vector<std::string> lines, left;  // lane plainframe1 (10)
  for (const std::string& l : f.lines)
    if (std::string words = draw::detail::paperWords(l, left); !words.empty()) lines.push_back(std::move(words));
  for (const std::string& l : left) f.s.view.leftOutWords.push_back(f.title + "：" + l);
  f.lines = std::move(lines);
  for (const std::string& l : f.lines)
    for (const std::string& part : wrapped(l, room, kMm)) f.s.words(from, at, part), at -= 4.2 * kMm;
  reach(f.s.view, kMm, f.u0, f.v0, f.u1, f.v1);
  f.v0 = std::min(f.v0, f.head.Y() - 3 * kMm);
  if (beside) f.openU = from - f.u0, f.openV = f.v1 - at + 5 * kMm;
  f.u1 = std::max(f.u1, f.u0 + (wide(f.title, kMm) + 12 * kMm) * 3.5 / 2.5);
}
// How far down a second view goes under the first: `down`, at a smaller scale than 1:10 as far as their words need.
double under(const Sheet& s, const Sheet& below, double down) {
  if (onPaper <= kJointScale) return down;
  double u0, v0, u1, v1, bu0, bv0, bu1, bv1;
  reach(s.view, onPaper, u0, v0, u1, v1), reach(below.view, onPaper, bu0, bv0, bu1, bv1);
  return std::min(down, v0 - 3 * onPaper - bv1);
}
// A part of a sheet drawn at a larger scale beside it (1:5 on a 1:10: twice), its (0, 0) at `at`.
void enlarge(Sheet& to, Sheet&& from, const gp_Pnt2d& at) {
  const double by = to.kMm / from.kMm;
  for (Item& i : from.view.items) {
    for (gp_Pnt2d& p : i.points) p.SetCoord(p.X() * by, p.Y() * by);
    i.centre.SetCoord(i.centre.X() * by, i.centre.Y() * by);
    i.radius *= by;
  }
  for (auto& d : from.view.dimensions) {
    d.a.SetCoord(d.a.X() * by, d.a.Y() * by), d.b.SetCoord(d.b.X() * by, d.b.Y() * by);
    d.offset *= by;
  }
  add(to.view, std::move(from), at.X(), at.Y());
}

// The one key of a sheet: what its lines and hatching are.
void key(Sheet& s, double u, double v, bool concrete, bool barsOpen, const char* centre) {
  const double kMm = s.kMm;
  double k = u;
  const auto box = [&] {
    return Points{gp_Pnt2d(k, v - 2.2 * kMm), gp_Pnt2d(k + 8 * kMm, v - 2.2 * kMm), gp_Pnt2d(k + 8 * kMm, v + 2.2 * kMm), gp_Pnt2d(k, v + 2.2 * kMm)};
  };
  const auto name = [&](const std::string& words, double after) { s.words(k + after * kMm, v, words), k += (after + 7) * kMm + wide(words, kMm); };
  s.words(k, v, "凡例"), k += 9 * kMm;
  s.centre(gp_Pnt2d(k, v), gp_Pnt2d(k + 14 * kMm, v)), name(centre, 15.5);
  s.path(Pen::Visible, box(), true, kHeavy);
  s.mark(box(), draw::MarkOf::Timber);
  name("木の小口（切り口）", 9.5);
  s.line(Pen::Visible, k, v - 2.2 * kMm, k + 8 * kMm, v - 2.2 * kMm, kTimber), s.line(Pen::Visible, k, v + 2.2 * kMm, k + 8 * kMm, v + 2.2 * kMm, kTimber);
  for (double g : {-1.1, 0.0, 1.1}) s.line(Pen::Visible, k, v + g * kMm, k + 8 * kMm, v + g * kMm, kGrain);
  name("木（木目の向き）", 9.5);
  if (concrete) {
    s.concrete(box()), s.path(Pen::Visible, box(), true, kTimber);
    name(barsOpen ? draw::markName(draw::MarkOf::OpenConcrete) : "コンクリートの切り口", 9.5);
  }
  s.breaks(gp_Pnt2d(k + 3 * kMm, v - 2.6 * kMm), gp_Pnt2d(k + 3 * kMm, v + 2.6 * kMm));
  name("この先も続く（破断線）", 6);
}

// Figures one after another where the sheet still has room, from its top left: a tall one and small ones beside and under each other.
constexpr double gapU = 9, gapV = 7, keyV = 11;  // mm on the paper
struct Free {
  double x, y, w, h;  // y: down from the top
};
struct Page {
  std::vector<Free> free;
  struct At {
    std::size_t figure;
    double x, y;
  };
  std::vector<At> at;
};
std::vector<Page> packed(const std::vector<Figure>& figures, const std::vector<std::size_t>& order, double firstTall, double tall) {
  const double kMm = onPaper;
  std::vector<Page> pages;
  for (const std::size_t n : order) {
    const double w = figures[n].u1 - figures[n].u0 + gapU * kMm, h = figures[n].v1 - figures[n].v0 + gapV * kMm;
    bool placed = false;
    for (std::size_t p = 0; !placed; ++p) {
      if (p == pages.size()) pages.emplace_back().free.push_back({0, 0, kJointSheetWide * kMm / kJointScale + gapU * kMm, (p == 0 ? firstTall : tall) - keyV * kMm + gapV * kMm});
      Page& page = pages[p];
      const Free* best = nullptr;
      for (const Free& f : page.free)
        if (w <= f.w + 1e-6 && h <= f.h + 1e-6 && (!best || f.y < best->y - 1 || (f.y < best->y + 1 && f.x < best->x))) best = &f;
      if (!best && !page.at.empty()) continue;  // (one larger than a sheet is put alone on one: the sheet's scale then gives way)
      const double x = best ? best->x : 0, y = best ? best->y : 0;
      page.at.push_back({n, x, y});
      std::vector<Free> left;
      if (const Figure& f = figures[n]; best && f.openU > 0) left.push_back({x + f.openU, y + f.openV, best->x + best->w - x - f.openU, best->y + best->h - y - f.openV});
      for (const Free& f : page.free) {
        if (x >= f.x + f.w || x + w <= f.x || y >= f.y + f.h || y + h <= f.y) {
          left.push_back(f);
          continue;
        }
        if (x > f.x) left.push_back({f.x, f.y, x - f.x, f.h});
        if (x + w < f.x + f.w) left.push_back({x + w, f.y, f.x + f.w - x - w, f.h});
        if (y > f.y) left.push_back({f.x, f.y, f.w, y - f.y});
        if (y + h < f.y + f.h) left.push_back({f.x, y + h, f.w, f.y + f.h - y - h});
      }
      page.free = std::move(left);
      placed = true;
    }
  }
  return pages;
}

std::vector<draw::View> laidOut(std::vector<Figure> figures, int& number, double firstTall, double tall, const char* centre = "柱の芯") {
  const double kMm = onPaper;
  firstTall *= kMm / kJointScale, tall *= kMm / kJointScale;
  std::vector<std::size_t> order(figures.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  std::vector<Page> pages = packed(figures, order, firstTall, tall);
  // In the order given, unless another one saves a sheet: the first figure stays first, the others tried in some other orders (the
  // same ones each time).
  std::vector<std::size_t> kept = order;
  unsigned seed = 1;
  for (int turn = 0; turn < 400 && pages.size() > 1 && order.size() > 2; ++turn) {
    for (std::size_t k = order.size() - 1; k > 1; --k) seed = seed * 1103515245u + 12345u, std::swap(order[k], order[1 + (seed >> 16) % k]);
    std::vector<Page> other = packed(figures, order, firstTall, tall);
    if (other.size() < pages.size()) pages = std::move(other), kept = order;
  }
  // A last sheet with a figure or two alone: the sheets filled less, as many of them (a figure higher than that has its sheet alone).
  for (double part = 0.5; part < 0.99 && pages.size() > 1 && pages.back().at.size() < 3; part += 0.05) {
    std::vector<Page> other = packed(figures, kept, firstTall * part, tall * part);
    if (other.size() == pages.size() && other.back().at.size() > pages.back().at.size()) {
      pages = std::move(other);
      break;
    }
  }
  std::vector<draw::View> out;
  for (Page& page : pages) {
    // Numbered as read: along a row, then the next.
    std::stable_sort(page.at.begin(), page.at.end(), [](const Page::At& a, const Page::At& b) { return a.y < b.y; });
    for (auto row = page.at.begin(); row != page.at.end();) {
      const auto end = std::find_if(row, page.at.end(), [&](const Page::At& a) { return a.y > row->y + 25 * kMm; });
      std::stable_sort(row, end, [](const Page::At& a, const Page::At& b) { return a.x < b.x; });
      row = end;
    }
    draw::View view;
    view.spec.kind = draw::ViewKind::Section;
    view.spec.paperScale = onPaper;
    double low = 0;
    bool concrete = false, barsOpen = false;
    for (const auto& at : page.at) {
      Figure& f = figures[at.figure];
      concrete = concrete || f.concrete, barsOpen = barsOpen || (f.concrete && f.barsOpen);
      f.s.words(f.head.X(), f.head.Y(), std::to_string(number++) + "　" + f.title, 3.5);
      low = std::min(low, -at.y - (f.v1 - f.v0));
      add(view, std::move(f.s), at.x - f.u0, -at.y - f.v1);
    }
    Sheet legend;
    key(legend, 0, low - 7 * kMm, concrete, barsOpen, centre);
    add(view, std::move(legend), 0, 0);
    out.push_back(std::move(view));
  }
  return out;
}

std::string timber(const char* name, bool known, double w, double d) { return std::string(name) + " " + (known ? size(w, d) : std::string("（断面 未入力）")); }

// 「1階柱脚：X1・Y1、X4・Y1（2 か所）」; many: how many alone, the plan has their places.
std::string placesLine(const char* what, const std::vector<std::string>& places) {
  const std::string count = std::to_string(places.size()) + " か所";
  if (places.size() > 6) return std::string(what) + "：" + count;
  std::string s;
  for (std::size_t k = 0; k < places.size();) {  // (the same words, of columns with no place of their own, once)
    std::size_t n = 1;
    while (k + n < places.size() && places[k + n] == places[k]) ++n;
    s += (s.empty() ? "" : "、") + places[k] + (n > 1 ? " " + std::to_string(n) : std::string());
    k += n;
  }
  return std::string(what) + "：" + s + "（" + count + "）";
}
std::vector<std::string> placesLines(const JointUse& use) {
  std::vector<std::string> out;
  std::string many;
  for (const auto& [what, places] : {std::pair{"柱脚（土台）", &use.feet}, {"柱頭", &use.heads}, {"上の階の柱脚", &use.upperFeet}}) {
    if (places->empty()) continue;
    if (places->size() > 6) many += (many.empty() ? "" : "、") + placesLine(what, *places);
    else out.push_back(placesLine(what, *places));
  }
  if (!many.empty()) out.insert(out.begin(), many + "（位置は柱頭柱脚金物算定平面図の " + use.mark + "）");
  return out;
}

// The method, and the product when one is given (set_joint_products): the figure is the Zマーク's shape all the same.
std::string methodLine(const JointUse& use) {
  return use.name + "（同等以上）" + (use.product.empty() ? std::string() : "。製品（入力）：" + use.product + "（図は Zマーク表示金物の形。寸法・ボルトは製品の図による）");
}

enum class Way { None, Clamp, Dowel, Corner, Tee, Gable, Strap, Strip, HoldDown };
Way wayOf(const JointUse& use, bool both) {
  const auto given = [&](const char* s) { return use.product.find(s) != std::string::npos; };
  if (use.mark == "(い)") return Way::Clamp;
  if (use.mark == "(ろ)") return given("込み栓") || given("込栓") ? Way::Dowel : Way::Corner;
  if (use.mark == "(は)") return given("CP-T") || given("CP・T") || given("CP･T") ? Way::Tee : Way::Gable;
  if (strapMark(use.mark)) return both && (given("短ざく") || given("短冊")) ? Way::Strip : Way::Strap;
  return holdDownBolts(use.mark) > 0 ? Way::HoldDown : Way::None;
}
std::string usedPart(Way way, const JointUse& use) {
  switch (way) {
    case Way::Clamp: return "かすがい C120";
    case Way::Dowel: return "長ほぞ差し込み栓";
    case Way::Corner: return "かど金物 CP-L";
    case Way::Tee: return "かど金物 CP-T";
    case Way::Gable: return "山形プレート VP";
    case Way::Strap: return use.mark == "(ほ)" ? "羽子板ボルト SB-F" : "羽子板ボルト SB-F2";
    case Way::Strip: return "短ざく金物 S";
    case Way::HoldDown: return "引き寄せ金物 " + std::string(use.mark == "(ぬ)" ? "HD-B15×2" : use.abbreviation);
    default: return "金物 未決定";
  }
}

// The anchor bolt of a hold-down: its washer, what is written of it.
struct HoldAnchor {
  double thick = 6, wide = 54;
  std::string name, washer;
};
HoldAnchor holdAnchor(const AnchorSpec& a) {
  HoldAnchor h;
  h.name = "M" + mm(a.holdDia);
  if (a.holdDia == 12) h.thick = 4.5, h.wide = 40, h.washer = "角座金 W4.5×40";
  else if (a.holdDia == 16) h.washer = "角座金 W6.0×54";
  else h.thick = 9, h.wide = 80, h.washer = "角座金（寸法 未入力）";
  return h;
}

// A column's end in its member: the tenon in its mortise, upwards or downwards from the joint. Its size is not in the model:
// the usual one, said as an example (短ほぞ 45 to 60 long, 長ほぞ 90, 30 thick, 85 wide; docs/lanes/jointdraw1.md 3).
constexpr double kTenonHalf = 42.5, kLongTenon = 90;
// Lane stdspec3: as given (WoodJoints.h) when it is, kept within the timber.
double tenonOf(const JointFigureInput& in, double depth) {
  const auto given = in.wood.number("post_tenon");
  return given ? std::min(*given, std::max(10.0, depth - 10)) : std::clamp(depth * 0.4, 45.0, 60.0);
}
double longTenonOf(const JointFigureInput& in) { return in.wood.number("post_long_tenon").value_or(kLongTenon); }
bool usualTenon(double cw) { return cw >= 50; }  // cw: half the column (105 and 120: 85 is within them)
double tenonHalf(const JointFigureInput& in, double cw) {
  if (const auto given = in.wood.number("post_tenon_width")) return std::min(*given / 2, cw);
  return usualTenon(cw) ? kTenonHalf : cw * 0.8;
}
std::vector<std::string> tenonWords(const JointFigureInput& in, double cw, const char* kind) {
  const std::string thick = in.wood.words("post_tenon_thickness"), wide = in.wood.words("post_tenon_width");
  if (thick.empty() && wide.empty()) {
    if (!usualTenon(cw)) return {std::string(kind) + "（寸法 未入力）"};
    return {std::string(kind) + " 30×85", "（標準の例）"};
  }
  const std::string size = std::string(kind) + " " + (thick.empty() ? "30" : thick) + "×" + (wide.empty() ? usualTenon(cw) ? "85" : "未入力" : wide);
  if (!thick.empty() && !wide.empty()) return {size};
  return {size, thick.empty() ? "（厚さは標準の例）" : usualTenon(cw) ? "（幅は標準の例）" : "（幅は 未入力）"};
}
// What was given and does not go in as it is.
void tenonWarnings(const JointFigureInput& in, double cw, double depth, bool longOne, std::vector<std::string>& lines) {
  if (const auto wide = in.wood.number("post_tenon_width"); wide && *wide > 2 * cw + 1e-6) lines.push_back("注意：ほぞの幅 " + mm(*wide) + " は、柱の幅 " + mm(2 * cw) + " より広い");
  if (const auto deep = in.wood.number(longOne ? "post_long_tenon" : "post_tenon"); deep && *deep > depth + 1e-6)
    lines.push_back("注意：" + std::string(longOne ? "長ほぞ" : "短ほぞ") + "の長さ " + mm(*deep) + " は、この納まりに入らない（" + mm(depth) + " まで）");
}
void tenon(Sheet& s, const JointFigureInput& in, double cw, double joint, double deep, bool up, bool cut) {
  const double tw = tenonHalf(in, cw), d = up ? 1.0 : -1.0, end = joint + d * deep;
  if (!cut) {  // behind the member's face
    for (const auto& [a, b] : {std::pair{gp_Pnt2d(-tw, joint), gp_Pnt2d(-tw, end)}, {gp_Pnt2d(-tw, end), gp_Pnt2d(tw, end)}, {gp_Pnt2d(tw, end), gp_Pnt2d(tw, joint)}})
      s.dashes(a, b);
    return;
  }
  s.timberAlong(-tw, std::min(joint, end), tw, std::max(joint, end), true, true);
  s.line(Pen::Visible, -tw, end, tw, end, kTimber);
  s.path(Pen::Visible, {gp_Pnt2d(-tw, joint), gp_Pnt2d(-tw, end + d * 5), gp_Pnt2d(tw, end + d * 5), gp_Pnt2d(tw, joint)}, false, kTimber);
  s.line(Pen::Visible, -cw, joint, -tw, joint, kHeavy), s.line(Pen::Visible, tw, joint, cw, joint, kHeavy);
}
// Lane anchorseat1: the hole in the sill's top the bolt's washer and nut are in, behind the sill's face.
void recess(Sheet& s, const doc::AnchorSpec& spec, double at, double top, double seat) {
  const double wide = spec.washerWide / 2 + 5;
  s.dashes(gp_Pnt2d(at - wide, top), gp_Pnt2d(at - wide, seat)), s.dashes(gp_Pnt2d(at - wide, seat), gp_Pnt2d(at + wide, seat)), s.dashes(gp_Pnt2d(at + wide, seat), gp_Pnt2d(at + wide, top));
}
void packs(Sheet& s, const JointFigureInput& in, const std::vector<double>& at) {
  if (in.packing <= 0) return;
  for (double u : at) {
    s.path(Pen::Visible, {gp_Pnt2d(u, 0), gp_Pnt2d(u + 120, 0), gp_Pnt2d(u + 120, in.packing), gp_Pnt2d(u, in.packing)}, true, 0.25);
    for (double k = 15; k < 120; k += 15) s.line(Pen::Visible, u + k, 0, u + k, in.packing, kGrain);
  }
}
// The stem's top alone, from u0 to u1, broken off `deep` under it.
void stemTop(Sheet& s, double u0, double u1, double deep, bool ends = false) {  // ends: at u0

  s.concrete({gp_Pnt2d(u0, -deep), gp_Pnt2d(u1, -deep), gp_Pnt2d(u1, 0), gp_Pnt2d(u0, 0)});
  s.line(Pen::Visible, u0, 0, u1, 0, kHeavy);
  if (ends) s.line(Pen::Visible, u0, -deep, u0, 0, kHeavy);
  else s.breaks(gp_Pnt2d(u0, -deep), gp_Pnt2d(u0, 0));
  s.breaks(gp_Pnt2d(u1, -deep), gp_Pnt2d(u1, 0)), s.breaks(gp_Pnt2d(u0, -deep), gp_Pnt2d(u1, -deep));
}

// ---- a hold-down at a column's foot on the sill --------------------------------------------------------------------------
// `full`: the whole anchor in the foundation and the second view from the metal's side; else the metal alone, the rest as the full one.
// `drop`: so much of a deep stem left out under the anchor; `cut`: broken off there, with no base (a long metal on a low sheet).
Figure holdDownFoot(const JointFigureInput& in, const JointUse& use, bool full, double drop = 0, bool cut = false, const std::vector<std::string>& sizes = {}, bool beside = false) {
  const double kMm = onPaper;
  const int bolts = std::max(2, holdDownBolts(use.mark));
  const bool two = use.mark == "(ぬ)";
  const std::string part = two ? "HD-B15" : use.abbreviation;
  const AnchorSpec& spec = in.anchor;
  const HoldAnchor bolt16 = holdAnchor(spec);
  const double dia = spec.holdDia;
  const double half = 290, cw = in.columnW / 2, bolt = in.footBolt, sillTop = in.packing + in.sillD, gap = 30;
  const double foot = sillTop + gap, axis = spec.holdOffset > 0 ? spec.holdOffset : cw + hw::kHoldDownAnchor, columnTop = foot + hw::holdDownLength(bolts) + 70;
  const double embed = spec.holdEmbed > 0 ? spec.holdEmbed : hw::anchorEmbedment(16);
  const double above = foot + hw::kHoldDownBase + bolt16.thick + hw::nutHeight(dia) + 8;
  const double length16 = hw::anchorLength(dia, embed + above);
  const doc::AnchorRod rod12 = doc::sillAnchorRod(spec, sillTop, 12, in.boltsSunk);
  const double length12 = rod12.sold ? rod12.length : 0;
  const StemShape stem = stemOf(in.foundation, embed + 140, drop), wholeStem = stemOf(in.foundation, embed + 140);
  const bool based = stem.known && !cut;
  const bool shallow = stem.known && wholeStem.under > -embed - 10.0;  // the anchor would come out of the concrete

  Figure f;
  // ---- A: cut at the wall's middle ----
  Sheet &a = f.s, b{kMm};
  const double lowest = !full ? -150.0 : based ? stem.under : -std::max(embed, spec.sillEmbed) - (cut ? 70 : 140);
  f.concrete = true, f.barsOpen = barsOpen(in);
  StemBars bars;
  const double sw = stem.width / 2;
  // Lane structfix1: at a corner the stem and the sill end at the column: nothing is drawn, nor stands, beyond them.
  const bool ends = in.footEnds, both = two && !ends;  // both: the two metals in this plane
  const double left = ends ? -sw : -half, sillLeft = ends ? -in.sillW / 2 : -half;
  if (!full) {
    stemTop(a, left, half, 150, ends);
  } else {
    a.concrete({gp_Pnt2d(left, lowest), gp_Pnt2d(half, lowest), gp_Pnt2d(half, 0), gp_Pnt2d(left, 0)}, true);
    a.line(Pen::Visible, left, 0, half, 0, kHeavy);
    if (based) a.line(Pen::Visible, left, lowest, half, lowest, kHeavy);
    // B's concrete before the bars.
    Points across = stem.section;
    if (!based) across = {gp_Pnt2d(-sw, 0), gp_Pnt2d(-sw, lowest), gp_Pnt2d(sw, lowest), gp_Pnt2d(sw, 0)};
    b.concrete(across, true);
    for (std::size_t i = 0; i < across.size(); ++i) {
      const gp_Pnt2d &p = across[i], &q = across[(i + 1) % across.size()];
      const bool open = based ? stem.mat && std::abs(p.X() - stem.slabEnd) < 1e-6 && std::abs(q.X() - stem.slabEnd) < 1e-6
                                   : std::abs(p.Y() - lowest) < 1e-6 && std::abs(q.Y() - lowest) < 1e-6;
      if (open) b.breaks(p, q);
      else b.line(Pen::Visible, p.X(), p.Y(), q.X(), q.Y(), kHeavy);
    }
    bars = stemBars(a, b, in.foundation, half, lowest, !based, ends ? std::optional<double>(left) : std::nullopt);
    if (drop > 0 && !cut) {
      const double v = -std::max(embed, spec.sillEmbed) - 80;
      for (Sheet* s : {&a, &b}) {
        const double u = s == &a ? half : sw, u0 = s == &a ? left : -sw;
        hw::hide(s->view, {gp_Pnt2d(u0 - 5, v - 15), gp_Pnt2d(u + 5, v - 15), gp_Pnt2d(u + 5, v + 15), gp_Pnt2d(u0 - 5, v + 15)});
        s->breaks(gp_Pnt2d(u0, v - 15), gp_Pnt2d(u, v - 15)), s->breaks(gp_Pnt2d(u0, v + 15), gp_Pnt2d(u, v + 15));
      }
    }
    if (ends) a.line(Pen::Visible, left, lowest, left, 0, kHeavy);
    else a.breaks(gp_Pnt2d(-half, lowest), gp_Pnt2d(-half, 0));
    a.breaks(gp_Pnt2d(half, lowest), gp_Pnt2d(half, 0));
    if (!based) a.breaks(gp_Pnt2d(left, lowest), gp_Pnt2d(half, lowest));
  }
  // The sill on its packing.
  packs(a, in, {-60.0, half - 130});
  a.timberAlong(sillLeft, in.packing, half, sillTop, false, true);
  if (ends) a.line(Pen::Visible, sillLeft, in.packing, sillLeft, sillTop, kHeavy);
  else a.breaks(gp_Pnt2d(-half, in.packing), gp_Pnt2d(-half, sillTop));
  a.breaks(gp_Pnt2d(half, in.packing), gp_Pnt2d(half, sillTop));
  a.timberAlong(-cw, sillTop, cw, columnTop, true, true);
  a.breaks(gp_Pnt2d(-cw, columnTop), gp_Pnt2d(cw, columnTop));
  tenon(a, in, cw, sillTop, tenonOf(in, in.sillD), false, true);
  // The sill's own anchor bolt, where the model's is (docs/362: 200 from the column's middle).
  const double l12 = rod12.length, nutAt = in.boltsSunk ? sillTop - doc::sillAnchorRecess(spec) : sillTop;
  if (bolt != 0) {
    if (full) hw::put(a.view, hw::anchorSide(12, l12, kMm), {gp_Pnt2d(bolt, -rod12.embed), 0, bolt < 0});
    else hw::put(a.view, hw::anchorEdge(12, l12 - rod12.embed + 120, kMm), {gp_Pnt2d(bolt, -120)});
    if (in.boltsSunk) recess(a, spec, bolt, sillTop, nutAt);
    hw::put(a.view, hw::washerSide(spec.washerThick, spec.washerWide), {gp_Pnt2d(bolt, nutAt), 90});
    hw::put(a.view, hw::nutSide(12), {gp_Pnt2d(bolt, nutAt + spec.washerThick), 90});
  }
  // The hold-down(s).
  const double l16 = length16 > 0 ? length16 : embed + above;
  const auto holes = hw::holdDownHoles(bolts);
  for (int side = 0; side < (both ? 2 : 1); ++side) {
    const double s = side == 0 ? 1.0 : -1.0;
    if (full) hw::put(a.view, hw::anchorSide(dia, l16, kMm), {gp_Pnt2d(s * axis, -embed), 0, side == 1 || (ends && bolt > axis)});
    else hw::put(a.view, hw::anchorEdge(dia, l16 - embed + 120, kMm), {gp_Pnt2d(s * axis, -120)});
    for (double h : holes) {
      if (side == 1) continue;  // one bolt through both
      const double grip = 2 * cw + hw::kHoldDownPlate + (both ? hw::kHoldDownPlate : 0.0) + 4.5;
      hw::put(a.view, hw::boltSide(12, grip + hw::nutHeight(12) + 6, 30, kMm), {gp_Pnt2d(cw + hw::kHoldDownPlate, foot + h), 180});
      const double far = -cw - (both ? hw::kHoldDownPlate : 0.0);
      hw::put(a.view, hw::washerSide(4.5, 40), {gp_Pnt2d(far, foot + h), 180});
      hw::put(a.view, hw::nutSide(12), {gp_Pnt2d(far - 4.5, foot + h), 180});
    }
    hw::put(a.view, hw::holdDownCut(bolts), {gp_Pnt2d(s * cw, foot), 0, side == 1}, false);
    hw::put(a.view, hw::anchorEdge(dia, 60 + l16 - embed - foot, kMm), {gp_Pnt2d(s * axis, foot - 60)});
    hw::put(a.view, hw::washerSide(bolt16.thick, bolt16.wide), {gp_Pnt2d(s * axis, foot + hw::kHoldDownBase), 90});
    hw::put(a.view, hw::nutSide(dia), {gp_Pnt2d(s * axis, foot + hw::kHoldDownBase + bolt16.thick), 90});
  }
  // ---- A's sizes and names ----
  a.centre(gp_Pnt2d(0, (full ? std::min(lowest, -embed) - 40 : lowest - 20) - 20), gp_Pnt2d(0, columnTop + 35));
  const std::string metal = two ? "引き寄せ金物 HD-B15×2" : "引き寄せ金物 " + part;
  std::vector<Sheet::Name> right{{gp_Pnt2d(cw + 2, foot + holes.back() + 28), {metal, "（同等以上）"}},
                                 {gp_Pnt2d(cw + hw::kHoldDownPlate + 4, foot + holes.back()), {"六角ボルト M12　" + std::to_string(bolts) + " 本", "（ナット・角座金 W4.5×40）"}},
                                 {gp_Pnt2d(axis + 5, foot + hw::kHoldDownBase + bolt16.thick + 7), {"六角ナット " + bolt16.name}},
                                 {gp_Pnt2d(axis + bolt16.wide / 2 - 5, foot + hw::kHoldDownBase + bolt16.thick / 2), {bolt16.washer}}};
  if (full) {
    std::vector<Sheet::Name> near{{gp_Pnt2d(-cw * 0.45, foot + holes.back() + 20), {timber("柱", in.columnKnown, in.columnW, in.columnW)}},
                                  {gp_Pnt2d(-tenonHalf(in, cw) + 14, sillTop - tenonOf(in, in.sillD) * 0.55), tenonWords(in, cw, "短ほぞ")},
                                  {gp_Pnt2d(-50, in.packing / 2), {in.packingName + " " + mm(in.packing)}}};
    if (bolt != 0) {
      auto& side = bolt < 0 ? near : right;
      side.push_back({gp_Pnt2d(bolt + 4, nutAt + spec.washerThick + 5), {"六角ナット M12" + std::string(in.boltsSunk ? "（座掘り）" : ""), "角座金 " + spec.washer}});
      side.push_back({gp_Pnt2d(bolt, -150), {"アンカーボルト M12", "（土台緊結用）"}});
    }
    right.push_back({gp_Pnt2d(half - 60, sillTop - 30), {timber("土台", in.sillKnown, in.sillW, in.sillD)}});
    right.push_back({gp_Pnt2d(axis, -190), {"アンカーボルト " + bolt16.name, "（引き寄せ金物用）"}});
    a.names(near, left - 10 * kMm, false, columnTop);
  }
  a.names(right, half + 10 * kMm, true, columnTop);
  const std::string title = "柱脚（土台・基礎） " + use.mark + "　" + (two ? std::string("HD-B15×2") : use.abbreviation);
  if (!full) {
    double from = foot;
    for (double h : holes) a.dim(left, from, left, foot + h, -60, 0), from = foot + h;
    f.title = title;
    f.lines = placesLines(use);
    f.lines.insert(f.lines.begin(), methodLine(use) + "。土台・基礎・アンカーの埋込みは、全体を描いた柱脚の図と同じ");
    // (the column of these places, and so where its anchor stands, may be another than the whole figure's)
    f.lines.push_back(timber("柱", in.columnKnown, in.columnW, in.columnW) + (spec.holdOffset > 0 ? "。アンカーボルト " + bolt16.name + " は柱の芯から " + sizeText(axis) : std::string()));
    if (ends) f.lines.push_back("基礎と土台は柱の所で終わる（隅）" + std::string(two ? "。金物 2 つは直交する 2 つの壁の側に 1 つずつ（上から見た図）" : ""));
    f.lines.insert(f.lines.end(), sizes.begin(), sizes.end());
    finish(f);
    return f;
  }
  const double low = std::min(lowest, -embed) - 4 * kMm;
  if (bolt < 0) a.dim(bolt, low, 0, low, 0, -60);
  a.dim(0, low, axis, low, 0, -60, spec.holdOffset > 0 ? sizeText(axis) : std::string("離れ 未入力"));
  if (bolt > 0) a.dim(0, low, bolt, low, 0, -120);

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
  hw::put(b.view, hw::anchorFoot(dia, l16, kMm), {gp_Pnt2d(0, -embed)});
  hw::put(b.view, hw::washerSide(bolt16.thick, bolt16.wide), {gp_Pnt2d(0, foot + hw::kHoldDownBase), 90});
  hw::put(b.view, hw::nutSide(dia), {gp_Pnt2d(0, foot + hw::kHoldDownBase + bolt16.thick), 90});
  const double tier = -std::max(sw, in.sillW / 2);
  const auto rise = [&](double v0, double v1, const std::string& text = {}) { b.dim(tier, v0, tier, v1, -90, 0, text); };
  rise(-embed, 0, spec.holdEmbed > 0 ? "埋込み " + mm(embed) : "埋込み 未入力"), rise(0, sillTop, mm(sillTop));
  double from = foot;
  for (double h : holes) rise(from, foot + h), from = foot + h;
  b.dim(-sw, lowest, sw, lowest, 0, -90);
  std::vector<Sheet::Name> far{{gp_Pnt2d(6, foot + holes[0]), {"六角ボルト M12"}},
                               {gp_Pnt2d(in.sillW / 2 - 16, sillTop - 20), {"土台の小口"}},
                               {gp_Pnt2d(3, -embed + 25), {"アンカーボルト " + bolt16.name}},
                               {gp_Pnt2d(cw - 14, sillTop + 15), {"土台とのすき間 30 以上", "（締めしろ）"}},
                               {gp_Pnt2d(sw - 12, -70), {"基礎の立上り", stem.known ? "（幅 " + mm(stem.width) + "・高さ " + mm(wholeStem.height) + "）" : "（幅・高さ 未入力）"}}};
  if (!bars.top.empty()) far.push_back({bars.topAt, {"上端主筋 " + bars.top}});
  if (!bars.vertical.empty()) far.push_back({bars.verticalAt, {"縦筋 " + bars.vertical}});
  if (!bars.web.empty()) far.push_back({bars.webAt, {"腹筋 " + bars.web}});
  if (!bars.bottom.empty()) far.push_back({bars.bottomAt, {"下端主筋 " + bars.bottom}});
  b.names(far, std::max({sw, in.sillW / 2, based ? (stem.mat ? stem.slabEnd : in.foundation.value("footing_width", 450.0) / 2) : 0.0}) + 12 * kMm, true, columnTop);
  double bu0, bv0, bu1, bv1, au0, av0, au1, av1;
  reach(a.view, kMm, au0, av0, au1, av1), reach(b.view, kMm, bu0, bv0, bu1, bv1);
  const double bAt = au1 + 6 * kMm - bu0, at = std::min(av0, bv0) - 3.5 * kMm;
  a.words(0, at, "A　壁の芯で切った図", 3.0, 1);
  a.words(bAt, at, "B　金物の側から見た図", 3.0, 1);
  add(a.view, std::move(b), bAt, 0);
  f.title = title + "　（全体）";
  f.lines = placesLines(use);
  f.lines.insert(f.lines.begin(), methodLine(use));
  f.lines.push_back("部品（1 か所）：引き寄せ金物 " + std::string(two ? "2" : "1") + "、六角ボルト M12・ナット・角座金 W4.5×40 各 " + std::to_string(bolts) + "、アンカーボルト " +
                    bolt16.name + "・ナット・座金 各 " + (two ? "2" : "1"));
  f.lines.push_back("アンカーボルト " + bolt16.name + "（引き寄せ金物用）：" + spec.holdWords().substr(spec.holdWords().find("・") + std::string("・").size()) + "、長さ " +
                    (length16 > 0 ? mm(length16) + " で描いた" : std::string("未入力")));
  if (ends && two) f.lines.push_back("隅の柱では、金物 2 つを直交する 2 つの壁の側に 1 つずつ付ける（上から見た図）");
  if (bolt == 0) f.lines.push_back("土台緊結用の M12 は、この柱の近く（600 まで）に無い（位置は基礎伏図）");
  else f.lines.push_back("アンカーボルト M12（土台緊結用）：柱の芯から " + mm(std::abs(bolt)) + (std::abs(std::abs(bolt) - 200) < 1 ? "（国交省マニュアル 図3-41）、" : "（モデルの位置）、") + spec.sillWords() + "、長さ " + (length12 > 0 ? mm(length12) + " で描いた" : std::string("未入力")));
  if (spec.holdOffsetGiven && std::abs(axis - cw - hw::kHoldDownAnchor) > 0.6)
    f.lines.push_back("注意：入力の離れ " + sizeText(axis) + " は、描いた金物の孔（柱の面から 40）と合わない。製品の図で確かめる");
  if (shallow) f.lines.push_back("注意：立上りと底盤の丈が、" + bolt16.name + " の埋込み " + mm(embed) + " に足りない");
  if (!bars.drawn) f.lines.push_back("立上りの配筋：未入力（図に描いていない）");
  if (cut) f.lines.push_back("立上りの下と底盤は省略した（破断線の先。基礎の断面図による）");
  else if (drop > 0) f.lines.push_back("立上りの中ほどは省略した（破断線の間）");
  f.lines.insert(f.lines.end(), sizes.begin(), sizes.end());
  finish(f, 0, beside);
  return f;
}

// Lane structfix1: the foot of a corner's column from above: the stem and the sill go two ways alone, and the anchors are in them.
Figure cornerFootFigure(const CornerFoot& c) {
  const double kMm = onPaper;
  Figure f;
  Sheet& s = f.s;
  const JointFigureInput& in = c.in;
  const AnchorSpec& spec = in.anchor;
  const bool two = c.use.mark == "(ぬ)";
  const double half = 330, cw = in.columnW / 2, sw = in.sillW / 2, st = stemOf(in.foundation, 0).width / 2, axis = spec.holdOffset > 0 ? spec.holdOffset : cw + hw::kHoldDownAnchor;
  const HoldAnchor big = holdAnchor(spec);
  f.concrete = false, f.barsOpen = false;
  // The foundation's stem, under the sill.
  s.path(Pen::Visible, {gp_Pnt2d(half, -st), gp_Pnt2d(-st, -st), gp_Pnt2d(-st, half)}, false, kTimber);
  s.path(Pen::Visible, {gp_Pnt2d(half, st), gp_Pnt2d(st, st), gp_Pnt2d(st, half)}, false, kTimber);
  s.timberAlong(-sw, -sw, half, sw, false, false), s.line(Pen::Visible, -sw, -sw, -sw, sw, kTimber);
  s.timberAlong(-sw, sw, sw, half, true, false), s.line(Pen::Visible, -sw, sw, sw, sw, kTimber);
  s.breaks(gp_Pnt2d(half, -std::max(st, sw)), gp_Pnt2d(half, std::max(st, sw))), s.breaks(gp_Pnt2d(-std::max(st, sw), half), gp_Pnt2d(std::max(st, sw), half));
  s.timberEnd(-cw, -cw, cw, cw);
  for (const bool up : {false, true}) {
    const auto at = [&](double along, double across) { return up ? gp_Pnt2d(across, along) : gp_Pnt2d(along, across); };
    if (!up || two) {  // the metal's base and its side on the column
      const double wide = hw::kHoldDownWidth / 2, out = cw + hw::kHoldDownWidth;
      Points base{at(cw, -wide), at(out, -wide), at(out, wide), at(cw, wide)};
      hw::hide(s.view, base), s.path(Pen::Visible, base, true, 0.25);
      Item side;
      side.kind = Item::Kind::Fill, side.pen = Pen::Visible;
      side.points = {at(cw, -wide), at(cw + hw::kHoldDownPlate, -wide), at(cw + hw::kHoldDownPlate, wide), at(cw, wide)};
      s.view.items.push_back(side);
      hw::put(s.view, hw::washerFront(big.wide, false, spec.holdDia + 2), {at(axis, 0)});
      hw::put(s.view, hw::headFront(spec.holdDia), {at(axis, 0)});
    }
    if (const double b = c.bolt[up ? 1 : 0]; b > 0) {
      hw::put(s.view, hw::washerFront(spec.washerWide, false, 14), {at(b, 0)});
      hw::put(s.view, hw::headFront(12), {at(b, 0)});
    }
    const double off = -std::max(st, sw);
    const auto dim = [&](double b, double line, const std::string& text) {
      if (up) s.dim(off, 0, off, b, -line, 0, text);
      else s.dim(0, off, b, off, 0, -line, text);
    };
    if (!up || two) dim(axis, 50, spec.holdOffset > 0 ? sizeText(axis) : "離れ 未入力");
    if (const double b = c.bolt[up ? 1 : 0]; b > 0) dim(b, 110, sizeText(b));
  }
  s.centre(gp_Pnt2d(-st - 30, 0), gp_Pnt2d(half + 20, 0)), s.centre(gp_Pnt2d(0, -st - 30), gp_Pnt2d(0, half + 20));
  std::vector<Sheet::Name> names{{gp_Pnt2d(cw * 0.5, cw * 0.55), {timber("柱", in.columnKnown, in.columnW, in.columnW)}},
                                 {gp_Pnt2d(axis + 6, 6), {"アンカーボルト " + big.name, "（引き寄せ金物用）"}},
                                 {gp_Pnt2d(half - 40, sw * 0.6), {timber("土台", in.sillKnown, in.sillW, in.sillD)}}};
  if (st > sw + 1) names.push_back({gp_Pnt2d(half - 70, -st), {"基礎の立上り（幅 " + mm(2 * st) + "）"}});
  if (c.bolt[0] > 0) names.push_back({gp_Pnt2d(c.bolt[0] + 5, -6), {"アンカーボルト M12", "（土台緊結用）"}});
  s.names(names, half + 10 * kMm, true, half);
  f.title = "隅の柱の柱脚（上から見た図）";
  f.lines = {c.use.mark + " " + (two ? std::string("HD-B15×2") : c.use.abbreviation) + "　" + placesLine("柱脚（土台）", c.use.feet),
             two ? "金物は、直交する 2 つの壁の側に 1 つずつ付ける。柱の中で 2 方向の六角ボルトが当たらない高さにする" : "金物の付く側（どちらの壁の側か）は図の例。モデルに無い",
             "隅では、アンカーボルトはどれも L 形の立上りの中（柱より外に立上りは無い）。土台のどちらを通すかは図の例"};
  f.lines.insert(f.lines.end(), c.sizes.begin(), c.sizes.end());
  finish(f);
  return f;
}

// The whole one as tall as its sheet lets it be.
Figure wholeHoldDownFoot(const JointFigureInput& in, const JointUse& use, const std::vector<std::string>& sizes = {}) {
  const double most = (firstTall(in) / kJointScale - keyV) * onPaper;
  Figure f = holdDownFoot(in, use, true, 0, false, sizes);
  const auto over = [&] { return f.v1 - f.v0 - most; };
  const StemShape stem = stemOf(in.foundation, 0);
  if (over() <= 0) return f;
  const double room = stem.known ? stem.height - std::max(in.anchor.holdEmbed > 0 ? in.anchor.holdEmbed : hw::anchorEmbedment(16), in.anchor.sillEmbed) - 130 : 0;
  const double drop = std::min(room, std::max(100.0, over() + 45));  // (a line more under it says so)
  if (drop > 30) f = holdDownFoot(in, use, true, drop, false, sizes);
  if (over() > 0) f = holdDownFoot(in, use, true, 0, true, sizes);
  // Lane jointsheet1 (例題H: many notes over the first sheet, seven lines under the figure): its words beside it, before a smaller scale.
  if (over() > 0) {
    f = holdDownFoot(in, use, true, 0, false, sizes, true);
    if (const double less = std::min(room, std::max(100.0, over())); over() > 0 && less > 30) f = holdDownFoot(in, use, true, less, false, sizes, true);
    if (over() > 0) f = holdDownFoot(in, use, true, 0, true, sizes, true);
  }
  return f;
}

// ---- the other ends --------------------------------------------------------------------------------------------------------
// On the sill (`sill`), or at a beam: the column under it and / or the one over it. `plate`: the strap's plate at 1:5 beside it.
Figure columnEnd(const JointFigureInput& in, const JointUse& use, bool sill, bool plate, const std::vector<std::string>& sizes = {}) {
  const double kMm = onPaper;
  Figure f;
  Sheet& s = f.s;
  const bool lower = !sill && (!use.heads.empty() || use.upperFeet.empty()), upper = sill || !use.upperFeet.empty();
  const Way way = wayOf(use, lower && upper);
  const bool screw = use.mark == "(ほ)", two = use.mark == "(ぬ)";
  const int bolts = holdDownBolts(use.mark);
  const double cw = in.columnW / 2, deep = sill ? in.sillD : in.beamD, base = sill ? in.packing : 0, top = base + deep, half = 205;
  const bool cut = way == Way::None || way == Way::Dowel || way == Way::Strap || way == Way::HoldDown;  // the metal at the column's side: cut there
  const double foot = 4.5 + hw::nutHeight(12), sold = hw::strapLength(hw::kStrapPlate + deep + foot + 8), strap = sold > 0 ? sold : hw::kStrapPlate + deep + foot + 12;
  // (a sill's nut is over the packing: the rod's end kept clear of the concrete where the gap holds the nut)
  const double past = sill && in.packing >= foot + 3 ? in.packing - foot - 1 : 12.0;
  const double end = foot + std::min({12.0, past, strap - hw::kStrapPlate - deep - foot}), reachOut = strap - deep - end;  // the plate's far end from the member
  const double strip = way == Way::Strip ? hw::stripLength(deep + 2 * 95) : 0, stripL = strip > 0 ? strip : deep + 190;
  const double gap = 30, stub = way == Way::HoldDown ? gap + hw::holdDownLength(bolts) + 50 : way == Way::Strap ? reachOut + 50 : way == Way::Corner || way == Way::Tee ? 225 : way == Way::Strip ? (stripL - deep) / 2 + 60 : 150;
  f.concrete = sill, f.barsOpen = barsOpen(in);
  if (sill) stemTop(s, -half, half, 90), packs(s, in, {-60.0});
  s.timberAlong(-half, base, half, top, false, cut);
  s.breaks(gp_Pnt2d(-half, base), gp_Pnt2d(-half, top)), s.breaks(gp_Pnt2d(half, base), gp_Pnt2d(half, top));
  const double room = lower && upper ? (deep - 10) / 2 : deep - 10, tenons = std::min(way == Way::Dowel ? longTenonOf(in) : tenonOf(in, deep), room);
  if (upper) {
    s.timberAlong(-cw, top, cw, top + stub, true, cut), s.breaks(gp_Pnt2d(-cw, top + stub), gp_Pnt2d(cw, top + stub));
    tenon(s, in, cw, top, tenons, false, cut);
  }
  if (lower) {
    s.timberAlong(-cw, base - stub, cw, base, true, cut), s.breaks(gp_Pnt2d(-cw, base - stub), gp_Pnt2d(cw, base - stub));
    tenon(s, in, cw, base, tenons, true, cut);
  }
  if (!cut) {
    if (upper) s.line(Pen::Visible, -cw, top, cw, top, kTimber);
    if (lower) s.line(Pen::Visible, -cw, base, cw, base, kTimber);
  }
  std::vector<Sheet::Name> names;
  const std::string part = usedPart(way, use);
  const auto place = [&](double u, bool up, double v = 0) {  // what stands on the joint, the column above it (up) or under it
    return up ? hw::Place{gp_Pnt2d(u, top + v)} : hw::Place{gp_Pnt2d(u, base - v), 180, true};
  };
  // The point of the part drawn at (x, y) of its own, on the sheet.
  const auto at = [&](double u, bool up, double x, double y) { return gp_Pnt2d(u + x, up ? top + y : base - y); };
  std::vector<bool> ends;
  if (upper) ends.push_back(true);
  if (lower) ends.push_back(false);
  for (const bool up : ends) {
    const bool first = up == ends.front();
    switch (way) {
      case Way::Clamp:
        hw::put(s.view, hw::clampFront(120), place(cw - 30, up));
        if (first) names.push_back({at(cw - 30, up, 0, 32), {part, "（径 6・長さ 120）"}});
        break;
      case Way::Dowel: {
        const double v = up ? top - tenons * 0.5 : base + tenons * 0.5;
        const std::string dowel = in.wood.words("post_dowel");
        const double size = std::strtod(dowel.c_str(), nullptr), r = size >= 9 && size <= 40 ? size / 2 : 9;
        const bool round = dowel.find("丸") != std::string::npos;
        Points square{gp_Pnt2d(-r, v - r), gp_Pnt2d(r, v - r), gp_Pnt2d(r, v + r), gp_Pnt2d(-r, v + r)};
        if (round) {
          square.clear();
          for (int k = 0; k < 24; ++k) square.emplace_back(r * std::cos(k * std::acos(-1.0) / 12), v + r * std::sin(k * std::acos(-1.0) / 12));
        }
        hw::hide(s.view, square), s.path(Pen::Visible, square, true, kTimber);
        const double x = round ? r * std::sqrt(0.5) : r;
        s.line(Pen::Visible, -x, v - x, x, v + x, kThin), s.line(Pen::Visible, x, v - x, -x, v + x, kThin);
        if (first) names.push_back({gp_Pnt2d(3, v), dowel.empty() ? std::vector<std::string>{"込み栓 18 角", "（公開の一例）"} : std::vector<std::string>{"込み栓 " + dowel}}), names.push_back({gp_Pnt2d(25, up ? top - tenons + 14 : base + tenons - 14), tenonWords(in, cw, "長ほぞ")});
        break;
      }
      case Way::Corner:
      case Way::Tee: {
        const double u = way == Way::Tee ? 0 : cw - 36;
        hw::put(s.view, hw::cornerPlate(way == Way::Tee), place(u, up));
        if (first) names.push_back({at(u, up, way == Way::Tee ? 0 : 12, 138), {part, "（板 2.3×150×200）"}}), names.push_back({at(u, up, way == Way::Tee ? 63 : 138, -24), {"太めくぎ ZN65　10 本", "（柱に 5・横架材に 5）"}});
        break;
      }
      case Way::Gable:
        hw::put(s.view, hw::gablePlate(), place(0, up));
        if (first) names.push_back({at(0, up, 1, 54), {part, "（板 2.3×70×115）"}}), names.push_back({at(0, up, 27, -43), {"太めくぎ ZN90　8 本", "（柱に 4・横架材に 4）"}});
        break;
      case Way::Strip:
        if (!first) break;
        hw::put(s.view, hw::stripFront(stripL, screw), {gp_Pnt2d(0, (base + top) / 2)});
        for (double d : {-1.0, 1.0}) hw::put(s.view, hw::headFront(12), {gp_Pnt2d(0, (base + top) / 2 + d * (stripL / 2 - 30)), 90});
        names.push_back({gp_Pnt2d(12, (base + top) / 2 + 40), {part + (strip > 0 ? " L" + mm(strip) : "（長さ 未入力）")}});
        names.push_back({gp_Pnt2d(5, (base + top) / 2 + stripL / 2 - 30), {"六角ボルト M12　2 本", "（ナット・角座金 W4.5×40）"}});
        if (screw) names.push_back({gp_Pnt2d(3, (base + top) / 2), {"スクリューくぎ ZS50　3 本"}});
        break;
      case Way::Strap: {
        // At a beam with both, the upper one on the other side.
        const double side = up && lower ? -1.0 : 1.0, d = up ? 1.0 : -1.0, joint = up ? top : base, hole = joint + d * (reachOut - hw::kStrapHole);
        const double turn = up ? 180 : 0;
        const bool mirror = (side > 0) == up;
        hw::put(s.view, hw::boltSide(12, 2 * cw + 3.2 + 4.5 + hw::nutHeight(12) + 6, 30, kMm), {gp_Pnt2d(side * (cw + 3.2), hole), side > 0 ? 180.0 : 0.0});
        hw::put(s.view, hw::washerSide(4.5, 40), {gp_Pnt2d(-side * cw, hole), side > 0 ? 180.0 : 0.0});
        hw::put(s.view, hw::nutSide(12), {gp_Pnt2d(-side * (cw + 4.5), hole), side > 0 ? 180.0 : 0.0});
        if (screw) hw::put(s.view, hw::screwSide(50, 4.5), {gp_Pnt2d(side * (cw + 3.2), joint + d * (reachOut - hw::kStrapScrew)), side > 0 ? 180.0 : 0.0});
        hw::put(s.view, hw::strapSide(strap, kMm), {gp_Pnt2d(side * cw, joint + d * reachOut), turn, mirror});
        const double other = up ? base : top, rod = side * (cw + hw::kStrapAxis);
        hw::put(s.view, hw::washerSide(4.5, 40), {gp_Pnt2d(rod, other), up ? -90.0 : 90.0});
        hw::put(s.view, hw::nutSide(12), {gp_Pnt2d(rod, other - d * 4.5), up ? -90.0 : 90.0});
        if (side > 0) {
          names.push_back({gp_Pnt2d(cw + 2, joint + d * (reachOut - hw::kStrapPlate + 25)), {part, "（同等以上）"}});
          names.push_back({gp_Pnt2d(cw + 3.2 + 4, hole), {"六角ボルト M12", "（ナット・角座金 W4.5×40）"}});
          names.push_back({gp_Pnt2d(rod + 4, other - d * 9), {"六角ナット M12・角座金 W4.5×40"}});
        }
        break;
      }
      case Way::HoldDown: {
        const double d = up ? 1.0 : -1.0, joint = up ? top : base, axis = cw + hw::kHoldDownAnchor, plateAt = joint + d * gap;
        for (int k = 0; k < (two ? 2 : 1); ++k) {
          const double side = k == 0 ? 1.0 : -1.0;
          // The bolt through the beam: from a welded washer on its far side, or from the other column's metal.
          if (first && !(up && lower)) hw::put(s.view, hw::plateWasherBolt(deep + gap + hw::kHoldDownBase + 6 + 13 + 8, kMm), {gp_Pnt2d(side * axis, up ? base : top), up ? 0.0 : 180.0});
          if (first && up && lower)
            for (const double t : {0.0, 180.0}) hw::put(s.view, hw::anchorEdge(16, deep / 2 + gap + hw::kHoldDownBase + 6 + 13 + 8, kMm), {gp_Pnt2d(side * axis, (base + top) / 2), t});
          if (k == 0)
            for (double h : hw::holdDownHoles(bolts)) {
              const double v = plateAt + d * h, more = two ? hw::kHoldDownPlate : 0.0;
              hw::put(s.view, hw::boltSide(12, 2 * cw + hw::kHoldDownPlate + more + 4.5 + hw::nutHeight(12) + 6, 30, kMm), {gp_Pnt2d(cw + hw::kHoldDownPlate, v), 180});
              hw::put(s.view, hw::washerSide(4.5, 40), {gp_Pnt2d(-cw - more, v), 180});
              hw::put(s.view, hw::nutSide(12), {gp_Pnt2d(-cw - more - 4.5, v), 180});
            }
          hw::put(s.view, hw::holdDownCut(bolts), {gp_Pnt2d(side * cw, plateAt), up ? 0.0 : 180.0, (side > 0) != up}, false);
          // The bolt again over the metal's rib, with its washer and nut.
          hw::put(s.view, hw::anchorEdge(16, 40 + hw::kHoldDownBase + 6 + 13 + 8, kMm), {gp_Pnt2d(side * axis, plateAt - d * 40), up ? 0.0 : 180.0});
          hw::put(s.view, hw::washerSide(6, 54), {gp_Pnt2d(side * axis, plateAt + d * hw::kHoldDownBase), up ? 90.0 : -90.0});
          hw::put(s.view, hw::nutSide(16), {gp_Pnt2d(side * axis, plateAt + d * (hw::kHoldDownBase + 6)), up ? 90.0 : -90.0});
        }
        double from = plateAt;
        for (double h : hw::holdDownHoles(bolts)) s.dim(-half, std::min(from, plateAt + d * h), -half, std::max(from, plateAt + d * h), -50, 0), from = plateAt + d * h;
        if (first) {
          names.push_back({gp_Pnt2d(cw + 2, plateAt + d * (hw::holdDownLength(bolts) - 12)), {part, "（同等以上）"}});
          names.push_back({gp_Pnt2d(cw + hw::kHoldDownPlate + 4, plateAt + d * 90.0 * bolts), {"六角ボルト M12　" + std::to_string(bolts) + " 本", "（ナット・角座金 W4.5×40）"}});
          names.push_back({gp_Pnt2d(axis + 5, plateAt + d * (hw::kHoldDownBase + 12)), {"六角ナット M16・角座金 W6.0×54"}});
          names.push_back({gp_Pnt2d(axis, (base + top) / 2 + 20), {up && lower ? "両ねじボルト M16" : "座金付きボルト M16W"}});
          if (!(up && lower)) names.push_back({gp_Pnt2d(axis + 30, up ? base - 4.5 : top + 4.5), {"座金 80×80×9"}});
        }
        break;
      }
      default: break;
    }
  }
  const double most = upper ? top + stub : top + 30, least = lower ? base - stub : base - (sill ? 90 : 30);
  names.push_back({gp_Pnt2d(half - 18, base + deep * 0.62), {sill ? timber("土台", in.sillKnown, in.sillW, in.sillD) : timber("横架材", in.beamKnown, in.beamW, in.beamD)}});
  names.push_back({gp_Pnt2d(-cw * 0.5, upper ? top + stub - 22 : base - stub + 22), {timber("柱", in.columnKnown, in.columnW, in.columnW)}});
  if (sill) names.push_back({gp_Pnt2d(45, base / 2), {in.packingName + " " + mm(in.packing)}});
  if (way == Way::None) names.push_back({gp_Pnt2d(-10, upper ? top - tenons * 0.6 : base + tenons * 0.6), tenonWords(in, cw, "短ほぞ")});
  s.centre(gp_Pnt2d(0, least - 25), gp_Pnt2d(0, most + 35));
  s.names(names, half + 8 * kMm, true, most);

  if (plate && way == Way::Strap) {
    // The plate from its own side, twice as large: where its holes are.
    Sheet z{kDetailScale};
    const double down = -reachOut - 25, high = 45;
    z.timberAlong(-cw, down, cw, 0, true, false), z.breaks(gp_Pnt2d(-cw, down), gp_Pnt2d(cw, down));
    z.timberAlong(-cw - 12, 0, cw + 12, high, false, true);
    z.line(Pen::Visible, -cw - 12, 0, -cw - 12, high, kHeavy), z.line(Pen::Visible, cw + 12, 0, cw + 12, high, kHeavy);
    z.breaks(gp_Pnt2d(-cw - 12, high), gp_Pnt2d(cw + 12, high));
    hw::put(z.view, hw::strapFront(reachOut + high, screw, kDetailScale), {gp_Pnt2d(0, -reachOut)});
    hw::put(z.view, hw::headFront(12), {gp_Pnt2d(0, -reachOut + hw::kStrapHole), 90});
    if (screw) hw::put(z.view, hw::nailFront(hw::kZs50Head), {gp_Pnt2d(0, -reachOut + hw::kStrapScrew)});
    const double e = -cw - 12;
    z.dim(e, -reachOut, e, -reachOut + 25, -40, 0, "25");
    if (screw) z.dim(e, -reachOut + 25, e, -reachOut + 50, -40, 0, "25");
    z.dim(e, -reachOut, e, -reachOut + 130, -75, 0, "130");
    std::vector<Sheet::Name> on{{gp_Pnt2d(12, -reachOut + 100), {"板 3.2×40"}}, {gp_Pnt2d(5, -reachOut + 25), {"六角ボルト M12"}}};
    if (screw) on.push_back({gp_Pnt2d(3, -reachOut + 50), {"スクリューくぎ ZS50"}});
    z.names(on, cw + 12 + 10 * kDetailScale, true, high);
    double u0, v0, u1, v1, zu0, zv0, zu1, zv1;
    reach(s.view, kMm, u0, v0, u1, v1), reach(z.view, kDetailScale, zu0, zv0, zu1, zv1);
    const double by = kMm / kDetailScale;
    const gp_Pnt2d o(u1 + 5 * kMm - by * zu0, most - by * high - 20);
    s.words(o.X(), o.Y() + by * down - 5 * kMm, "金物の側から（1:5）", 3.0, 1);
    enlarge(s, std::move(z), o);
  }
  // ---- title ----
  const std::string where = sill ? "柱脚（土台・基礎）" : lower && upper ? "柱頭（横架材）・上の階の柱脚" : upper ? "上の階の柱脚（横架材の上）" : "柱頭（横架材）";
  f.title = where + (use.mark.empty() ? "" : " " + use.mark) + "　" + part.substr(part.rfind(' ') == std::string::npos ? 0 : part.rfind(' ') + 1);
  f.lines = placesLines(use);
  if (way == Way::None) {
    f.lines.insert(f.lines.begin(), "金物：N値計算の結果が無いので 未決定（ほぞだけを描いた）");
  } else {
    f.lines.insert(f.lines.begin(), methodLine(use));
    if (way == Way::Clamp) f.lines.push_back("短ほぞを差して、かすがいを打つ");
    if (way == Way::Dowel && in.wood.words("post_long_tenon").empty()) f.lines.push_back(tenons < kLongTenon ? "長ほぞの長さは 未入力（標準の例の 90 は、この納まりに入らない）" : "長ほぞの長さは 90（標準の例）");
    if (way == Way::Strap) {
      f.lines.push_back(sold > 0 ? "羽子板ボルトの長さ：" + std::string(sill ? "土台" : "横架材") + "の丈から " + mm(sold) + " で描いた"
                                 : "羽子板ボルトの長さ：公開の長さ 280〜430 では丈 " + mm(deep) + " に届かない。長さ・座掘りは 未入力");
      if (sill && in.packing < foot + 1) f.lines.push_back("土台の下のナット・座金はすき間 " + mm(in.packing) + " に入らない。座掘りの寸法は 未入力");
    }
    if (way == Way::HoldDown) f.lines.push_back("ボルトは柱の面から 40（金物の孔）。締めしろ（横架材とのすき間）は 30 以上");
    if (way == Way::Strip && strip <= 0) f.lines.push_back("短ざく金物の公開の長さ 300〜450 では、横架材の丈に届かない");
  }
  if (way == Way::None || way == Way::Clamp || way == Way::Dowel) {
    if (const std::string line = in.wood.line("post"); !line.empty()) f.lines.push_back(line);
    tenonWarnings(in, cw, room, way == Way::Dowel, f.lines);
  }
  f.lines.insert(f.lines.end(), sizes.begin(), sizes.end());
  finish(f);
  return f;
}

// ---- a brace's end -----------------------------------------------------------------------------------------------------------
Figure braceEnd(const JointFigureInput& in, const JointFigureInput::Brace& brace) {
  const double kMm = onPaper;
  Figure f;
  Sheet& s = f.s;
  const double cw = brace.columnW > 0 ? brace.columnW : in.columnW, t = brace.thick, w = brace.wide;
  const double lowW = brace.lowerW > 0 ? brace.lowerW : in.sillW, lowD = brace.lowerD > 0 ? brace.lowerD : in.sillD, deep = std::min(lowD, 180.0);
  const bool wholeLow = deep >= lowD - 1e-6;
  const bool known = brace.run > 0 && brace.rise > 0;
  const double angle = known ? std::atan2(brace.rise, brace.run) : std::atan2(2700.0, 910.0), c = std::cos(angle), n = std::sin(angle);
  const bool heavy = t >= 90 - 1, two = !heavy && t >= 45 - 1, thin = t < 30 - 1, plated = !heavy && !thin;
  const double high = 330, right = 270, near = -cw - 55;
  // ---- the front ----
  s.timberAlong(near, -deep, right, 0, false, false);
  s.breaks(gp_Pnt2d(near, -deep), gp_Pnt2d(near, 0)), s.breaks(gp_Pnt2d(right, -deep), gp_Pnt2d(right, 0));
  if (!wholeLow) s.breaks(gp_Pnt2d(near, -deep), gp_Pnt2d(right, -deep));
  s.timberAlong(-cw, 0, 0, high, true, false), s.breaks(gp_Pnt2d(-cw, high), gp_Pnt2d(0, high));
  s.line(Pen::Visible, -cw, 0, 0, 0, kTimber);
  // The brace from the corner, cut at the sill's top, broken off square to it.
  const double far = std::min((high - w * c) / n, (right - 20 - w / n) / std::max(0.05, c));
  const auto on = [&](double across) { return gp_Pnt2d(across / n, 0); };
  const auto up = [&](double across) { const double l = far - across * c / n; return gp_Pnt2d(across / n + c * l, n * l); };
  hw::hide(s.view, {on(0), on(w), up(w), up(0)});
  for (double e : {0.0, w}) s.line(Pen::Visible, on(e).X(), 0, up(e).X(), up(e).Y(), kTimber);
  for (double e : {0.16, 0.38, 0.6, 0.83}) s.line(Pen::Visible, on(e * w).X(), 0, up(e * w).X(), up(e * w).Y(), kGrain);
  s.line(Pen::Visible, 0, 0, w / n, 0, kTimber);
  s.breaks(up(0), up(w));
  std::vector<Sheet::Name> names;
  const auto plate = hw::bracePlate(two, angle * 180 / kPi, w);
  const std::string part = two ? "筋かいプレート BP-2" : "筋かいプレート BP", nail = two ? "スクリューくぎ ZS50" : "太めくぎ ZN65";
  if (plated) {
    hw::put(s.view, plate.front, {gp_Pnt2d(0, 0)});
    names.push_back({gp_Pnt2d(-50, two ? 197 : 142), {part, "（同等以上、板厚 " + std::string(two ? "2.3" : "1.6") + "）"}});
    names.push_back({plate.bolt, {"角根平頭ボルト M12", "（ナット・小型角座金 W2.3×30）"}});
    names.push_back({plate.sill.back(), {nail + "　" + std::to_string(plate.column.size() + plate.sill.size() + plate.brace.size()) + " 本",
                                         "（柱に " + std::to_string(plate.column.size()) + "・横架材に " + std::to_string(plate.sill.size()) + "・筋かいに " + std::to_string(plate.brace.size()) + "）"}});
  }
  names.push_back({gp_Pnt2d(-cw * 0.5, high - 20), {timber("柱", in.columnKnown, cw, cw)}});
  names.push_back({up(w * 0.7).Translated(gp_Vec2d(-c * 25, -n * 25)), {"筋かい " + size(t, w)}});
  names.push_back({gp_Pnt2d(right - 30, -deep * 0.6), {timber(brace.onSill ? "土台" : "横架材", brace.lowerW > 0 || in.sillKnown, lowW, lowD)}});
  s.names(names, right + 8 * kMm, true, high);
  // The slope as a small triangle beside it.
  if (known && wholeLow) s.dim(near, -deep, near, 0, -40, 0, mm(lowD));
  if (plated) {
    // ---- cut level at the bolt, from above ----
    Sheet b{kMm};
    const double y = plate.bolt.Y(), x0 = y * c / n, x1 = x0 + w / n;
    b.timberEnd(-cw, 0, 0, cw);
    b.timberEnd(x0, 0, x1, t);
    const double thick = two ? 2.3 : 1.6, left = two ? -62 : -55, end = two ? 143 : 120;
    for (double u : {-32.0, x0 + 16}) hw::put(b.view, hw::screwSide(two ? 50 : 65, two ? 4.5 : 3.3), {gp_Pnt2d(u, -thick), 90});
    hw::put(b.view, hw::boltSide(12, thick + t + 2.3 + 10 + 5, 25, kMm), {gp_Pnt2d(plate.bolt.X(), -thick), 90});
    hw::hide(b.view, {gp_Pnt2d(plate.bolt.X() - 16, -14), gp_Pnt2d(plate.bolt.X() + 16, -14), gp_Pnt2d(plate.bolt.X() + 16, -thick - 0.01), gp_Pnt2d(plate.bolt.X() - 16, -thick - 0.01)});
    b.path(Pen::Visible, {gp_Pnt2d(plate.bolt.X() - 14, -thick), gp_Pnt2d(plate.bolt.X() - 11, -thick - 3), gp_Pnt2d(plate.bolt.X() + 11, -thick - 3), gp_Pnt2d(plate.bolt.X() + 14, -thick)}, true, 0.25);
    hw::put(b.view, hw::washerSide(2.3, 30), {gp_Pnt2d(plate.bolt.X(), t), 90});
    hw::put(b.view, hw::nutSide(12), {gp_Pnt2d(plate.bolt.X(), t + 2.3), 90});
    Item p;
    p.kind = Item::Kind::Fill;
    p.pen = Pen::Visible;
    p.points = {gp_Pnt2d(left, -thick), gp_Pnt2d(end, -thick), gp_Pnt2d(end, 0), gp_Pnt2d(left, 0)};
    b.view.items.push_back(p);
    b.names({{gp_Pnt2d(plate.bolt.X() + 5, t + 2.3 + 6), {"六角ナット M12・小型角座金 W2.3×30"}}, {gp_Pnt2d(x1 - 10, t * 0.5), {"筋かいの切り口"}}, {gp_Pnt2d(end - 6, -thick / 2), {"板（柱と筋かいの面をそろえて当てる）"}}},
            right + 8 * kMm, true, cw);
    const double down = under(s, b, -deep - 60 - cw - 40);
    add(s.view, std::move(b), 0, down);
    s.words(near, down - 6 * kMm, "ボルトの高さの水平断面", 2.5, 0);
  }
  f.title = "筋かいの端　" + size(t, w) + (plated ? two ? "　BP-2" : "　BP" : "");
  if (plated)
    f.lines.push_back(two ? "告示1460号 第一号ニ：厚 2.3 以上の鋼板添え板。筋かいに径 12 のボルトとスクリューくぎ 7 本、柱・横架材に 5 本ずつ（同等以上）"
                          : "告示1460号 第一号ハ：厚 1.6 の鋼板添え板。筋かいに径 12 のボルトと太めくぎ 65 を 3 本、柱に 3 本、横架材に 4 本（同等以上）");
  else if (heavy) f.lines.push_back("告示1460号 第一号ホ：柱又は横架材に径 12 のボルトの一面せん断接合（同等以上）。ボルトの位置は 未入力（描いていない）");
  else f.lines.push_back("告示1460号 第一号ロ：柱と横架材を欠き込み、長さ 65 のくぎを 5 本ずつ（同等以上）。欠き込みは 未入力（描いていない）");
  f.lines.push_back("筋かい " + std::to_string(brace.count) + " 本。" + (known ? "図の勾配は外形の幅 " + mm(brace.run) + "×高さ " + mm(brace.rise) + "（一番多い物、" + std::to_string(brace.alike) + " 本）" : std::string("勾配は 未入力（例で描いた）")) +
                    "。上の端（横架材と柱の隅）も同じ形を逆さに付ける");
  f.lines.insert(f.lines.end(), brace.sizes.begin(), brace.sizes.end());
  finish(f);
  return f;
}

// ---- the sill's joint and anchor bolts ----------------------------------------------------------------------------------------
// Lane jointsize1: a splice from above, the upper piece's end at u = 0: the shape its kind has, with the sizes given (`group`_neck ...).
void spliceFromAbove(Sheet& b, double w, const std::string& form, const WoodJoints& wood, const std::string& group) {
  const bool bow = woodJointBow(form), tail = !bow && woodJointTail(form, true);
  const double seat = bow || tail ? wood.number(group + "_seat").value_or(15) : 0;
  if (bow || tail) {
    const double k = w / 60;
    const double neck = seat + wood.number(group + "_neck").value_or(70), head = neck + wood.number(group + "_head").value_or(50), tip = seat + wood.number(group + "_tail").value_or(50);
    const Points tongue = bow ? Points{gp_Pnt2d(-seat, 15 * k), gp_Pnt2d(-neck, 15 * k), gp_Pnt2d(-neck, 28 * k), gp_Pnt2d(-head, 20 * k), gp_Pnt2d(-head, -20 * k), gp_Pnt2d(-neck, -28 * k), gp_Pnt2d(-neck, -15 * k), gp_Pnt2d(-seat, -15 * k)}
                             : Points{gp_Pnt2d(-seat, 18 * k), gp_Pnt2d(-tip, 30 * k), gp_Pnt2d(-tip, -30 * k), gp_Pnt2d(-seat, -18 * k)};
    b.path(Pen::Visible, tongue, false, kTimber);
    b.line(Pen::Visible, -seat, w, -seat, tongue.front().Y(), kTimber), b.line(Pen::Visible, -seat, -w, -seat, tongue.back().Y(), kTimber);
  } else {
    b.line(Pen::Visible, 0, -w, 0, w, kTimber);
  }
}
// How it is named there: the sizes given, and whether the rest is an example.
std::vector<std::string> spliceNames(const std::string& form, const WoodJoints& wood, const std::string& group) {
  const bool bow = woodJointBow(form);
  std::vector<std::string> cutAs{bow ? "鎌継ぎ" : "蟻継ぎ"};
  bool example = false;
  std::string sizes;
  for (const char* part : bow ? std::vector<const char*>{"_neck", "_head", "_seat"} : std::vector<const char*>{"_tail", "_seat"}) {
    const std::string v = wood.words(group + part);
    if (v.empty()) example = true;
    else sizes += (sizes.empty() ? "" : "・") + woodJointField(group + part)->brief + " " + v;
  }
  if (sizes.empty()) cutAs[0] += "（寸法は標準的な例）";
  else cutAs.push_back("（" + sizes + (example ? "。ほかは標準的な例" : "") + "）");
  return cutAs;
}

Figure sillJoint(const JointFigureInput& all) {
  JointFigureInput in = all;  // lane structfix1: what is at the joints
  if (all.jointColumnW > 0) in.columnW = all.jointColumnW;
  if (all.jointSillW > 0) in.sillW = all.jointSillW, in.sillD = all.jointSillD;
  if (all.jointFoundation.is_object()) in.foundation = all.jointFoundation, in.packing = in.foundation.value("packing_mm", 20.0);
  const double kMm = onPaper;
  Figure f;
  Sheet& s = f.s;
  const AnchorSpec& spec = in.anchor;
  const double cw = in.columnW / 2, off = in.jointOffset, left = -off - cw - 110, right = 330, sillTop = in.packing + in.sillD, bolt = 200;
  const StemShape stem = stemOf(in.foundation, spec.sillEmbed + 90);
  const double deep = std::min(spec.sillEmbed + 90, stem.known ? -stem.under : 1e9);
  const std::string chosen = in.sillKind.words.empty() ? in.joints : in.sillKind.words;  // lane stdspec3
  // (what is given may be no shape at all: 「告示1460号による金物」)
  const bool usual = !woodJointBow(chosen) && !woodJointTail(chosen, true) && !woodJointLapped(chosen) && chosen.find("金物工法") == std::string::npos;
  const std::string form = usual ? std::string(kUsualSplice) : chosen;
  const bool bow = woodJointBow(form), tail = !bow && woodJointTail(form, true);
  const auto& wood = in.wood;
  const double seat = bow || tail ? wood.number("sill_splice_seat").value_or(15) : 0;
  const doc::AnchorRod rod12 = doc::sillAnchorRod(spec, sillTop, 12, in.boltsSunk);
  const double nutAt = in.boltsSunk ? sillTop - doc::sillAnchorRecess(spec) : sillTop;
  f.concrete = true, f.barsOpen = barsOpen(in);
  // ---- from the side ----
  s.concrete({gp_Pnt2d(left, -deep), gp_Pnt2d(right, -deep), gp_Pnt2d(right, 0), gp_Pnt2d(left, 0)});
  s.line(Pen::Visible, left, 0, right, 0, kHeavy);
  s.breaks(gp_Pnt2d(left, -deep), gp_Pnt2d(left, 0)), s.breaks(gp_Pnt2d(right, -deep), gp_Pnt2d(right, 0)), s.breaks(gp_Pnt2d(left, -deep), gp_Pnt2d(right, -deep));
  packs(s, in, {-60.0, -off - 160});
  s.timberAlong(left, in.packing, right, sillTop, false, true);
  s.breaks(gp_Pnt2d(left, in.packing), gp_Pnt2d(left, sillTop)), s.breaks(gp_Pnt2d(right, in.packing), gp_Pnt2d(right, sillTop));
  if (const auto depth = bow || tail ? woodJointDepth(wood.words("sill_splice_depth"), in.sillD).value_or(in.sillD / 2) : std::optional<double>(); seat > 0 && depth) {  // the upper piece sits on the lower one
    s.line(Pen::Visible, 0, in.packing, 0, sillTop - *depth, kHeavy), s.line(Pen::Visible, -seat, sillTop - *depth, 0, sillTop - *depth, kHeavy);
    s.line(Pen::Visible, -seat, sillTop - *depth, -seat, sillTop, kHeavy);
  } else {
    s.line(Pen::Visible, 0, in.packing, 0, sillTop, kHeavy);
  }
  s.timberAlong(-off - cw, sillTop, -off + cw, sillTop + 130, true, true);
  s.breaks(gp_Pnt2d(-off - cw, sillTop + 130), gp_Pnt2d(-off + cw, sillTop + 130));
  {
    Sheet t{kMm};
    tenon(t, in, cw, sillTop, tenonOf(in, in.sillD), false, true);
    const double tw = tenonHalf(in, cw);
    hw::hide(s.view, {gp_Pnt2d(-off - tw, sillTop - tenonOf(in, in.sillD)), gp_Pnt2d(-off + tw, sillTop - tenonOf(in, in.sillD)), gp_Pnt2d(-off + tw, sillTop), gp_Pnt2d(-off - tw, sillTop)});
    add(s.view, std::move(t), -off, 0);
  }
  hw::put(s.view, hw::anchorSide(12, rod12.length, kMm), {gp_Pnt2d(bolt, -rod12.embed)});
  if (in.boltsSunk) recess(s, spec, bolt, sillTop, nutAt);
  hw::put(s.view, hw::washerSide(spec.washerThick, spec.washerWide), {gp_Pnt2d(bolt, nutAt), 90});
  hw::put(s.view, hw::nutSide(12), {gp_Pnt2d(bolt, nutAt + spec.washerThick), 90});
  s.dim(-off, sillTop + 130, 0, sillTop + 130, 0, 60), s.dim(0, sillTop + 130, bolt, sillTop + 130, 0, 60);
  s.centre(gp_Pnt2d(-off, -40), gp_Pnt2d(-off, sillTop + 170));
  s.dim(left, -rod12.embed, left, 0, -60, 0, "埋込み " + mm(rod12.embed));
  s.names({{gp_Pnt2d(-off + cw * 0.5, sillTop + 100), {timber("柱", in.columnKnown, in.columnW, in.columnW)}},
           {gp_Pnt2d(bolt + 4, nutAt + spec.washerThick + 5), {"六角ナット M12" + std::string(in.boltsSunk ? "（座掘り）" : ""), "角座金 " + spec.washer}},
           {gp_Pnt2d(right - 40, in.packing + in.sillD * 0.5), {timber("土台", in.sillKnown, in.sillW, in.sillD) + "（上木）"}},
           {gp_Pnt2d(45, in.packing / 2), {in.packingName + " " + mm(in.packing)}},
           {gp_Pnt2d(bolt, -120), {"アンカーボルト M12"}}},
          right + 8 * kMm, true, sillTop + 130);
  // ---- from above ----
  Sheet b{kMm};
  const double w = in.sillW / 2;
  b.timberAlong(left, -w, right, w, false, false);
  b.breaks(gp_Pnt2d(left, -w), gp_Pnt2d(left, w)), b.breaks(gp_Pnt2d(right, -w), gp_Pnt2d(right, w));
  spliceFromAbove(b, w, form, wood, "sill_splice");
  b.timberEnd(-off - cw, -cw, -off + cw, cw);
  hw::put(b.view, hw::washerFront(spec.washerWide, false, 14), {gp_Pnt2d(bolt, 0)});
  hw::put(b.view, hw::headFront(12), {gp_Pnt2d(bolt, 0)});
  b.names({{gp_Pnt2d(-seat, w * 0.55), bow || tail ? spliceNames(form, wood, "sill_splice") : std::vector<std::string>{"継手（形は注）"}}, {gp_Pnt2d(bolt + 14, -8), {"アンカーボルト（上木側）"}}}, right + 8 * kMm, true, w);
  const double down = under(s, b, -deep - 60 - w);
  add(s.view, std::move(b), 0, down);
  s.words(left, down - w - 3.5 * kMm, "上から見た図", 2.5, 0);
  f.title = "土台の継手・アンカーボルト";
  f.lines = {"継手 " + std::to_string(in.sillJoints) + " か所。形：" + form,
             "柱から " + mm(off) + " 先で継ぎ、上木側の継手から 200 にアンカーボルト。",
             "耐力壁の両端では、柱の芯から 200（国交省マニュアル 図3-41）",
             "アンカーボルト M12：" + (in.anchorBolts > 0 ? std::to_string(in.anchorBolts) + " 本、" : std::string()) + spec.sillWords() + (rod12.embed > spec.sillEmbed + 0.5 ? "。図の埋込みは " + mm(rod12.embed) + "（売っている長さ " + mm(rod12.length) + " から）" : "")};
  f.lines.insert(f.lines.begin() + 1, in.sillCutLines.begin(), in.sillCutLines.end());  // lane jointsize1
  if (usual) f.lines.push_back("要確認：土台の継手の形は 未入力（構造の仕様）。図は標準の腰掛け鎌継ぎ");
  if (const std::string line = wood.line("sill_splice"); !line.empty()) f.lines.push_back(line);
  if (!in.sillKind.conflict.empty()) f.lines.push_back("要確認：土台の継手の種類が違う。" + in.sillKind.conflict);
  tenonWarnings(in, cw, in.sillD - 10, false, f.lines);
  if (const auto neck = wood.number("sill_splice_neck"), head = wood.number("sill_splice_head"); bow && neck && head && seat + *neck + *head > off - tenonHalf(in, cw) + 1e-6)
    f.lines.push_back("注意：鎌の先（継手から " + mm(seat + *neck + *head) + "）が、柱のほぞ穴（継手から " + mm(off - tenonHalf(in, cw)) + "）に掛かる");
  if (stem.known && -stem.under < spec.sillEmbed) f.lines.push_back("注意：立上りと底盤の丈が、埋込み " + mm(spec.sillEmbed) + " に足りない");
  f.lines.insert(f.lines.end(), in.jointSizes.begin(), in.jointSizes.end());
  finish(f);
  return f;
}

// ---- a beam's splice (lane jointsize1), as the sill's: the piece over the post on the left, the other set on it ----
Figure beamSplice(const JointFigureInput::Splice& one) {
  const double kMm = onPaper;
  const WoodJointPlace& p = one.at;
  const WoodJoints& wood = p.joints;
  const std::string group = p.group;
  const bool usual = p.kind.words.empty();
  const std::string form = usual ? std::string(kUsualSplice) : p.kind.words;
  Figure f;
  Sheet& s = f.s;
  const bool bow = woodJointBow(form), tail = !bow && woodJointTail(form, true), lapped = !bow && !tail && woodJointLapped(form), chased = lapped && form.find("追") != std::string::npos;
  const auto lapGiven = wood.number(group + "_lap");
  const double d = p.d, w = p.w / 2, cw = p.post / 2, off = p.offset, lap = lapped ? lapGiven.value_or(3 * d) : 0;
  const double seat = bow || tail ? wood.number(group + "_seat").value_or(15) : 0;
  const double inner = seat + (bow ? wood.number(group + "_neck").value_or(70) + wood.number(group + "_head").value_or(50) : wood.number(group + "_tail").value_or(50));  // the tongue's end
  const double left = -std::max({p.post > 0 ? off + cw : 0.0, lap, bow || tail ? inner : 0.0, 150.0}) - 110, right = 330;
  // ---- from the side ----
  s.timberAlong(left, 0, right, d, false, false);
  s.breaks(gp_Pnt2d(left, 0), gp_Pnt2d(left, d)), s.breaks(gp_Pnt2d(right, 0), gp_Pnt2d(right, d));
  const auto depth = bow || tail ? woodJointDepth(wood.words(group + "_depth"), d).value_or(d / 2) : woodJointDepth(wood.words(group + "_depth"), d);
  if (lapped) {  // the upper piece's end at the left, the lower one's at u = 0
    const double high = d * (chased ? 0.62 : 0.8), low = d - high, step = chased ? d * 0.06 : 0;
    Points scarf{gp_Pnt2d(-lap, d), gp_Pnt2d(-lap, high)};
    if (chased) scarf.push_back(gp_Pnt2d(-lap / 2, d / 2 + step)), scarf.push_back(gp_Pnt2d(-lap / 2, d / 2 - step));
    scarf.push_back(gp_Pnt2d(0, low)), scarf.push_back(gp_Pnt2d(0, 0));
    s.path(Pen::Visible, scarf, false, kHeavy);
  } else if (seat > 0 && depth) {
    s.path(Pen::Visible, {gp_Pnt2d(0, 0), gp_Pnt2d(0, d - *depth), gp_Pnt2d(-seat, d - *depth), gp_Pnt2d(-seat, d)}, false, kHeavy);
  } else {
    s.line(Pen::Visible, 0, 0, 0, d, kHeavy);
  }
  if ((bow || tail) && depth) {  // the tongue within
    s.dashes(gp_Pnt2d(-seat, d - *depth), gp_Pnt2d(-inner, d - *depth)), s.dashes(gp_Pnt2d(-inner, d - *depth), gp_Pnt2d(-inner, d));
    if (woodJointDepth(wood.words(group + "_depth"), d)) s.dim(right, d - *depth, right, d, 60, 0);
  }
  if (p.post > 0) {
    s.timberAlong(-off - cw, -150, -off + cw, 0, true, false);
    s.breaks(gp_Pnt2d(-off - cw, -150), gp_Pnt2d(-off + cw, -150));
    s.line(Pen::Visible, -off - cw, 0, -off + cw, 0, kTimber);
    s.centre(gp_Pnt2d(-off, -190), gp_Pnt2d(-off, d + 40));
    if (off >= 1) s.dim(-off, d, 0, d, 0, 60);
  }
  if (lapped && lapGiven) s.dim(-lap, 0, 0, 0, 0, p.post > 0 ? -210 : -60);
  const bool clamp = p.fastening.find("かすがい") != std::string::npos;  // (chosen; how large and how many is not)
  if (clamp) hw::put(s.view, hw::clampFront(120), {gp_Pnt2d(0, (d - depth.value_or(d / 2)) / 2), 90});
  std::vector<Sheet::Name> names{{gp_Pnt2d(right - 60, d * 0.35), {p.roleName + " " + size(p.w, p.d)}}};
  const std::string shape = lapped ? chased ? "追掛け大栓継ぎ" : "台持ち継ぎ" : std::string();
  if (lapped) names.push_back({gp_Pnt2d(0, d * 0.12), {shape + (lapGiven ? "（段の寸法は形だけ）" : "（寸法は形だけの例）")}});
  if (p.post > 0) names.push_back({gp_Pnt2d(-off + cw * 0.5, -110), {p.postName + "（幅 " + mm(p.post) + "）"}});
  if (clamp) names.push_back({gp_Pnt2d(55, (d - depth.value_or(d / 2)) / 2), {"かすがい（寸法・本数は 未入力）"}});
  s.names(names, right + (depth ? 16 : 8) * kMm, true, d + 20);
  // ---- from above ----
  Sheet b{kMm};
  b.timberAlong(left, -w, right, w, false, false);
  b.breaks(gp_Pnt2d(left, -w), gp_Pnt2d(left, w)), b.breaks(gp_Pnt2d(right, -w), gp_Pnt2d(right, w));
  if (lapped) b.line(Pen::Visible, -lap, -w, -lap, w, kTimber), b.dashes(gp_Pnt2d(0, -w), gp_Pnt2d(0, w));
  else spliceFromAbove(b, w, form, wood, group);
  if (!lapped)
    b.names({{gp_Pnt2d(-seat, w * 0.55), bow || tail ? spliceNames(form, wood, group) : form.empty() ? std::vector<std::string>{"継手"} : std::vector<std::string>{"継手（形は注）"}}}, right + 8 * kMm, true, w);
  const double down = under(s, b, -(p.post > 0 ? 190.0 : 0.0) - (lapped && lapGiven ? 90.0 : 0.0) - 60 - w);
  add(s.view, std::move(b), 0, down);
  s.words(left, down - w - 3.5 * kMm, "上から見た図", 2.5, 0);
  f.title = "梁・桁の継手";
  const std::string upper = wood.words(group + "_upper");
  f.lines = {"継手 " + std::to_string(one.count) + " か所。形：" + form};
  if (usual) f.lines.push_back("要確認：梁・桁の継手の形は 未入力（構造の仕様）。図は標準の腰掛け鎌継ぎ");
  f.lines.insert(f.lines.end(), one.lines.begin(), one.lines.end());
  if (const std::string sizes = p.sizes(); !sizes.empty()) f.lines.push_back("梁・桁の継手：" + p.words());
  std::string open;
  for (const std::string& l : p.open) open += (open.empty() ? "" : "・") + l;
  if (!open.empty()) f.lines.push_back("梁の継手の寸法は 未入力：" + open);
  if (upper.empty()) f.lines.push_back("上木と下木の別は 未入力（図は、" + (p.post > 0 ? p.postName + "の側" : std::string("左")) + "を下木とした例）");
  if (bow || tail) f.lines.push_back("鎌・蟻の幅は形だけ");
  f.lines.push_back("緊結：" + (p.fastening.empty() ? std::string("未入力（部材の「継手の形・緊結」）") : p.fastening + (p.product.empty() ? "" : "　製品：" + p.product) +
                                                                                                     (clamp ? "" : "。金物の寸法・位置は図に描いていない")));
  if (!p.kind.conflict.empty()) f.lines.push_back("要確認：梁の継手の種類が違う。" + p.kind.conflict);
  finish(f);
  return f;
}

// ---- a beam's end ----------------------------------------------------------------------------------------------------------------
Figure beamEnd(const JointFigureInput& in, bool column) {
  const double kMm = onPaper;
  Figure f;
  Sheet& s = f.s;
  const double gw = column ? in.throughW : in.girderW, w = column && in.endThroughW > 0 ? in.endThroughW : in.endW, deep = column && in.endThroughD > 0 ? in.endThroughD : in.endD, out = 310;
  const int count = column ? in.endsOnThrough : in.endsOnBeams;
  const double foot = 4.5 + hw::nutHeight(12), sold = hw::strapLength(hw::kStrapPlate + gw + foot + 8), length = sold > 0 ? sold : hw::kStrapPlate + gw + foot + 12;
  const double end = gw + foot + std::min(12.0, length - hw::kStrapPlate - gw - foot), plate = length - end;  // the plate's far end, from the face
  const double rod = -std::min(60.0, deep / 3), hole = plate - hw::kStrapHole;
  const bool strap = count > 0;
  // ---- from the side: the member it ends on, cut ----
  if (column) {
    s.timberAlong(-gw, -deep - 110, 0, 130, true, true);
    s.breaks(gp_Pnt2d(-gw, -deep - 110), gp_Pnt2d(0, -deep - 110)), s.breaks(gp_Pnt2d(-gw, 130), gp_Pnt2d(0, 130));
  } else {
    s.timberEnd(-gw, -in.girderD, 0, 0);
  }
  const std::string group = column ? "through" : "beam_end";  // lane stdspec3
  const std::string& form = (column ? in.throughKind : in.endKind).words.empty() ? in.joints : (column ? in.throughKind : in.endKind).words;
  const bool housed = form.find("大入") != std::string::npos, tailed = !column && in.endKind.from == "given" && woodJointTail(form, false);
  const double housing = std::min(in.wood.number(group + "_housing").value_or(0), gw / 2), tailLong = tailed ? std::min(in.wood.number("beam_end_tail").value_or(0), gw - housing - 5) : 0;
  s.timberAlong(0, -deep, out, 0, false, false), s.breaks(gp_Pnt2d(out, -deep), gp_Pnt2d(out, 0));
  if (housing > 0) {  // the beam within the other, seen where that is cut
    const auto waist = column ? std::optional<double>() : woodJointDepth(in.wood.words("beam_end_waist_depth"), deep);
    const double under = -waist.value_or(deep);
    s.line(Pen::Visible, -housing, 0, -housing, under, kTimber), s.line(Pen::Visible, -housing, under, 0, under, kTimber);
  }
  if (strap) {
    hw::put(s.view, hw::strapFront(length, true, kMm), {gp_Pnt2d(plate, rod), 90});
    hw::put(s.view, hw::headFront(12), {gp_Pnt2d(hole, rod)});
    hw::put(s.view, hw::nailFront(hw::kZs50Head), {gp_Pnt2d(plate - hw::kStrapScrew, rod)});
    hw::put(s.view, hw::washerSide(4.5, 40), {gp_Pnt2d(-gw, rod), 180});
    hw::put(s.view, hw::nutSide(12), {gp_Pnt2d(-gw - 4.5, rod), 180});
  }
  const std::string beam = column ? "胴差・梁 " : "梁 ";
  std::vector<Sheet::Name> names{{gp_Pnt2d(out - 40, -deep * 0.72), {beam + (in.girderKnown ? size(w, deep) : std::string("（断面 未入力）"))}},
                                 {gp_Pnt2d(-gw * 0.3, column ? -deep - 70 : -in.girderD + 25), {column ? "通し柱 " + size(gw, gw) : "受け材 " + (in.girderKnown ? size(gw, in.girderD) : std::string("（断面 未入力）"))}},
                                 {gp_Pnt2d(2, -deep * 0.55), {housed ? housing > 0 ? "大入れ " + in.wood.words(group + "_housing") : std::string("大入れ（寸法は注）") : tailed ? std::string("蟻掛け（寸法は注）") : std::string("仕口（形は注）")}}};
  if (strap) {
    names.push_back({gp_Pnt2d(plate - 80, rod + 12), {"羽子板ボルト SB-F", "（同等以上）"}});
    names.push_back({gp_Pnt2d(hole + 5, rod), {"六角ボルト M12"}});
    names.push_back({gp_Pnt2d(plate - hw::kStrapScrew, rod - 3), {"スクリューくぎ ZS50"}});
  }
  s.names(names, out + 8 * kMm, true, column ? 130 : 40);
  // ---- from above (at a column: the same strap, not again) ----
  if (!column) {
  Sheet b{kMm};
  const double wide = w / 2 + 110;
  {
    b.timberAlong(-gw, -wide, 0, wide, true, false);
    b.breaks(gp_Pnt2d(-gw, -wide), gp_Pnt2d(0, -wide)), b.breaks(gp_Pnt2d(-gw, wide), gp_Pnt2d(0, wide));
  }
  b.timberAlong(0, -w / 2, out, w / 2, false, false), b.breaks(gp_Pnt2d(out, -w / 2), gp_Pnt2d(out, w / 2));
  const auto tailWide = in.wood.number("beam_end_tail_width");
  if (housing > 0) {
    b.line(Pen::Visible, -housing, -w / 2, -housing, w / 2, kTimber);
    for (const double side : {-1.0, 1.0}) b.line(Pen::Visible, -housing, side * w / 2, 0, side * w / 2, kTimber);
  } else {
    b.line(Pen::Visible, 0, -w / 2, 0, w / 2, kTimber);
  }
  if (tailLong > 0 && tailWide && *tailWide < w + 1e-6) {
    const double tip = -housing - tailLong, root = std::max(5.0, *tailWide / 2 - tailLong / 4);  // (the slope of a dovetail, about 1 : 4)
    b.path(Pen::Visible, {gp_Pnt2d(-housing, root), gp_Pnt2d(tip, *tailWide / 2), gp_Pnt2d(tip, -*tailWide / 2), gp_Pnt2d(-housing, -root)}, false, kTimber);
  }
  if (strap) {
    hw::put(b.view, hw::boltSide(12, w + 3.2 + 4.5 + hw::nutHeight(12) + 6, 30, kMm), {gp_Pnt2d(hole, w / 2 + 3.2), -90});
    hw::put(b.view, hw::washerSide(4.5, 40), {gp_Pnt2d(hole, -w / 2), -90});
    hw::put(b.view, hw::nutSide(12), {gp_Pnt2d(hole, -w / 2 - 4.5), -90});
    hw::put(b.view, hw::strapSide(length, kMm), {gp_Pnt2d(plate, w / 2), 90});
    hw::put(b.view, hw::washerSide(4.5, 40), {gp_Pnt2d(-gw, w / 2 + hw::kStrapAxis), 180});
    hw::put(b.view, hw::nutSide(12), {gp_Pnt2d(-gw - 4.5, w / 2 + hw::kStrapAxis), 180});
    b.names({{gp_Pnt2d(plate - 80, w / 2 + 2), {"板 3.2×40×130"}}, {gp_Pnt2d(hole + 6, -w / 2 - 9), {"六角ナット M12・角座金 W4.5×40"}}}, out + 8 * kMm, true, w / 2 + 20);
  }
  const double down = under(s, b, -std::max(deep, in.girderD) - 60 - wide);
  add(s.view, std::move(b), 0, down);
  s.words(-gw, down - wide - 3.5 * kMm, "上から見た図", 2.5, 0);
  }
  f.title = column ? "胴差・梁の端（通し柱）" : "梁の端（受け材の梁）";
  f.lines = {"梁端金物 " + std::to_string(count) + " か所" + (strap ? "（製品未選定。羽子板ボルトの例で描いた）" : "（金物はモデルに無い）") + (column ? "。金物の付け方は受け材の梁の図と同じ" : "。大梁に載る小梁・桁や胴差に付く梁とも同じ"),
             "材の上端はそろえて描いた。材ごとの高さの差は図に書いていない"};
  if (!column) f.lines.insert(f.lines.begin() + 1, "継手・仕口の構造方法：" + (in.joints.empty() ? std::string("未入力（構造の仕様）") : in.joints));
  if (const std::string line = in.wood.line(group); !line.empty()) f.lines.push_back(line);
  if (const std::string& other = (column ? in.throughKind : in.endKind).conflict; !other.empty()) f.lines.push_back("要確認：仕口の種類が違う。" + other);
  if (strap && column && w / 2 + hw::kStrapAxis > gw / 2 - 20) f.lines.push_back("注意：梁の幅 " + mm(w) + " では、ボルトが通し柱 " + mm(gw) + " の縁に寄る。柱の側の位置は 未入力");
  if (strap && sold <= 0) f.lines.push_back("羽子板ボルトの公開の長さ 280〜430 では届かない。長さは 未入力");
  const auto& others = column ? in.throughSizes : in.endSizes;
  f.lines.insert(f.lines.end(), others.begin(), others.end());
  finish(f);
  return f;
}

// ---- the roof's frame (小屋組) ----------------------------------------------------------------------------------------------------
// A timber along a slope: (0, 0) on its underside, from x0 to x1 along it, turned by `angle` (radians). Goes over what is there.
void timberTurned(Sheet& s, const gp_Pnt2d& at, double angle, double x0, double x1, double y0, double y1, double cutLeft = -1e9, double cutRight = 1e9) {
  Sheet t{s.kMm};
  t.timberAlong(x0, y0, x1, y1, false, false);
  const double c = std::cos(angle), n = std::sin(angle);
  const auto move = [&](const gp_Pnt2d& p) { return gp_Pnt2d(at.X() + p.X() * c - p.Y() * n, at.Y() + p.X() * n + p.Y() * c); };
  for (Item& i : t.view.items)
    for (gp_Pnt2d& p : i.points) p = move(p);
  // An end cut plumb: nothing beyond it.
  const auto beyond = [&](double u0, double u1) { hw::hide(t.view, {gp_Pnt2d(u0, -1e5), gp_Pnt2d(u1, -1e5), gp_Pnt2d(u1, 1e5), gp_Pnt2d(u0, 1e5)}); };
  if (cutLeft > -1e8) beyond(-1e5, cutLeft);
  if (cutRight < 1e8) beyond(cutRight, 1e5);
  Points loop{move(gp_Pnt2d(x0, y0)), move(gp_Pnt2d(x1, y0)), move(gp_Pnt2d(x1, y1)), move(gp_Pnt2d(x0, y1))};
  if (cutRight < 1e8 || cutLeft > -1e8) {
    const bool right = cutRight < 1e8;
    const double u = right ? cutRight : cutLeft;
    const auto on = [&](double y) { const double x = (u - at.X() + y * n) / c; return move(gp_Pnt2d(x, y)); };
    loop = right ? Points{loop[0], on(y0), on(y1), loop[3]} : Points{on(y0), loop[1], loop[2], on(y1)};
  }
  hw::hide(s.view, loop);
  add(s.view, std::move(t), 0, 0);
}
// A timber cut across, its top not level (planed to the rafters).
void timberCut(Sheet& s, const Points& loop) {
  hw::hide(s.view, loop);
  s.path(Pen::Visible, loop, true, kHeavy);
  s.mark(loop, draw::MarkOf::Timber);
}

struct RafterTie {
  bool saddle = false, drawn = true;
  double strap = 0;        // the twist strap's length
  std::string name, words;
  std::vector<std::string> warn;
};
RafterTie rafterTieOf(const JointFigureInput& in) {
  RafterTie t;
  const double plumb = in.rafter.d * std::sqrt(1 + in.roofSlope * in.roofSlope);
  const bool fits = hw::saddleFits(in.rafter.w, plumb), given = !in.rafterTie.empty();
  const auto has = [&](const char* s) { return in.rafterTie.find(s) != std::string::npos; };
  t.strap = hw::twistLength(plumb);
  for (const auto& [name, length] : {std::pair{"ST-15", 150.0}, {"ST-12", 120.0}, {"ST-9", 90.0}, {"ST-09", 90.0}})
    if (has(name)) {
      if (length / 2 > plumb) t.warn.push_back("注意：" + std::string(name) + " の上端が垂木の上から出る");
      t.strap = length;
      break;
    }
  const bool twist = has("ひねり") || has("ST-");
  if (!given) t.saddle = fits;
  else if (has("くら") || has("鞍")) t.saddle = true;
  else if (!twist) t.drawn = false;
  if (t.drawn && !t.saddle && t.strap <= 0) t.drawn = false;
  if (!t.drawn) {
    t.name = given ? in.rafterTie : "留め付け 未入力";
    t.words = given ? "留め付け：" + in.rafterTie + "（入力。形は製品の図による）" : "留め付け：未入力（構造の仕様）";
    return t;
  }
  t.name = t.saddle ? "くら金物 SS" : "ひねり金物 " + std::string(t.strap > 130 ? "ST-15" : t.strap > 100 ? "ST-12" : "ST-9");
  t.words = "留め付け：" + (given ? in.rafterTie + "（入力）" : t.name + "（未入力のため標準の例。ひねり金物等、同等以上）") + "。太めくぎ ZN40 " + (t.saddle ? "7" : t.strap > 130 ? "6" : "4") + " 本";
  if (t.saddle && !fits) t.warn.push_back("注意：垂木 " + size(in.rafter.w, in.rafter.d) + " は、くら金物 SS の幅 50・脚 100 に納まらない");
  if (!t.saddle && in.roofSlope < 0.5 - 1e-6) t.warn.push_back("注意：桁の芯を峠にする時、ひねり金物の資料は勾配 5/10 以上としている");
  return t;
}
void putTie(Sheet& s, const RafterTie& t, double u, double v, double plumb, double slope, double room, bool mirror) {  // from the side, at the bearer's face
  if (!t.drawn) return;
  if (t.saddle) hw::put(s.view, hw::saddleSide(plumb, slope, room), {gp_Pnt2d(u, v), 0, mirror});
  else hw::put(s.view, hw::twistStrap(t.strap), {gp_Pnt2d(u + (mirror ? 0.8 : -0.8), v), 180});
}
std::string slopeText(double slope) { return sizeText(slope * 10) + "/10"; }
constexpr const char* kPeak = "垂木の下端は、受ける材の上端の芯を通る（モデルと同じ）。外の角は勾配なりに削る（標準の例）";

// The rafters on the eave beam: from the side, and from outside.
Figure rafterAtEave(const JointFigureInput& in, const std::vector<std::string>& sizes) {
  Figure f;
  Sheet& s = f.s;
  const double k = in.roofSlope, a = std::atan(k), w = in.eave.w / 2, plumb = in.rafter.d * std::sqrt(1 + k * k), deep = std::min(in.eave.d, 330.0);
  const RafterTie tie = rafterTieOf(in);
  const bool whole = deep >= in.eave.d - 1e-6;
  timberTurned(s, gp_Pnt2d(0, 0), a, -250, 270, 0, in.rafter.d);
  const auto on = [&](double x, double y) { return gp_Pnt2d(x * std::cos(a) - y * std::sin(a), x * std::sin(a) + y * std::cos(a)); };
  s.breaks(on(-250, 0), on(-250, in.rafter.d)), s.breaks(on(270, 0), on(270, in.rafter.d));
  timberCut(s, {gp_Pnt2d(-w, -deep), gp_Pnt2d(w, -deep), gp_Pnt2d(w, 0), gp_Pnt2d(0, 0), gp_Pnt2d(-w, -k * w)});
  if (!whole) s.breaks(gp_Pnt2d(-w, -deep), gp_Pnt2d(w, -deep));
  putTie(s, tie, -w, -k * w, plumb, k, in.eave.d - k * w, false);
  const double column = 300;
  std::vector<Sheet::Name> names{{on(200, in.rafter.d * 0.6), {"垂木 " + size(in.rafter.w, in.rafter.d)}}, {gp_Pnt2d(w * 0.5, -deep * 0.7), {"軒桁 " + size(in.eave.w, in.eave.d)}}};
  if (tie.drawn) names.push_back({gp_Pnt2d(-w - (tie.saddle ? 0.6 : 0.8), -k * w - 35), {tie.name, "（同等以上）"}});
  s.names(names, column, true, std::max(on(270, in.rafter.d).Y(), 40.0));
  // ---- from outside: the rafter cut just off the beam's face ----
  Sheet b{onPaper};
  const double half = 170, rw = in.rafter.w / 2;
  b.timberAlong(-half, -deep, half, 0, false, false);
  b.breaks(gp_Pnt2d(-half, -deep), gp_Pnt2d(-half, 0)), b.breaks(gp_Pnt2d(half, -deep), gp_Pnt2d(half, 0));
  if (!whole) b.breaks(gp_Pnt2d(-half, -deep), gp_Pnt2d(half, -deep));
  if (k * w > 1) b.line(Pen::Visible, -half, k * w, half, k * w, kThin);  // its top's middle, behind
  b.timberEnd(-rw, 0, rw, plumb);
  if (tie.drawn) {
    if (tie.saddle) hw::put(b.view, hw::saddleFront(plumb, in.eave.d - k * w), {gp_Pnt2d(0, 0)});
    else hw::put(b.view, hw::twistStrap(tie.strap), {gp_Pnt2d(rw + 0.8, 0)});
    b.names({{gp_Pnt2d(tie.saddle ? 26 + 57 * std::tan(kPi / 12) : rw + 4, tie.saddle ? -60 : -tie.strap / 2 + 12), {"太めくぎ ZN40"}}, {gp_Pnt2d(rw * 0.4, plumb * 0.6), {"垂木の切り口"}}}, half + 8 * onPaper, true, plumb);
  } else {
    b.names({{gp_Pnt2d(rw * 0.4, plumb * 0.6), {"垂木の切り口"}}}, half + 8 * onPaper, true, plumb);
  }
  const double down = under(s, b, -deep - 70 - plumb);
  add(s.view, std::move(b), 0, down);
  s.words(-half, down - deep - 3.5 * onPaper, "外から見た図", 2.5, 0);
  f.title = "垂木と軒桁";
  f.lines = {"垂木 " + std::to_string(in.rafter.count) + " 本、勾配 " + slopeText(k) + (in.slopeAlike < in.rafter.count ? "（一番多い物、" + std::to_string(in.slopeAlike) + " 本）" : ""), tie.words, kPeak};
  f.lines.insert(f.lines.end(), tie.warn.begin(), tie.warn.end());
  f.lines.insert(f.lines.end(), sizes.begin(), sizes.end());
  finish(f);
  return f;
}
// The rafters on a 母屋 and on the 棟木, from the side.
// `pair`: two that meet over it; else the one alone, its end over the 棟木's middle.
Figure rafterAbove(const JointFigureInput& in, bool ridge, bool pair, const std::vector<std::string>& sizes) {
  Figure f;
  Sheet& s = f.s;
  const auto& m = ridge ? in.ridge : in.purlin;
  const double k = in.roofSlope, a = std::atan(k), w = m.w / 2, d = in.rafter.d, plumb = d * std::sqrt(1 + k * k), deep = std::min(m.d, 330.0), reach = 230;
  const auto on = [&](double x, double y) { return gp_Pnt2d(x * std::cos(a) - y * std::sin(a), x * std::sin(a) + y * std::cos(a)); };
  RafterTie tie = rafterTieOf(in);
  if (ridge) {
    // Two rafters that meet over its middle: each its own strap.
    const double extra = d * k + 5;
    timberTurned(s, gp_Pnt2d(0, 0), a, -reach, extra, 0, d, -1e9, 0);
    if (pair) timberTurned(s, gp_Pnt2d(0, 0), -a, -extra, reach, 0, d, 0, 1e9);
    s.line(Pen::Visible, 0, 0, 0, plumb, kTimber);
    s.breaks(on(-reach, 0), on(-reach, d));
    if (pair) s.breaks(gp_Pnt2d(-on(-reach, 0).X(), on(-reach, 0).Y()), gp_Pnt2d(-on(-reach, d).X(), on(-reach, d).Y()));
    timberCut(s, {gp_Pnt2d(-w, -deep), gp_Pnt2d(w, -deep), gp_Pnt2d(w, -k * w), gp_Pnt2d(0, 0), gp_Pnt2d(-w, -k * w)});
    if (pair) putTie(s, tie, w, -k * w, plumb, k, m.d - k * w, true);
  } else {
    timberTurned(s, gp_Pnt2d(0, 0), a, -reach, reach, 0, d);
    s.breaks(on(-reach, 0), on(-reach, d)), s.breaks(on(reach, 0), on(reach, d));
    timberCut(s, {gp_Pnt2d(-w, -deep), gp_Pnt2d(w, -deep), gp_Pnt2d(w, 0), gp_Pnt2d(0, 0), gp_Pnt2d(-w, -k * w)});
  }
  putTie(s, tie, -w, -k * w, plumb, k, m.d - k * w, false);
  std::vector<Sheet::Name> names{{ridge && !pair ? on(-150, d * 0.6) : ridge ? gp_Pnt2d(-on(-150, d * 0.6).X(), on(-150, d * 0.6).Y()) : on(170, d * 0.6), {"垂木 " + size(in.rafter.w, d)}},
                                 {gp_Pnt2d(w * 0.5, -deep * 0.75), {(ridge ? "棟木 " : "母屋 ") + size(m.w, m.d)}}};
  if (tie.drawn) names.push_back({gp_Pnt2d((ridge && pair ? w : -w) + (ridge && pair ? 0.6 : -0.6), -k * w - 35), {tie.name}});
  s.names(names, 260, true, std::max(plumb, ridge ? plumb : on(reach, d).Y()));
  f.title = ridge ? "垂木と棟木" : "垂木と母屋";
  f.lines = {(ridge ? "棟木 " : "母屋 ") + std::to_string(m.count) + " 本。留め付けは「垂木と軒桁」と同じ" + (in.rafterTie.empty() ? "（未入力のため標準の例）" : "金物で描いた"),
             !ridge ? "外側（軒の側）の面に留める" : pair ? "垂木は棟木の芯で突き付け、両側をそれぞれ留める" : "垂木は棟木の片側だけに掛かる"};
  f.lines.insert(f.lines.end(), sizes.begin(), sizes.end());
  finish(f);
  return f;
}
// Lane structfix1: a 登り梁 on the 桁 (rising to the right) or on the 棟木, where the model has it: how deep it is let in is the model's.
Figure slopedBeamEnd(const JointFigureInput::Slope& j) {
  Figure f;
  Sheet& s = f.s;
  const bool ridge = j.under == "ridge", stops = ridge ? j.joint == "butt" : j.joint == "ookire" || j.joint == "arms";
  const double k = j.slope, a = std::atan(k), w = j.bearer.w / 2, d = j.top.d, deep = std::min(j.bearer.d, 330.0), reach = 300, extra = d * k + 5;
  const gp_Pnt2d seat(0, -j.sink);
  const auto on = [&](double x, double y, double side = 1) { return gp_Pnt2d(side * (x * std::cos(a) - y * std::sin(a)), seat.Y() + x * std::sin(a) + y * std::cos(a)); };
  if (ridge) {
    const double end = stops ? -w : j.pair ? 0 : w;
    timberTurned(s, seat, a, -reach, extra + w, 0, d, -1e9, end);
    s.breaks(on(-reach, 0), on(-reach, d));
    const double face = end * k;  // the underside's height at the end, over the seat
    s.line(Pen::Visible, end, seat.Y() + face, end, seat.Y() + face + d * std::sqrt(1 + k * k), kTimber);
    if (j.pair) {
      timberTurned(s, seat, -a, -extra - w, reach, 0, d, -end, 1e9);
      s.breaks(on(-reach, 0, -1), on(-reach, d, -1));
      if (stops) s.line(Pen::Visible, -end, seat.Y() + face, -end, seat.Y() + face + d * std::sqrt(1 + k * k), kTimber);
    }
  } else {
    if (stops) {
      timberTurned(s, seat, a, -extra - w, reach, 0, d, w, 1e9);
      s.line(Pen::Visible, w, seat.Y() + w * k, w, seat.Y() + w * k + d * std::sqrt(1 + k * k), kTimber);
    } else {
      timberTurned(s, seat, a, -reach, reach, 0, d);
      s.breaks(on(-reach, 0), on(-reach, d));
    }
    s.breaks(on(reach, 0), on(reach, d));
  }
  timberCut(s, {gp_Pnt2d(-w, -deep), gp_Pnt2d(w, -deep), gp_Pnt2d(w, 0), gp_Pnt2d(-w, 0)});
  if (deep < j.bearer.d - 1e-6) s.breaks(gp_Pnt2d(-w, -deep), gp_Pnt2d(w, -deep));
  const std::string form = ridge ? stops ? "棟木に突き付け" : j.joint == "on_ridge" ? "棟木に乗せる" : "仕口の形 未入力"
                           : j.joint == "watariago" ? "渡り腮" : j.joint == "ookire" ? "大入れ蟻掛け" : j.joint == "arms" ? "桁の内側で止め、軒は腕木" : j.joint == "nosekake" ? "乗せ掛け" : "仕口の形 未入力";
  s.names({{ridge && j.pair ? on(-190, d * 0.6, -1) : on(ridge ? -190 : 220, d * 0.6), {"登り梁 " + size(j.top.w, j.top.d)}},
           {gp_Pnt2d(w * 0.5, -deep * 0.75), {(ridge ? "棟木 " : "桁 ") + size(j.bearer.w, j.bearer.d)}},
           {gp_Pnt2d(stops ? (ridge ? -w : w) : w * 0.7, stops ? seat.Y() + 0.4 * d : -std::max(2.0, j.sink * 0.3)), {form}}},
          320, true, std::max(on(ridge ? 0 : reach, d).Y(), 60.0));
  f.title = ridge ? "登り梁と棟木" : "登り梁と桁";
  f.lines = {std::to_string(j.top.count) + " か所、勾配 " + slopeText(k), "仕口：" + form, "留め付け：" + (j.hardware.empty() ? std::string("未入力（登り梁の金物）") : j.hardware + "（入力。形は製品の図による。図に描いていない）")};
  if (!stops) f.lines.push_back(std::string(ridge ? "棟木" : "桁") + "の芯で、その上端は登り梁の下端より " + mm(std::abs(j.sink)) + (j.sink >= 0 ? " 上" : " 下") + "（モデルの位置）。欠き込みの形は例");
  f.lines.insert(f.lines.end(), j.sizes.begin(), j.sizes.end());
  finish(f);
  return f;
}
// A rafter's upper end on the 垂木掛け on the wall of the storey over it.
Figure rafterOnHanger(const JointFigureInput& in, const JointFigureInput::Slope& j) {
  Figure f;
  Sheet& s = f.s;
  const double k = j.slope, a = std::atan(k), w = j.bearer.w / 2, d = j.top.d, reach = 300, plumb = d * std::sqrt(1 + k * k), cw = in.columnW, foot = -j.bearer.d - 110, head = w * k - j.sink + plumb + 120;
  const gp_Pnt2d seat(0, -j.sink);
  const auto on = [&](double x, double y) { return gp_Pnt2d(x * std::cos(a) - y * std::sin(a), seat.Y() + x * std::sin(a) + y * std::cos(a)); };
  s.timberAlong(w, foot, w + cw, head, true, false);
  s.breaks(gp_Pnt2d(w, foot), gp_Pnt2d(w + cw, foot)), s.breaks(gp_Pnt2d(w, head), gp_Pnt2d(w + cw, head));
  timberTurned(s, seat, a, -reach, d * k + w + 5, 0, d, -1e9, w);
  s.breaks(on(-reach, 0), on(-reach, d));
  s.line(Pen::Visible, w, seat.Y() + w * k, w, seat.Y() + w * k + plumb, kTimber);
  timberCut(s, {gp_Pnt2d(-w, -j.bearer.d), gp_Pnt2d(w, -j.bearer.d), gp_Pnt2d(w, std::min(0.0, w * k - j.sink)), gp_Pnt2d(-w, std::min(0.0, -w * k - j.sink))});
  s.names({{on(-120, d * 0.6), {"垂木 " + size(j.top.w, d)}}, {gp_Pnt2d(w * 0.4, -j.bearer.d * 0.6), {"垂木掛け " + size(j.bearer.w, j.bearer.d)}}, {gp_Pnt2d(w + cw * 0.6, head - 30), {"上の階の柱・間柱"}}},
          w + cw + 8 * onPaper, true, head);
  f.title = "垂木と垂木掛け";
  f.lines = {"垂木の上の端 " + std::to_string(j.top.count) + " か所、勾配 " + slopeText(k), "垂木掛けは上の階の壁の柱・間柱の面に付け、垂木を載せる。くぎ・ねじはモデルに無いので描いていない"};
  f.lines.insert(f.lines.end(), j.sizes.begin(), j.sizes.end());
  finish(f);
  return f;
}
// A 小屋束 between the 小屋梁 and the 母屋 or 棟木: along the beam; the 母屋 cut.
Figure roofPostEnds(const JointFigureInput& all) {
  JointFigureInput in = all;
  if (all.postUnder.count > 0) in.roofBeam = all.postUnder;
  Figure f;
  Sheet& s = f.s;
  const bool onPurlin = in.postOver.count > 0 ? !in.postRidge : in.purlin.count > 0;
  const auto& top = in.postOver.count > 0 ? in.postOver : onPurlin ? in.purlin : in.ridge;
  const double pw = in.roofPost.w / 2, beam = std::min(in.roofBeam.d, 300.0), high = 330, half = 230, foot = tenonOf(in, in.roofBeam.d), head = std::min(tenonOf(in, top.d), top.d - 20);
  const bool whole = beam >= in.roofBeam.d - 1e-6;
  const auto spike = [&](double joint, double deep, bool up) {  // the 短ほぞ, seen where its member is cut or through its face
    const double d = up ? 1 : -1, t = pw * 0.8;
    const Points loop{gp_Pnt2d(-t, joint), gp_Pnt2d(-t, joint + d * deep), gp_Pnt2d(t, joint + d * deep), gp_Pnt2d(t, joint)};
    for (std::size_t i = 0; i + 1 < loop.size(); ++i) s.dashes(loop[i], loop[i + 1]);
  };
  s.timberAlong(-half, -beam, half, 0, false, false);
  s.breaks(gp_Pnt2d(-half, -beam), gp_Pnt2d(-half, 0)), s.breaks(gp_Pnt2d(half, -beam), gp_Pnt2d(half, 0));
  if (!whole) s.breaks(gp_Pnt2d(-half, -beam), gp_Pnt2d(half, -beam));
  s.timberAlong(-pw, 0, pw, 150, true, false), s.timberAlong(-pw, 180, pw, high, true, false);
  s.breaks(gp_Pnt2d(-pw, 150), gp_Pnt2d(pw, 150)), s.breaks(gp_Pnt2d(-pw, 180), gp_Pnt2d(pw, 180));
  s.line(Pen::Visible, -pw, 0, pw, 0, kTimber);
  if (top.count > 0) s.timberEnd(-top.w / 2, high, top.w / 2, high + top.d);
  else s.breaks(gp_Pnt2d(-pw, high), gp_Pnt2d(pw, high));
  spike(0, foot, false);
  hw::put(s.view, hw::cornerSide(), {gp_Pnt2d(pw, 0)});
  if (top.count > 0) spike(high, head, true), hw::put(s.view, hw::cornerFront(), {gp_Pnt2d(0, high), 180});
  std::vector<Sheet::Name> names{{gp_Pnt2d(half - 40, -beam * 0.75), {"小屋梁 " + size(in.roofBeam.w, in.roofBeam.d)}},
                                 {gp_Pnt2d(pw - 8, 215), {"小屋束 " + size(in.roofPost.w, in.roofPost.d)}},
                                 {gp_Pnt2d(pw + 20, 26), {"コーナー金物 CP・ZS", "（同等以上）"}},
                                 {gp_Pnt2d(pw + 41.5, -60), {"専用ねじ STS・HC90"}},
                                 {gp_Pnt2d(pw * 0.8, -foot * 0.7), {in.wood.words("post_tenon").empty() ? std::string("短ほぞ（標準の例）") : "短ほぞ 長さ " + in.wood.words("post_tenon")}}};
  if (top.count > 0) names.push_back({gp_Pnt2d(top.w / 2 - 10, high + top.d * 0.7), {(onPurlin ? "母屋 " : "棟木 ") + size(top.w, top.d)}}), names.push_back({gp_Pnt2d(18, high - 40), {"コーナー金物 CP・ZS"}});
  s.names(names, half + 8 * onPaper, true, high + top.d);
  f.title = "小屋束の上と下";
  f.lines = {"小屋束 " + std::to_string(in.roofPost.count) + " 本", "上下とも 短ほぞ差し・コーナー金物 CP・ZS（未入力のため標準の例。同等以上）。柱の側は専用ねじ STS・C65、横架材の側は STS・HC90 を 3 本ずつ",
             "上の金物は、母屋・棟木の長さの方向の面に付ける"};
  if (const std::string line = in.wood.line("post"); !line.empty()) f.lines.push_back(line);
  f.lines.insert(f.lines.end(), in.postSizes.begin(), in.postSizes.end());
  finish(f);
  return f;
}
// A 鋼製 火打 at a corner, from above (lane jointdraw2): the 火打金物 HB, its bolts 990 apart, each through a beam from its inner face.
Figure cornerSteelEnds(const JointFigureInput& in) {
  Figure f;
  Sheet& s = f.s;
  const double w = in.eave.w / 2, r = hw::kCornerHoles / std::sqrt(2.0), t = hw::kCornerPlate, bend = 30, tail = 40, thick = 22, end = w + r + 170;  // (bend, tail, thick: a usual form)
  s.timberAlong(-w, w, w, end, true, false), s.timberAlong(-w, -w, end, w, false, false);
  s.breaks(gp_Pnt2d(-w, end), gp_Pnt2d(w, end)), s.breaks(gp_Pnt2d(end, -w), gp_Pnt2d(end, w));
  s.line(Pen::Visible, -w, -w, -w, w, kTimber);
  const double p = w + r - bend, k = thick / std::sqrt(2.0);
  s.path(Pen::Visible, {gp_Pnt2d(p, w + t), gp_Pnt2d(w + t, p), gp_Pnt2d(w + t + k * 0.4, p + k), gp_Pnt2d(p + k, w + t + k * 0.4)}, true, 0.25);
  for (const bool swap : {false, true}) {
    const auto at = [&](double x, double y) { return swap ? gp_Pnt2d(y, x) : gp_Pnt2d(x, y); };
    const double u = w + r, turn = swap ? 0 : 90;
    s.path(Pen::Visible, {at(p, w), at(u + tail, w), at(u + tail, w + t), at(p, w + t)}, true, 0.25);
    s.dashes(at(u - 6, -w), at(u - 6, w)), s.dashes(at(u + 6, -w), at(u + 6, w));
    hw::put(s.view, hw::washerSide(4.5, 40), {at(u, -w - 4.5), turn});
    hw::put(s.view, hw::boltSide(12, 4.5, 0, s.kMm), {at(u, -w - 4.5), turn});
    hw::put(s.view, hw::washerSide(2.3, 30), {at(u, w + t), turn});
    hw::put(s.view, hw::nutSide(12), {at(u, w + t + 2.3), turn});
  }
  s.names({{gp_Pnt2d(w + r + 4, w + t + 8), {"六角ボルト・ナット M12", "小型角座金 W2.3×30"}},
           {gp_Pnt2d(w + r * 0.5 + 8, w + r * 0.5 + 8), {"火打金物 HB", "（同等以上）"}},
           {gp_Pnt2d(w + r + 14, -w - 2), {"角座金 W4.5×40"}},
           {gp_Pnt2d(end - 30, w * 0.4), {"軒桁・梁 " + size(in.eave.w, in.eave.d)}}},
          end + 8 * kJointScale, true, end);
  s.dim(0, -w, w + r, -w, 0, -60);
  f.title = "鋼製火打の端（上から見た図）";
  f.lines = {"火打 " + std::to_string(in.cornerBrace.count) + " か所。火打金物 HB：ボルトの間 990、各端に平くぎ ZF55 3 本", "構造の仕様：" + in.cornerSpec};
  if (in.cornerRun > 0 && std::abs(in.cornerRun - w - r) > 15) f.lines.push_back("注意：伏図の火打（木の材でモデルにある）は隅の芯から " + mm(in.cornerRun) + "。HB の位置とは違う");
  finish(f);
  return f;
}
// A 火打梁 at a corner, from above.
Figure cornerBraceEnds(const JointFigureInput& in) {
  Figure f;
  Sheet& s = f.s;
  const double w = in.eave.w / 2, bw = in.cornerBrace.w, d = in.cornerRun, off = bw / 2 * std::sqrt(2.0), end = d + bw + 60;
  s.timberAlong(-w, w, w, end, true, false), s.timberAlong(-w, -w, end, w, false, false);
  s.breaks(gp_Pnt2d(-w, end), gp_Pnt2d(w, end)), s.breaks(gp_Pnt2d(end, -w), gp_Pnt2d(end, w));
  s.line(Pen::Visible, -w, -w, -w, w, kTimber);
  {
    // Its middle line from (d, 0) to (0, d), both ends cut on the beams' faces.
    Sheet t{s.kMm};
    timberTurned(t, gp_Pnt2d(d, 0), 3 * kPi / 4, -200, d * std::sqrt(2.0) + 200, -bw / 2, bw / 2);
    hw::hide(t.view, {gp_Pnt2d(-1e4, -1e4), gp_Pnt2d(w, -1e4), gp_Pnt2d(w, 1e4), gp_Pnt2d(-1e4, 1e4)});
    hw::hide(t.view, {gp_Pnt2d(-1e4, -1e4), gp_Pnt2d(1e4, -1e4), gp_Pnt2d(1e4, w), gp_Pnt2d(-1e4, w)});
    add(s.view, std::move(t), 0, 0);
  }
  const double u = d - w, seat = w + off - 20;  // the bolt's line; where its washer sits, let into the brace
  for (const bool swap : {false, true}) {
    const auto at = [&](double x, double y) { return swap ? gp_Pnt2d(y, x) : gp_Pnt2d(x, y); };
    const double turn = swap ? 0 : 90;
    const double outer = u + (w + off - seat);
    const Points notch{at(u - 22, seat), at(outer, seat), at(u - 22, w + off + 22)};
    hw::hide(s.view, notch);
    s.path(Pen::Visible, {notch[2], notch[0], notch[1]}, false, kTimber);
    s.dashes(at(u - 6, -w), at(u - 6, seat)), s.dashes(at(u + 6, -w), at(u + 6, seat));
    hw::put(s.view, hw::boltSide(12, 4.5, 0, s.kMm), {at(u, -w - 4.5), turn});
    hw::put(s.view, hw::washerSide(4.5, 40), {at(u, -w - 4.5), turn});
    hw::put(s.view, hw::washerSide(4.5, 40), {at(u, seat), turn});
    hw::put(s.view, hw::nutSide(12), {at(u, seat + 4.5), turn});
  }
  s.names({{gp_Pnt2d(u + 8, seat + 10), {"六角ナット M12", "角座金 W4.5×40"}},
           {gp_Pnt2d(d * 0.5 + bw * 0.2, d * 0.5 + bw * 0.2), {"火打梁 " + size(bw, in.cornerBrace.d)}},
           {gp_Pnt2d(u + 6, -w * 0.4), {"六角ボルト M12"}},
           {gp_Pnt2d(end - 30, w * 0.4), {"軒桁・梁 " + size(in.eave.w, in.eave.d)}}},
          end + 8 * onPaper, true, end);
  s.dim(0, -w, d, -w, 0, -60);
  s.centre(gp_Pnt2d(d, 0), gp_Pnt2d(0, d));
  f.title = "火打梁の端（上から見た図）";
  f.lines = {"火打梁 " + std::to_string(in.cornerBrace.count) + " 本", "かたぎ大入れ・六角ボルト締め（未入力のため標準の例。同等以上）。大入れの深さは描いていない。ボルトの向きと位置は標準的な例"};
  if (!in.cornerSpec.empty()) f.lines.push_back("構造の仕様：" + in.cornerSpec);
  f.lines.insert(f.lines.end(), in.cornerSizes.begin(), in.cornerSizes.end());
  if (bw < 90 - 0.5 || in.cornerBrace.d < 90 - 0.5) f.lines.push_back("注意：住宅の標準仕様の木の火打梁は 90×90 以上");
  finish(f);
  return f;
}
}  // namespace

int holdDownBolts(const std::string& mark) {
  return mark == "(へ)" ? 2 : mark == "(と)" || mark == "(ぬ)" ? 3 : mark == "(ち)" ? 4 : mark == "(り)" ? 5 : 0;
}
bool strapMark(const std::string& mark) { return mark == "(に)" || mark == "(ほ)"; }

std::vector<ColumnEndPart> columnEndParts(const JointFigureInput& in, const std::vector<JointUse>& uses) {
  std::vector<ColumnEndPart> parts;
  // The hold-down used most at the sills whole, first; then the feet, then the beams' ends.
  const JointUse* whole = nullptr;
  for (const JointUse& u : uses)
    if (holdDownBolts(u.mark) > 0 && u.feet.size() > (whole ? whole->feet.size() : 0)) whole = &u;
  const auto only = [](JointUse u, bool sill) {
    if (sill) u.heads.clear(), u.upperFeet.clear();
    else u.feet.clear();
    return u;
  };
  bool any = false;
  for (const JointUse& u : uses) any = any || !u.mark.empty();
  if (whole) parts.push_back({in, only(*whole, true), true, true, {}});
  for (const bool sill : {true, false})
    for (auto it = uses.rbegin(); it != uses.rend(); ++it) {  // the strong ones first, as large as they are
      const JointUse& u = *it;
      if (sill && &u == whole) continue;
      if (sill ? u.feet.empty() : u.heads.empty() && u.upperFeet.empty()) {
        if (any || !u.mark.empty()) continue;  // (no N value at all: both ends with their metal not decided)
      }
      parts.push_back({in, only(u, sill), sill, false, {}});
    }
  return parts;
}

std::vector<draw::View> columnEndFigures(const JointFigureInput& in, const std::vector<JointUse>& uses, int& number) {
  return columnEndFigures(in, columnEndParts(in, uses), {}, number);
}
std::vector<draw::View> columnEndFigures(const JointFigureInput& in, const std::vector<ColumnEndPart>& parts, const std::vector<CornerFoot>& corners, int& number) {
  const OnPaper scale(in.paper);
  std::vector<Figure> figures;
  bool plate = false;  // the strap's plate at 1:5 once
  bool feet = true;
  const auto atCorners = [&] {
    for (const CornerFoot& c : corners) figures.push_back(cornerFootFigure(c));
  };
  for (const ColumnEndPart& p : parts) {
    JointUse use = p.use;
    if (feet && !p.sill) atCorners(), feet = false;
    if (p.whole) {
      JointFigureInput at = p.in;  // as high as this try's sheet
      at.firstLess = in.firstLess;
      figures.push_back(wholeHoldDownFoot(at, use, p.sizes));
    }
    else if (p.sill && holdDownBolts(use.mark) > 0) figures.push_back(holdDownFoot(p.in, use, false, 0, false, p.sizes));
    else figures.push_back(columnEnd(p.in, use, p.sill, strapMark(use.mark) && !std::exchange(plate, plate || strapMark(use.mark)), p.sizes));
  }
  if (feet) atCorners();
  return laidOut(std::move(figures), number, firstTall(in), sheetTall(in));
}

std::vector<draw::View> memberEndFigures(const JointFigureInput& in, int& number) {
  const OnPaper scale(in.paper);
  std::vector<Figure> figures;
  for (const auto& b : in.braces) figures.push_back(braceEnd(in, b));
  if (in.sillCuts.empty()) figures.push_back(sillJoint(in));
  for (const JointFigureInput::Splice& cut : in.sillCuts) {  // lane jointsize1: cut in more than one way
    JointFigureInput one = in;
    one.wood.values = cut.at.joints.values, one.sillKind = cut.at.kind, one.sillJoints = cut.count, one.sillCutLines = cut.lines;
    for (const auto& [key, v] : in.wood.values)
      if (key.rfind("sill_splice", 0) != 0) one.wood.values[key] = v;
    one.sillW = cut.at.w, one.sillD = cut.at.d, one.sillKnown = true;
    if (cut.at.post > 0) one.columnW = cut.at.post, one.columnKnown = true, one.jointOffset = cut.at.offset;
    one.jointColumnW = one.jointSillW = one.jointSillD = 0, one.jointFoundation = cut.foundation, one.jointSizes.clear();  // (this one's own, told in its lines)
    if (&cut != &in.sillCuts.front()) one.anchorBolts = 0;  // (the building's count is told once)
    figures.push_back(sillJoint(one));
  }
  for (const JointFigureInput::Splice& cut : in.beamCuts) figures.push_back(beamSplice(cut));
  figures.push_back(beamEnd(in, false));
  if (in.throughW > 0 && in.endsOnThrough > 0) figures.push_back(beamEnd(in, true));
  return laidOut(std::move(figures), number, sheetTall(in, true), sheetTall(in));
}

std::vector<draw::View> roofFigures(const JointFigureInput& in, int& number) {
  const OnPaper scale(in.paper);
  std::vector<Figure> figures;
  // Lane structfix1: only the joints the house has, each with what is at it.
  for (const JointFigureInput::Slope& j : in.slopes) {
    JointFigureInput at = in;
    at.rafter.w = j.top.w, at.rafter.d = j.top.d, at.roofSlope = j.slope, at.slopeAlike = j.top.count;
    if (j.slope <= 0.01 || j.slope >= 2) continue;
    if (j.over == "sloped_beam") {
      figures.push_back(slopedBeamEnd(j));
    } else if (j.under == "rafter_hanger") {
      figures.push_back(rafterOnHanger(in, j));
    } else if (j.under == "eave_beam") {
      at.eave = j.bearer;
      figures.push_back(rafterAtEave(at, j.sizes));
    } else if (j.under == "purlin" || j.under == "ridge") {
      const bool ridge = j.under == "ridge";
      auto& m = ridge ? at.ridge : at.purlin;
      m.w = j.bearer.w, m.d = j.bearer.d;
      figures.push_back(rafterAbove(at, ridge, j.pair, j.sizes));
    }
  }
  if (in.roofPost.count > 0 && in.roofBeam.count > 0) figures.push_back(roofPostEnds(in));
  if (in.cornerSteel && in.cornerBrace.count > 0 && in.eave.count > 0) figures.push_back(cornerSteelEnds(in));
  else if (in.cornerBrace.count > 0 && in.cornerRun > in.cornerBrace.w + in.eave.w && in.eave.count > 0) figures.push_back(cornerBraceEnds(in));
  if (figures.empty()) return {};
  return laidOut(std::move(figures), number, sheetTall(in, true), sheetTall(in), "材の芯");
}
}  // namespace sbr::doc
