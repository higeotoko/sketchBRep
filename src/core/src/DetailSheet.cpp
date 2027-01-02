// Lane partdetail2 (docs/lanes/partdetail2.md). See DetailSheet.h.
#include "DetailSheet.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <Bnd_Box.hxx>
#include <GeomAbs_CurveType.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <gp_Pln.hxx>

#include "BuildingParts.h"
#include "SillPacking.h"  // lane drawfix3
#include "ThicknessText.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/RoofBoards.h"
#include "sbr/doc/DrawnOnce.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SheetNotes.h"
#include "MaterialMark.h"
#include "sbr/draw/HardwareShapes.h"

namespace sbr::doc::detail {
using draw::Item;
using draw::Pen;
namespace {
constexpr double kPi = 3.14159265358979323846;
double wideOf(const std::string& s) {  // mm on the paper at 2.5 mm
  double w = 0;
  for (const char ch : s) {
    const auto c = static_cast<unsigned char>(ch);
    if (c < 0x80) w += 1.35;
    else if (c >= 0xC0) w += 2.5;
  }
  return w;
}
// Broken where a comma, a space or a bracket lets it, else anywhere between two characters.
std::vector<std::string> broken(const std::string& s, double wide) {
  std::vector<std::string> out;
  std::string rest = s;
  while (wideOf(rest) > wide) {
    double w = 0;
    std::size_t last = 0, soft = 0;
    for (std::size_t i = 0; i < rest.size();) {
      std::size_t n = 1;
      while (i + n < rest.size() && (static_cast<unsigned char>(rest[i + n]) & 0xC0) == 0x80) ++n;
      const std::string ch = rest.substr(i, n);
      w += wideOf(ch);
      if (w > wide) break;
      if (ch == "（" && i > 0) soft = i;
      i += n;
      last = i;
      if (ch == "、" || ch == "　" || ch == " " || ch == "）" || ch == "・") soft = i;
    }
    const std::size_t at = soft > rest.size() / 5 ? soft : std::max<std::size_t>(last, 1);
    out.push_back(rest.substr(0, at));
    rest = "　" + rest.substr(at);
    if (out.size() > 12) break;
  }
  out.push_back(rest);
  return out;
}
}  // namespace

std::string figure(double v) { return thicknessText(v); }
std::string given(const std::string& s) { return s.empty() ? std::string("未入力") : s; }
std::string given(const std::optional<double>& v) { return v ? thicknessText(*v) : std::string("未入力"); }
std::string attribute(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::array<double, 6> worldBox(const Document& document, const Object& o) {
  std::array<double, 6> b{1, 1, 1, -1, -1, -1};
  if (o.shape.IsNull()) return b;
  const Bnd_Box box = document.worldBounds(o);
  if (!box.IsVoid()) box.Get(b[0], b[1], b[2], b[3], b[4], b[5]);
  return b;
}

std::vector<Points> cutLoops(const TopoDS_Shape& shape, const gp_Ax3& frame) {
  std::vector<Points> pieces, out;
  if (shape.IsNull()) return out;
  std::vector<TopoDS_Shape> solids;  // each body by itself: where two touch, their edges would be one
  for (TopExp_Explorer e(shape, TopAbs_SOLID); e.More(); e.Next()) solids.push_back(e.Current());
  if (solids.size() > 1) {
    for (const TopoDS_Shape& one : solids)
      for (Points& loop : cutLoops(one, frame)) out.push_back(std::move(loop));
    return out;
  }
  try {
    BRepAlgoAPI_Section cut;  // the model's shapes stay as they are
    cut.Init1(shape);
    cut.Init2(gp_Pln(frame));
    cut.SetNonDestructive(true);
    cut.Approximation(false);
    cut.ComputePCurveOn1(false);
    cut.ComputePCurveOn2(false);
    cut.Build();
    if (!cut.IsDone()) return out;
    for (TopExp_Explorer e(cut.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
      const BRepAdaptor_Curve curve(TopoDS::Edge(e.Current()));
      const int steps = curve.GetType() == GeomAbs_Line ? 1 : 16;
      Points p;
      for (int i = 0; i <= steps; ++i) {
        const gp_Vec d(frame.Location(), curve.Value(curve.FirstParameter() + (curve.LastParameter() - curve.FirstParameter()) * i / steps));
        p.push_back(gp_Pnt2d(d.Dot(gp_Vec(frame.XDirection())), d.Dot(gp_Vec(frame.YDirection()))));
      }
      const bool twice = std::any_of(pieces.begin(), pieces.end(), [&](const Points& q) {
        return q.size() == p.size() && ((q.front().Distance(p.front()) < 0.01 && q.back().Distance(p.back()) < 0.01) || (q.front().Distance(p.back()) < 0.01 && q.back().Distance(p.front()) < 0.01)) &&
               q[q.size() / 2].Distance(p[p.size() / 2]) < 0.01;
      });
      if (!twice || p.size() > 2) pieces.push_back(std::move(p));
    }
  } catch (const Standard_Failure&) {
    return out;
  }
  while (!pieces.empty()) {  // end to end
    Points loop = std::move(pieces.back());
    pieces.pop_back();
    for (bool grown = true; grown && loop.front().Distance(loop.back()) > 0.05;) {
      grown = false;
      for (std::size_t i = 0; i < pieces.size(); ++i) {
        Points& p = pieces[i];
        if (p.back().Distance(loop.back()) < 0.05) std::reverse(p.begin(), p.end());
        if (p.front().Distance(loop.back()) >= 0.05) continue;
        loop.insert(loop.end(), p.begin() + 1, p.end());
        pieces.erase(pieces.begin() + static_cast<std::ptrdiff_t>(i));
        grown = true;
        break;
      }
    }
    if (loop.size() > 3 && loop.front().Distance(loop.back()) <= 0.05) loop.pop_back(), out.push_back(std::move(loop));
  }
  return out;
}
std::vector<Span> alongCut(const std::vector<Points>& loops, bool upright, double at) {
  std::vector<double> hits;
  for (const Points& loop : loops)
    for (std::size_t i = 0; i < loop.size(); ++i) {
      const gp_Pnt2d &p = loop[i], &q = loop[(i + 1) % loop.size()];
      const double a = upright ? p.X() : p.Y(), b = upright ? q.X() : q.Y();
      if ((a > at) == (b > at)) continue;
      const double c = upright ? p.Y() : p.X(), d = upright ? q.Y() : q.X();
      hits.push_back(c + (d - c) * (at - a) / (b - a));
    }
  std::sort(hits.begin(), hits.end());
  std::vector<Span> out;
  for (std::size_t i = 0; i + 1 < hits.size(); i += 2) {
    if (hits[i + 1] - hits[i] < 0.5) continue;
    if (!out.empty() && hits[i] - out.back().hi < 0.5) out.back().hi = hits[i + 1];
    else out.push_back({hits[i], hits[i + 1]});
  }
  return out;
}

Points inWindow(const Points& loop, const Window& w) {  // Sutherland-Hodgman
  Points in = loop;
  for (int side = 0; side < 4; ++side) {
    const auto off = [&](const gp_Pnt2d& p) { return side == 0 ? p.X() - w[0] : side == 1 ? w[2] - p.X() : side == 2 ? p.Y() - w[1] : w[3] - p.Y(); };
    Points out;
    for (std::size_t i = 0; i < in.size(); ++i) {
      const gp_Pnt2d &a = in[i], &b = in[(i + 1) % in.size()];
      const double x = off(a), y = off(b);
      if (x >= 0) out.push_back(a);
      if ((x > 0 && y < 0) || (x < 0 && y > 0)) out.push_back(a.Translated(gp_Vec2d(a, b) * (x / (x - y))));
    }
    in = std::move(out);
  }
  return in;
}

void Sheet::line(double u0, double v0, double u1, double v1, double width, int dash, Pen pen) {
  Item i;
  i.pen = pen, i.width = width, i.dash = dash;
  i.points = {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v1)};
  view.items.push_back(std::move(i));
}
void Sheet::path(Points points, bool closed, double width, int dash, Pen pen) {
  if (points.size() < 2) return;
  Item i;
  i.kind = Item::Kind::Polyline;
  i.pen = pen, i.width = width, i.dash = dash, i.closed = closed;
  i.points = std::move(points);
  view.items.push_back(std::move(i));
}
void Sheet::pathIn(const Points& loop, const Window& w, double width, int dash) {
  for (std::size_t i = 0; i < loop.size(); ++i) {
    const gp_Pnt2d a = loop[i], b = loop[(i + 1) % loop.size()];
    const double du = b.X() - a.X(), dv = b.Y() - a.Y();
    double t0 = 0, t1 = 1;
    for (const auto& [p, q] : {std::pair{-du, a.X() - w[0]}, std::pair{du, w[2] - a.X()}, std::pair{-dv, a.Y() - w[1]}, std::pair{dv, w[3] - a.Y()}}) {
      if (std::abs(p) < 1e-9) {
        if (q < 0) t1 = -1;
      } else if (p < 0) {
        t0 = std::max(t0, q / p);
      } else {
        t1 = std::min(t1, q / p);
      }
    }
    if (t1 - t0 > 1e-6) line(a.X() + du * t0, a.Y() + dv * t0, a.X() + du * t1, a.Y() + dv * t1, width, dash);
  }
}
void Sheet::words(double u, double v, const std::string& s, double height, int align) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = Pen::Text;
  i.text = s, i.height = height, i.hAlign = align, i.vAlign = 1;
  i.points = {gp_Pnt2d(u, v)};
  view.items.push_back(std::move(i));
}
void Sheet::dot(const gp_Pnt2d& p) {
  Item i;
  i.kind = Item::Kind::Fill;
  i.pen = Pen::Text;
  for (int n = 0; n < 12; ++n) i.points.push_back(gp_Pnt2d(p.X() + 0.45 * k * std::cos(n * kPi / 6), p.Y() + 0.45 * k * std::sin(n * kPi / 6)));
  view.items.push_back(std::move(i));
}
void Sheet::circle(double u, double v, double r, double width) {
  Points p;
  for (int n = 0; n < 32; ++n) p.push_back(gp_Pnt2d(u + r * std::cos(n * kPi / 16), v + r * std::sin(n * kPi / 16)));
  clear(p);
  path(std::move(p), true, width);
}
void Sheet::black(Points loop) {
  Item i;
  i.kind = Item::Kind::Fill;
  i.pen = Pen::Visible;
  i.points = std::move(loop);
  view.items.push_back(std::move(i));
}
void Sheet::dim(double u0, double v0, double u1, double v1, double du, double dv, const std::string& text) {
  view.dimensions.push_back({gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v1), gp_Vec2d(du, dv), text.empty() ? figure(std::hypot(u1 - u0, v1 - v0)) : text});
}
void Sheet::breaks(double u0, double v0, double u1, double v1) {
  if (std::hypot(u1 - u0, v1 - v0) < 1) return;
  path(draw::breakLineOf(gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v1), k), false, draw::kMarkWidth, 0, Pen::Text);
}
void Sheet::clear(const Points& loop, std::size_t from) {
  draw::hardware::hide(view, loop, from);
  // The base view's filled areas inside it too (a cut body's grey under a part drawn over it).
  double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
  for (const gp_Pnt2d& p : loop) u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
  for (std::size_t i = view.items.size(); i > from; --i) {
    const Item& x = view.items[i - 1];
    if (x.kind != Item::Kind::Fill || x.pen == Pen::Text) continue;
    if (std::all_of(x.points.begin(), x.points.end(), [&](const gp_Pnt2d& p) { return p.X() > u0 - 0.1 && p.X() < u1 + 0.1 && p.Y() > v0 - 0.1 && p.Y() < v1 + 0.1; }))
      view.items.erase(view.items.begin() + static_cast<std::ptrdiff_t>(i - 1));
  }
}
void Sheet::clear(double u0, double v0, double u1, double v1, std::size_t from) {
  clear(Points{gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)}, from);
}
void Sheet::timberEnd(double u0, double v0, double u1, double v1, bool example) {
  if (!example) clear(u0, v0, u1, v1);
  const double width = example ? kThin * 1.4 : kHeavy;
  const int dash = example ? 1 : 0;
  const Points loop{gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)};
  path(loop, true, width, dash);
  if (example) line(u0, v0, u1, v1, kThin, dash), line(u1, v0, u0, v1, kThin, dash);
  else mark(loop, draw::MarkOf::Timber);
}
void Sheet::finishEnd(double u0, double v0, double u1, double v1) {
  const Points loop{gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)};
  slab(loop);
  mark(loop, draw::MarkOf::TimberFinish);
}
void Sheet::board(double u0, double v0, double u1, double v1, double width) {
  slab({gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)}, width);
  const bool upright = v1 - v0 > u1 - u0;
  const double across = upright ? u1 - u0 : v1 - v0, from = (upright ? v0 : u0), to = (upright ? v1 : u1);
  const int n = static_cast<int>(across / (1.5 * k));
  for (int i = 1; i <= n; ++i) {
    const double c = across * i / (n + 1), a = std::min(0.12 * k, across / 8);
    Points p;
    const int steps = std::max(4, static_cast<int>((to - from) / (3.0 * k)));
    for (int s = 0; s <= steps; ++s) {
      const double l = from + (to - from) * s / steps, w = a * std::sin(s * 1.1 + i * 2.0);
      p.push_back(upright ? gp_Pnt2d(u0 + c + w, l) : gp_Pnt2d(l, v0 + c + w));
    }
    path(std::move(p), false, kGrain);
  }
}
void Sheet::plywood(double u0, double v0, double u1, double v1) {
  slab({gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)}, 0.35);
  mark({gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)}, draw::MarkOf::Plywood);
}
void Sheet::slab(const Points& loop, double width) {
  clear(loop);
  path(loop, true, width);
}
void Sheet::mark(const Points& loop, draw::MarkOf material) {
  std::vector<Item> lines = draw::markItems(draw::materialMark({loop}, material, k), draw::markWidth(material));
  if (lines.empty()) return;
  view.hatchPatterns.insert(draw::patternOf(material));
  for (Item& i : lines) view.items.push_back(std::move(i));
}
void Sheet::concrete(const Points& loop, draw::MarkOf material) {
  slab(loop);
  mark(loop, material);
}
void Sheet::mortar(const Points& loop) {
  slab(loop, 0.25);
  mark(loop, draw::MarkOf::Plaster);
}
void Sheet::screw(double u, double v, double du, double dv, double length, double d) {
  const double m = std::hypot(du, dv);
  if (m < 1e-9 || length < 5) return;
  const double x = du / m, y = dv / m;
  const auto at = [&](double along, double across) { return gp_Pnt2d(u + x * along - y * across, v + y * along + x * across); };
  const double h = std::max(d, 0.45 * k), r = std::max(d / 2, 0.16 * k);
  black({at(0, -h), at(0, h), at(h * 0.8, r), at(h * 0.8, -r)});
  path({at(h * 0.8, r), at(length - 2 * r, r), at(length, 0), at(length - 2 * r, -r), at(h * 0.8, -r)}, false, 0.13);
  const double pitch = std::max(d * 0.7, 0.45 * k);
  for (double t = length * 0.35; t < length - 2 * r; t += pitch) {
    const gp_Pnt2d a = at(t, -r * 1.5), b = at(t + pitch * 0.4, r * 1.5);
    line(a.X(), a.Y(), b.X(), b.Y(), kThin);
  }
}
void Sheet::name(double u, double v, std::vector<std::string> lines) { pending.push_back({gp_Pnt2d(u, v), std::move(lines)}); }

