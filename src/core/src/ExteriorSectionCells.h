#pragma once
// Lane detailrest2's cells of the construction set's exterior sections (ExteriorSections.cpp), taken out by lane exterior3 for the
// paved surfaces (ExteriorPaving.cpp): one thing cut across with its dimensions and words, and the cells laid out on A3 in rows.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "MarkPlacing.h"
#include "MaterialMark.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc::section_cells {
using draw::Item;
using draw::Pen;
using draw::placing::thousands;
using draw::placing::wordWidth;

inline constexpr double kWords = 2.5, kName = 3.0, kLine = 4.2, kSide = 26.0, kBetween = 8.0;  // mm on paper
inline constexpr double kClear = 4.0;  // what a value on its line needs beside it: the ends' strokes, the ground's hatching
inline constexpr double kPaperWidth = 374.0, kPaperHeight = 193.0;  // A3's drawing less the notes and the caption (as JoineryElevations.cpp)

struct Cell {
  std::set<int> patterns;       // the marks drawn in it (the legend)
  std::string marks, title;     // 「塀1・塀3」, what it is
  std::vector<Item> items;      // x 0: the middle of the wall; z 0: the ground
  std::vector<draw::DimensionMark> dims;
  std::vector<std::string> said;
  double left = 0, right = 0;   // its reach on either side of the middle
  double top = 0, bottom = 0;
  std::string key() const {     // two with the same drawing and words are one
    std::string k = title;
    for (const std::string& s : said) k += "|" + s;
    for (const auto& d : dims) k += "|" + d.text;
    for (const Item& i : items)
      if (i.kind == Item::Kind::Text) k += "|" + i.text;  // a short dimension's value, led out
    return k;
  }
};
struct Page {
  std::vector<Item>& items;
  Item& line(double x0, double z0, double x1, double z1, double width = 0, Pen pen = Pen::Visible, int dash = 0) {
    Item i;
    i.kind = Item::Kind::Line;
    i.pen = pen;
    i.width = width;
    i.dash = dash;
    i.points = {gp_Pnt2d(x0, z0), gp_Pnt2d(x1, z1)};
    items.push_back(std::move(i));
    return items.back();
  }
  void box(double x0, double z0, double x1, double z1, double width) {
    line(x0, z0, x1, z0, width), line(x1, z0, x1, z1, width), line(x1, z1, x0, z1, width), line(x0, z1, x0, z0, width);
  }
  void dot(double x, double z, double r) {
    Item i;
    i.kind = Item::Kind::Fill;
    i.pen = Pen::Visible;
    for (int k = 0; k < 12; ++k) i.points.push_back(gp_Pnt2d(x + r * std::cos(k * M_PI / 6), z + r * std::sin(k * M_PI / 6)));
    items.push_back(std::move(i));
  }
  // An edge that is not known: a zigzag across the end of what goes on.
  void broken(double x, double z0, double z1, double sp) {
    across({x, z0}, {x, z1}, sp);
  }
  void across(const gp_Pnt2d& a, const gp_Pnt2d& b, double sp) {  // (MaterialMark.h, within the edge: other lines end at it)
    std::vector<gp_Pnt2d> l = draw::breakLineOf(a, b, sp);
    if (l.empty()) return;
    l.front() = a, l.back() = b;
    for (std::size_t k = 0; k + 1 < l.size(); ++k) line(l[k].X(), l[k].Y(), l[k + 1].X(), l[k + 1].Y(), draw::kMarkWidth);
  }
};
// The marks of what is cut and of the ground (lane marks1, MaterialMark.h), told to the legend.
inline void addMark(Cell& c, const draw::MarkLines& lines, draw::MarkOf material) {
  if (lines.empty()) return;
  c.patterns.insert(draw::patternOf(material));
  for (Item& i : draw::markItems(lines)) c.items.push_back(std::move(i));
}
inline void addMark(Cell& c, double x0, double z0, double x1, double z1, draw::MarkOf material, double sp) {
  addMark(c, draw::materialMark({{{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}}}, material, sp), material);
}
inline void groundLine(Cell& c, double x0, double x1, double sp) {
  Page{c.items}.line(x0, 0, x1, 0, 0.5, Pen::Ground);
  addMark(c, draw::groundMark({{x0, 0}, {x1, 0}}, sp), draw::MarkOf::Ground);
}
// A dimension whose value has no room on its line: the line alone, and the value led out level from the line's middle, away from
// what is measured (a footing's 300 written past the line's end was read as a height over the ground).
inline void upright(Cell& c, double x, double z0, double z1, double off, double sp, const std::string& given = {}) {
  const std::string words = given.empty() ? thousands(std::abs(z1 - z0)) : given;
  const double wide = wordWidth(words, kWords) * sp, side = off < 0 ? -1.0 : 1.0;
  const bool fits = std::abs(z1 - z0) > wide + kClear * sp;
  c.dims.push_back({gp_Pnt2d(x, z0), gp_Pnt2d(x, z1), gp_Vec2d(off, 0), fits ? words : std::string()});
  double reach = std::abs(x + off) + 2.0 * sp;
  if (!fits) {
    const double from = x + off, to = from + side * 2.5 * sp, z = (z0 + z1) / 2;
    Page{c.items}.line(from, z, to, z);
    c.items.push_back(draw::placing::word(Pen::Text, gp_Pnt2d(to + side * 0.6 * sp, z), words, kWords));
    c.items.back().hAlign = side > 0 ? 0 : 2;
    c.items.back().vAlign = 1;
    reach = std::abs(to) + 0.6 * sp + wide;
  }
  double& edge = side > 0 ? c.right : c.left;
  edge = std::max(edge, reach + 1.0 * sp);
}
inline void level(Cell& c, double x0, double x1, double z, double off, double sp) {  // the value past the line's right end
  const std::string words = thousands(x1 - x0);
  const double wide = wordWidth(words, kWords) * sp;
  const bool fits = x1 - x0 > wide + kClear * sp;
  c.dims.push_back({gp_Pnt2d(x0, z), gp_Pnt2d(x1, z), gp_Vec2d(0, off), fits ? words : std::string()});
  if (fits) return;
  Page{c.items}.line(x1, z + off, x1 + 1.5 * sp, z + off);
  c.items.push_back(draw::placing::word(Pen::Text, gp_Pnt2d(x1 + 2.1 * sp, z + off), words, kWords));
  c.items.back().hAlign = 0;
  c.items.back().vAlign = 1;
}
inline void ground(Cell& c, double half, double left, double right, double sp) {
  for (const auto& [a, b] : {std::pair{-left, -half}, std::pair{half, right}})
    if (b - a >= 1.0) groundLine(c, a, b, sp);
}