void Sheet::column(double at, bool right, double top, double wide) {
  std::vector<Name> list = std::move(pending);
  pending.clear();
  if (list.empty()) return;
  for (Name& n : list) {
    std::vector<std::string> lines;
    for (const std::string& l : n.lines)
      for (std::string& b : broken(l, wide)) lines.push_back(std::move(b));
    n.lines = std::move(lines);
  }
  std::stable_sort(list.begin(), list.end(), [](const Name& a, const Name& b) { return a.at.Y() > b.at.Y(); });
  const double lineStep = 3.6 * k, gap = 1.6 * k, sign = right ? 1.0 : -1.0;
  const auto tall = [&](const Name& n) { return lineStep * static_cast<double>(n.lines.size()) + gap; };
  std::vector<double> y(list.size());
  // Blocks that touch are moved as one to where their leaders are shortest; none over `top`.
  const auto lay = [&] {
    struct Block {
      std::size_t from, to;
      double first;
    };
    std::vector<Block> blocks;
    const auto firstOf = [&](std::size_t from, std::size_t to) {
      double want = 0, down = 0;
      for (std::size_t i = from; i <= to; ++i) want += list[i].at.Y() + down, down += tall(list[i]);
      return want / static_cast<double>(to - from + 1);
    };
    const auto length = [&](const Block& b) {
      double t = 0;
      for (std::size_t i = b.from; i <= b.to; ++i) t += tall(list[i]);
      return t;
    };
    for (std::size_t i = 0; i < list.size(); ++i) {
      blocks.push_back({i, i, std::min(top, firstOf(i, i))});
      while (blocks.size() > 1 && blocks[blocks.size() - 2].first - length(blocks[blocks.size() - 2]) < blocks.back().first) {
        const Block b = blocks.back();
        blocks.pop_back();
        blocks.back().to = b.to;
        blocks.back().first = std::min(top, firstOf(blocks.back().from, b.to));
      }
    }
    for (const Block& b : blocks) {
      double v = b.first;
      for (std::size_t i = b.from; i <= b.to; ++i) y[i] = v, v -= tall(list[i]);
    }
  };
  const double elbow = at - sign * 5.0 * k;
  const auto crossing = [&](std::size_t i, std::size_t j) {
    const auto side = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& p) { return (b.X() - a.X()) * (p.Y() - a.Y()) - (b.Y() - a.Y()) * (p.X() - a.X()); };
    const gp_Pnt2d a = list[i].at, b(elbow, y[i]), c = list[j].at, d(elbow, y[j]);
    return side(a, b, c) * side(a, b, d) < 0 && side(c, d, a) * side(c, d, b) < 0;
  };
  lay();
  const auto crossings = [&] {
    int n = 0;
    for (std::size_t i = 0; i + 1 < list.size(); ++i)
      for (std::size_t j = i + 1; j < list.size(); ++j) n += crossing(i, j);
    return n;
  };
  for (int now = crossings(), round = 0; now > 0 && round < 60; ++round) {  // two changed places as long as fewer cross
    bool fewer = false;
    for (std::size_t i = 0; i + 1 < list.size() && now > 0; ++i)
      for (std::size_t j = i + 1; j < list.size() && now > 0; ++j) {
        std::swap(list[i], list[j]), lay();
        if (const int then = crossings(); then < now) now = then, fewer = true;
        else std::swap(list[i], list[j]), lay();
      }
    if (!fewer) break;
  }
  for (std::size_t i = 0; i < list.size(); ++i) {
    path({list[i].at, gp_Pnt2d(elbow, y[i]), gp_Pnt2d(at - sign * k, y[i])}, false, kThin, 0, Pen::Text);
    dot(list[i].at);
    for (std::size_t l = 0; l < list[i].lines.size(); ++l) words(at, y[i] - lineStep * static_cast<double>(l), list[i].lines[l], 2.5, right ? 0 : 2);
  }
}
void Sheet::title(double u, double v, const std::string& s) { words(u, v, s, 3.0, 1); }
void Sheet::height(double u, double v, const std::string& s) {
  line(u - 4 * k, v, u + 6 * k, v, 0.13, 0, Pen::Level);
  path({gp_Pnt2d(u + 3 * k, v), gp_Pnt2d(u + 2 * k, v + 1.7 * k), gp_Pnt2d(u + 4 * k, v + 1.7 * k)}, true, 0.13, 0, Pen::Level);
  words(u + 6.6 * k, v + 0.3 * k, s);
}
namespace {
template <class F>
void everyPoint(Sheet& s, F f) {
  for (Item& i : s.view.items) {
    for (gp_Pnt2d& p : i.points) f(p);
    for (auto& h : i.holes)
      for (gp_Pnt2d& p : h) f(p);
    f(i.centre), f(i.labelAnchor);
  }
  for (auto& d : s.view.dimensions) f(d.a), f(d.b);
  for (auto& n : s.pending) f(n.at);
  for (auto& m : s.view.members) {
    f(m.at);
    for (gp_Pnt2d& p : m.body) f(p);
  }
  for (auto& [a, b] : s.view.blanks) f(a), f(b);
}
}  // namespace
void Sheet::move(double du, double dv) {
  everyPoint(*this, [&](gp_Pnt2d& p) { p.SetCoord(p.X() + du, p.Y() + dv); });
}
void Sheet::enlarge(double by) {
  everyPoint(*this, [&](gp_Pnt2d& p) { p.SetCoord(p.X() * by, p.Y() * by); });
  for (Item& i : view.items) i.radius *= by;
}
void Sheet::omit(double a, double b) {
  if (b - a < 1) return;
  const auto e = extent();
  Points gone{gp_Pnt2d(a, e[1] - 10), gp_Pnt2d(b, e[1] - 10), gp_Pnt2d(b, e[3] + 10), gp_Pnt2d(a, e[3] + 10)};
  double lo = 1e300, hi = -1e300;  // where the breaks go: what crosses it
  for (const Item& i : view.items)
    if (i.kind != Item::Kind::Text && i.kind != Item::Kind::Fill)
      for (std::size_t n = 0; n + 1 < i.points.size() + (i.closed ? 1 : 0); ++n) {
        const gp_Pnt2d &p = i.points[n], &q = i.points[(n + 1) % i.points.size()];
        if ((p.X() > a) != (q.X() > a)) {
          const double v = p.Y() + (q.Y() - p.Y()) * (a - p.X()) / (q.X() - p.X());
          lo = std::min(lo, v), hi = std::max(hi, v);
        }
      }
  clear(gone);
  view.items.erase(std::remove_if(view.items.begin(), view.items.end(), [&](const Item& i) {
    return (i.kind == Item::Kind::Text || i.kind == Item::Kind::Fill) && !i.points.empty() && i.points.front().X() > a && i.points.front().X() < b;
  }), view.items.end());
  pending.erase(std::remove_if(pending.begin(), pending.end(), [&](const Name& n) { return n.at.X() > a && n.at.X() < b; }), pending.end());
  const double gap = 3.0 * k;
  everyPoint(*this, [&](gp_Pnt2d& p) {
    if (p.X() >= b - 1e-6) p.SetX(p.X() - (b - a) + gap);
  });
  if (hi > lo) breaks(a, lo - k, a, hi + k), breaks(a + gap, lo - k, a + gap, hi + k);
}
void Sheet::append(Sheet&& o) {
  for (Item& i : o.view.items) view.items.push_back(std::move(i));
  for (auto& d : o.view.dimensions) view.dimensions.push_back(std::move(d));
  for (auto& m : o.view.members) view.members.push_back(std::move(m));
  for (auto& b : o.view.blanks) view.blanks.push_back(b);
  for (Name& n : o.pending) pending.push_back(std::move(n));
  view.hatchPatterns.insert(o.view.hatchPatterns.begin(), o.view.hatchPatterns.end());
  view.symbols.insert(o.view.symbols.begin(), o.view.symbols.end());
}
std::array<double, 4> Sheet::extent() const {
  std::array<double, 4> e{1e300, 1e300, -1e300, -1e300};
  for (const Item& i : view.items)
    for (const gp_Pnt2d& p : i.points) {
      double left = 0, right = 0;
      if (i.kind == Item::Kind::Text) {
        const double w = wideOf(i.text) * i.height / 2.5 * k;
        left = i.hAlign == 2 ? w : i.hAlign == 1 ? w / 2 : 0, right = w - left;
      }
      e[0] = std::min(e[0], p.X() - left), e[1] = std::min(e[1], p.Y()), e[2] = std::max(e[2], p.X() + right), e[3] = std::max(e[3], p.Y());
    }
  return e;
}

std::optional<Piece> cutModel(const DetailContext& c, const gp_Pnt& at, const gp_Vec& in, double scale, const Window& window, double depth,
                              const std::set<std::string>& leaveOut) {
  Piece out;
  draw::ViewSpec& s = out.spec;
  s = draw::sectionView(at, gp_Dir(in.Crossed(gp_Vec(0, 0, 1))));
  s.paperScale = s.hatchScale = scale;
  s.sectionDepth = depth;
  s.layerLineWidth = 0.18;
  s.annotations = s.grid = s.levels = false;
  s.insulation = true;
  s.fill = false;  // in black and white: the heavy outlines and the crosses tell what is cut
  s.withoutSite = true;
  s.window = window;
  s.roles.assign(leaveOut.begin(), leaveOut.end());
  s.withoutRoles = !leaveOut.empty();
  auto made = draw::makeView(c.document, s);
  out.sheet.k = scale;
  if (!made) out.sheet.view.spec = s;
  if (!made) return out;  // nothing else of the model there (the middle of a stair by itself): the parts are drawn alone
  out.sheet.view = std::move(*made);
  draw::View& v = out.sheet.view;
  for (const auto& k : v.bracingMarks)
    if (k.text.rfind("床の断熱", 0) == 0) out.floorInsulation.push_back({k.target.value_or(k.at), {k.text}});
  v.notes.clear(), v.calculationNotes.clear(), v.members.clear(), v.dimensions.clear(), v.bracingMarks.clear();
  v.items.erase(std::remove_if(v.items.begin(), v.items.end(), [](const Item& i) {
    return i.pen == Pen::Insulation || i.kind == Item::Kind::Text || i.legend.find("断熱の範囲（×印）") != std::string::npos;
  }), v.items.end());
  return out;
}