// By characters (Japanese has no spaces), a number whole; what must not begin a line (「・」「、」「）」) hangs on the one before.
inline std::vector<std::string> wrapped(const std::string& text, double width) {
  std::vector<std::string> out;
  std::string line;
  const auto digit = [&](std::size_t p) { return p < text.size() && (std::isdigit(static_cast<unsigned char>(text[p])) || text[p] == ',' || text[p] == '.'); };
  for (std::size_t p = 0; p < text.size();) {
    std::size_t next = p + 1;
    if (digit(p))
      while (digit(next)) ++next;
    else
      while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
    const std::string piece = text.substr(p, next - p);
    const bool hangs = piece == "・" || piece == "、" || piece == "。" || piece == "）" || piece == "＠" || piece == "：";
    if (!line.empty() && !hangs && wordWidth(line + piece, kWords) > width) {
      const std::string opening = "（";  // nor does a line end with one
      const bool left = line.size() > opening.size() && line.compare(line.size() - opening.size(), opening.size(), opening) == 0;
      out.push_back(left ? line.substr(0, line.size() - opening.size()) : line);
      line = left ? opening : std::string();
    }
    if (!(line.empty() && piece == " ")) line += piece;
    p = next;
  }
  if (!line.empty()) out.push_back(line);
  return out;
}

// The cells in rows of one ground line each, their words under them, on as many sheets as they take.
inline void layOut(std::vector<Cell>& cells, double sp, std::vector<ExteriorSectionSheet>& out) {
  std::size_t next = 0;
  double used = 0;
  while (next < cells.size()) {
    // A row: its cells stand on one ground line, their words under the deepest footing.
    std::size_t end = next;
    double wide = 0, top = 0, bottom = 0;
    std::size_t lines = 0;
    std::vector<std::vector<std::string>> words;
    while (end < cells.size()) {
      const Cell& c = cells[end];
      const double w = c.left + c.right;
      if (end > next && wide + w > kPaperWidth * sp) break;
      std::vector<std::string> said;
      for (const std::string& s : c.said)
        for (std::string& l : wrapped(s, w / sp - 2.0)) said.push_back(std::move(l));
      lines = std::max(lines, said.size());
      words.push_back(std::move(said));
      wide += w + kBetween * sp, top = std::max(top, c.top), bottom = std::min(bottom, c.bottom);
      ++end;
    }
    const double high = top - bottom + (10.0 + 2 * 5.0 + kLine * static_cast<double>(lines) + 8.0) * sp;
    if (out.empty() || (used > 0 && used + high > kPaperHeight * sp)) out.push_back({{}, {}, sp}), used = 0;
    draw::View& v = out.back().view;
    const double groundAt = -used - 10.0 * sp - top;
    double x = 0;
    for (std::size_t k = next; k < end; ++k) {
      Cell& c = cells[k];
      const gp_Vec2d by(x + c.left, groundAt);
      v.hatchPatterns.insert(c.patterns.begin(), c.patterns.end());
      for (Item i : c.items) {
        for (gp_Pnt2d& p : i.points) p.Translate(by);
        v.items.push_back(std::move(i));
      }
      for (draw::DimensionMark d : c.dims) d.a.Translate(by), d.b.Translate(by), v.dimensions.push_back(std::move(d));
      double y = groundAt + bottom - 8.0 * sp;
      v.items.push_back(draw::placing::word(Pen::Text, gp_Pnt2d(x, y), c.marks + "　" + c.title, kName));
      v.items.back().hAlign = 0;
      y -= 5.5 * sp;
      for (const std::string& l : words[k - next]) {
        v.items.push_back(draw::placing::word(Pen::Text, gp_Pnt2d(x, y), l, kWords));
        v.items.back().hAlign = 0;
        y -= kLine * sp;
      }
      ++v.objects;
      x += c.left + c.right + kBetween * sp;
    }
    used += high;
    next = end;
  }
}
inline void setUpSheet(ExteriorSectionSheet& s, const std::string& title, double sp) {
  draw::View& v = s.view;
  v.spec = draw::sectionView(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0));
  v.spec.paperScale = v.spec.hatchScale = sp;
  v.spec.annotations = v.spec.grid = v.spec.levels = false;
  v.spec.withoutSite = true;
  v.spec.title = s.name = title;
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const Item& i : v.items)
    for (const gp_Pnt2d& p : i.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
  v.minU = x0, v.minV = y0, v.maxU = x1, v.maxV = y1;
}
}  // namespace sbr::doc::section_cells