void nameMembers(const DetailContext& c, Piece& p, const gp_Pnt2d& centre, const std::set<std::string>& skip) {
  std::map<std::string, std::pair<double, Sheet::Name>> nearest;
  const Window& w = *p.spec.window;
  for (const auto& part : c.parts) {
    const std::string role = part.value("role", std::string());
    if (role.empty() || skip.count(role)) continue;
    const Object* o = c.document.find(part.value("id", std::string()));
    if (!o || !c.document.isVisible(o->id)) continue;
    const auto b = worldBox(c.document, *o);
    if (b[0] > b[3]) continue;
    // (cheap first: the box across the plane, and in the window's heights)
    const gp_Pnt at = p.spec.frame.Location();
    const gp_Dir n = p.spec.frame.Direction();
    double lo = 1e300, hi = -1e300;
    for (const double x : {b[0], b[3]})
      for (const double y : {b[1], b[4]}) {
        const double d = (x - at.X()) * n.X() + (y - at.Y()) * n.Y();
        lo = std::min(lo, d), hi = std::max(hi, d);
      }
    if (lo > -1 || hi < 1 || b[2] - at.Z() > w[3] || b[5] - at.Z() < w[1]) continue;
    for (const Points& loop : cutLoops(c.document.worldShape(*o), p.spec.frame)) {
      double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
      for (const gp_Pnt2d& q : loop) u0 = std::min(u0, q.X()), v0 = std::min(v0, q.Y()), u1 = std::max(u1, q.X()), v1 = std::max(v1, q.Y());
      u0 = std::max(u0, w[0]), v0 = std::max(v0, w[1]), u1 = std::min(u1, w[2]), v1 = std::min(v1, w[3]);
      if (u1 - u0 < 8 || v1 - v0 < 8) continue;
      // Lane workset4 (例題F の窓・階段、例題K の勝手口: the floor's insulation hatched, and no name on it): beside the timber its middle is in.
      if (role != "floor_sheathing")
        for (Sheet::Name& i : p.floorInsulation)
          if (i.at.X() > u0 && i.at.X() < u1 && i.at.Y() > v0 && i.at.Y() < v1 && u1 - u0 < 300) {
            if (w[2] - u1 > 20) i.at.SetX(u1 + std::min(40.0, (w[2] - u1) / 2));
            else if (u0 - w[0] > 20) i.at.SetX(u0 - std::min(40.0, (u0 - w[0]) / 2));
          }
      const gp_Pnt2d mid((u0 + u1) / 2, (v0 + v1) / 2);
      if (alongCut({loop}, true, mid.X()).empty()) continue;
      const double away = mid.Distance(centre);
      const auto it = nearest.find(role);
      if (it == nearest.end() || away < it->second.first)
        nearest[role] = {away, {mid, {part.value("role_name", role) + " " + part.value("section", std::string())}}};
    }
  }
  for (auto& [role, found] : nearest) p.sheet.pending.push_back(std::move(found.second));
  for (Sheet::Name& i : p.floorInsulation) p.sheet.pending.push_back(std::move(i));
  p.floorInsulation.clear();
  if (const auto packing = drawSillPacking(c.document, p.spec.frame, p.sheet.view, w, p.sheet.k, centre)) p.sheet.name(packing->at.X(), packing->at.Y(), {packing->words});
}

void nameLayers(const DetailContext& c, Piece& p, const Object& o, const std::string& part, bool upright, double at, double nearTo) {
  TopoDS_Shape shape = c.document.worldShape(o);
  if (attribute(o, "kind") == "slab") {
    const DrawnOnce once = drawnOnce(c.document);
    if (const auto floor = once.floors.find(o.id); floor != once.floors.end()) shape = floor->second.open;
  }
  const auto runs = alongCut(cutLoops(shape, p.spec.frame), upright, at);
  if (runs.empty()) return;
  Span run = runs.front();
  for (const Span& r : runs)
    if (std::abs((r.lo + r.hi) / 2 - nearTo) < std::abs((run.lo + run.hi) / 2 - nearTo)) run = r;
  std::vector<std::string> lines;
  const auto usage = Modeler::layerUsage(c.document, o);
  const auto written = writtenLayers(c.document, o);
  const auto* layers = written && !written->layers.empty() ? &written->layers : usage ? &usage->layers : nullptr;
  if (!layers || layers->empty()) {
    const std::string boards = floorBoardsOf(c.document, o);
    lines.push_back(part + "：" + (boards.empty() ? "構成 未入力（厚さ " + figure(run.hi - run.lo) + "）" : boards));
  } else {
    lines.push_back(part);
    for (const auto& l : *layers) lines.push_back("・" + l.name + (l.thickness > 0 ? " " + thicknessText(l.thickness) : ""));
  }
  const double mid = (run.lo + run.hi) / 2;
  p.sheet.name(upright ? at : mid, upright ? mid : at, std::move(lines));
}
bool nameFloor(const DetailContext& c, Piece& p, double level, const std::vector<double>& us) {
  const double z0 = p.spec.frame.Location().Z();
  for (const Object& o : c.document.objects()) {
    if (attribute(o, "kind") != "slab" || !c.document.isVisible(o.id)) continue;
    const auto b = worldBox(c.document, o);
    if (b[0] > b[3] || std::abs(b[5] - level) > 250) continue;
    const auto loops = cutLoops(c.document.worldShape(o), p.spec.frame);
    for (const double u : us)
      if (u > (*p.spec.window)[0] && u < (*p.spec.window)[2] && !alongCut(loops, true, u).empty()) {
        nameLayers(c, p, o, "床（上から）", true, u, level - z0);
        return true;
      }
  }
  return false;
}
std::optional<WallFace> wallBeside(const DetailContext& c, const gp_Ax3& frame, double v, double from, int way, double within) {
  std::optional<WallFace> best;
  const double z = frame.Location().Z() + v;
  for (const Object& o : c.document.objects()) {
    if (attribute(o, "kind") != "wall" || !c.document.isVisible(o.id)) continue;
    const auto b = worldBox(c.document, o);
    if (b[0] > b[3] || b[2] > z || b[5] < z) continue;
    for (const Span& s : alongCut(cutLoops(c.document.worldShape(o), frame), false, v)) {
      const double near = way > 0 ? s.lo : s.hi, far = way > 0 ? s.hi : s.lo, off = (near - from) * way;
      if (off < -60 || off > within) continue;
      if (!best || (near - from) * way < (best->near - from) * way) best = WallFace{&o, near, far};
    }
  }
  return best;
}
void laid(Sheet& s, bool level, const std::function<void(draw::SectionInk&)>& draw) {
  draw::SectionInk ink(s.k);
  draw(ink);
  for (Item& i : ink.take()) {
    if (level)
      for (gp_Pnt2d& q : i.points) q.SetCoord(q.Y(), q.X());
    s.view.items.push_back(std::move(i));
  }
  s.view.hatchPatterns.insert(ink.patterns().begin(), ink.patterns().end());
}
std::string Usual::operator()(const std::string& given, const std::string& usual, const std::string& part) {
  if (!given.empty()) return given;
  if (std::find(parts.begin(), parts.end(), part) == parts.end()) parts.push_back(part);
  return usual;
}
std::string Usual::size(const std::string& before, const std::optional<double>& given, const std::string& part) {
  if (given) return before + figure(*given);
  (*this)({}, {}, part);
  return {};
}
std::string Usual::note(const std::string& where) const {
  if (parts.empty()) return {};
  std::string all;
  for (const std::string& p : parts) all += (all.empty() ? "" : "、") + p;
  return "標準の納まりで描いた所：" + all + "（大きさは読み取りません）。変える時は、" + where + "を選び「納まり」›「材・厚さ・留め方...」で。";
}
void Usual::row(draw::Table& t) const {
  if (parts.empty()) return;
  std::string all;
  for (const std::string& p : parts) all += (all.empty() ? "" : "、") + p;
  t.rows.push_back({"標準の納まりで描いた所", all});
}
double floorFinish(const DetailContext& c, Piece& p, double v, double u0, double u1, double rebate, Usual& usual) {
  const double z0 = p.spec.frame.Location().Z(), m = u0 + std::min(60.0, (u1 - u0) / 2);
  for (const bool sheathing : {true, false})
    for (const Object& o : c.document.objects()) {
      if (!c.document.isVisible(o.id)) continue;
      if (sheathing ? !o.attributes.count("frame_key") : attribute(o, "kind") != "slab") continue;
      if (sheathing && std::none_of(c.parts.begin(), c.parts.end(), [&](const auto& part) { return part.value("role", std::string()) == "floor_sheathing" && part.value("id", std::string()) == o.id; })) continue;
      const auto b = worldBox(c.document, o);
      if (b[0] > b[3] || std::abs(b[5] - z0 - v) > 80) continue;
      const auto runs = alongCut(cutLoops(c.document.worldShape(o), p.spec.frame), true, m);
      if (runs.empty()) continue;
      const Span r = runs.back();
      const double gap = v - r.hi;
      if (sheathing && gap > -1 && gap < 60) {  // the boards again: what of a wall stood in them is out
        double from = 1e300;
        for (const Points& loop : cutLoops(c.document.worldShape(o), p.spec.frame))
          for (const gp_Pnt2d& q : loop) from = std::min(from, q.X());
        from = std::max(from, u0);
        p.sheet.clear(u0, r.lo + 0.3, u1 - 0.5, r.hi + 0.3);
        laid(p.sheet, false, [&](draw::SectionInk& ink) { ink.body({{from, r.lo}, {u1, r.lo}, {u1, r.hi}, {from, r.hi}}, draw::MarkOf::Plywood, {1}, 0.35); });
      }
      if (gap > 0.6 && gap < 60) {
        p.sheet.clear(u0 - rebate, r.hi, u1, v + 0.2);
        laid(p.sheet, false, [&](draw::SectionInk& ink) { draw::parts::finishFloor(ink, u0 - rebate, u1, v, gap, true, true); });
        p.sheet.name(u1 - 70, v - gap / 2, {"床の仕上げ"});
        return gap;
      }
      if (sheathing || gap < -1 || gap > 1 || r.hi - r.lo < 20 || r.hi - r.lo > 60) continue;
      const auto layers = Modeler::layerUsage(c.document, o);
      if ((layers && !layers->layers.empty()) || !floorBoardsOf(c.document, o).empty()) continue;
      const double thick = std::min(12.0, (r.hi - r.lo) / 2);
      p.sheet.clear(u0, r.lo, u1, v + 0.2), p.sheet.clear(u0 - rebate, v - thick, u0, v + 0.2);
      laid(p.sheet, false, [&](draw::SectionInk& ink) {
        draw::parts::finishFloor(ink, u0 - rebate, u1, v, thick, true, true);
        ink.body({{u0, r.lo}, {u1, r.lo}, {u1, v - thick}, {u0, v - thick}}, draw::MarkOf::Plywood, {1}, 0.35);
      });
      p.sheet.name(u1 - 70, v - thick / 2, {"床の仕上げと下地板（合わせて " + figure(r.hi - r.lo) + "）"});
      usual({}, {}, "床の仕上げと下地板の分け方");
      return thick;
    }
  return 0;
}
void finish(PartialDetail& d, Sheet&& s) {
  auto notes = std::move(d.view.calculationNotes);
  auto key = std::move(d.view.keyPlan);
  const auto e = s.extent();
  d.view = std::move(s.view);
  for (std::string& n : notes) d.view.calculationNotes.push_back(std::move(n));
  if (d.view.keyPlan.empty()) d.view.keyPlan = std::move(key);
  d.view.minU = e[0], d.view.minV = e[1], d.view.maxU = e[2], d.view.maxV = e[3];
}
void joinKeyPlans(draw::View& to, std::vector<draw::Item> more) {
  const auto same = [](const Item& a, const Item& b) {
    if (a.kind != b.kind || a.text != b.text || a.points.size() != b.points.size()) return false;
    for (std::size_t i = 0; i < a.points.size(); ++i)
      if (a.points[i].Distance(b.points[i]) > 1e-6) return false;
    return true;
  };
  // Its letters further out than the first's: two cuts side by side (or one line) had theirs one on the other.
  std::vector<gp_Pnt2d> ends;
  for (const Item& i : more)
    if (i.kind == Item::Kind::Text && i.text.size() == 1) ends.push_back(i.points.front());
  // Two cuts all but on one line: one pair of letters for both.
  const auto beside = [&](const draw::Item& i) {
    return i.kind == Item::Kind::Text && i.text.size() == 1 && std::any_of(ends.begin(), ends.end(), [&](const gp_Pnt2d& q) { return q.Distance(i.points.front()) < 1.3; });
  };
  if (ends.size() == 2 && std::count_if(to.keyPlan.begin(), to.keyPlan.end(), beside) == 2) {
    std::string own;
    for (const Item& i : more)
      if (i.kind == Item::Kind::Text && i.text.size() == 1) own = i.text;
    // Lane entrancefit1: a word three times as wide: with the line across the paper it lay on the line's end and its arrow. There it is put
    // on the line's other side from the arrow, a little out (not further: the paper's frame is near).
    const auto clearOfArrow = [&](gp_Pnt2d& at) {
      const gp_Vec2d way(at, at.Distance(ends[0]) < at.Distance(ends[1]) ? ends[1] : ends[0]);
      if (way.Magnitude() < 1.0 || std::abs(way.X()) < 0.5 * way.Magnitude()) return;
      const gp_Vec2d in = way.Normalized();
      const gp_Pnt2d end = at.Translated(in * 1.9);  // as sectionKeyPlan has them
      const Item* arrow = nullptr;
      for (const Item& i : to.keyPlan)
        if (i.kind == Item::Kind::Fill && !i.points.empty() && (!arrow || i.points.front().Distance(end) < arrow->points.front().Distance(end))) arrow = &i;
      if (!arrow || arrow->points.front().Distance(end) > 4.0 || arrow->points.front().Distance(end) < 1.0) return;
      at = end.Translated(gp_Vec2d(end, arrow->points.front()).Normalized() * -2.3 - in * 1.2);
    };
    for (Item& i : to.keyPlan)
      if (beside(i)) i.text += "・" + own, clearOfArrow(i.points.front());
    more.erase(std::remove_if(more.begin(), more.end(), [](const Item& i) { return i.kind == Item::Kind::Text && i.text.size() == 1; }), more.end());
  } else if (ends.size() == 2 && ends[0].Distance(ends[1]) > 1.0) {
    const gp_Vec2d out = gp_Vec2d(ends[0], ends[1]).Normalized() * 3.0;
    for (Item& i : more)
      if (i.kind == Item::Kind::Text && i.text.size() == 1) i.points.front().Translate(i.points.front().Distance(ends[0]) < 1e-6 ? -out : out);
  }
  const std::size_t was = to.keyPlan.size();
  for (Item& i : more)
    if (std::none_of(to.keyPlan.begin(), to.keyPlan.begin() + static_cast<std::ptrdiff_t>(was), [&](const Item& k) { return same(k, i); }))
      to.keyPlan.push_back(std::move(i));
}
void setRow(draw::Table& t, const std::string& part, const std::string& words) {
  for (auto& r : t.rows)
    if (r.size() > 1 && r[0] == part) {
      r[1] = words;
      return;
    }
  t.rows.push_back({part, words});
}
}  // namespace sbr::doc::detail
