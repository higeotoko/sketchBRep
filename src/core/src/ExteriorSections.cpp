// Lane detailrest2 (docs/lanes/detailrest2.md): the construction set's 塀・門の断面図 (1:20): each 塀 (SiteFence.h; an existing one in thin lines) and 門柱
// cut across, each 門扉 from its front, by the sizes a person gave and nothing more. What is not given (a footing's width, a
// buttress's height, a fence's posts) is told as 未入力, never drawn by a usual size. See ExteriorWorks.h.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "MarkPlacing.h"
#include "MaterialMark.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/SiteDrainage.h"  // lane detailrest3
#include "sbr/doc/SiteFence.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using draw::placing::thousands;
using draw::placing::wordWidth;

constexpr double kWords = 2.5, kName = 3.0, kLine = 4.2, kSide = 26.0, kBetween = 8.0;  // mm on paper
constexpr double kClear = 4.0;  // what a value on its line needs beside it: the ends' strokes, the ground's hatching
constexpr double kPaperWidth = 374.0, kPaperHeight = 193.0;  // A3's drawing less the notes and the caption (as JoineryElevations.cpp)

struct Cell {
  bool concrete = false;        // its mark is drawn (the legend)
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
  void mark(const std::vector<gp_Pnt2d>& loop, draw::MarkOf material, double sp) {
    for (Item& i : draw::markItems(draw::materialMark({loop}, material, sp))) items.push_back(std::move(i));
  }
  void ground(double x0, double z, double x1, double sp) {
    line(x0, z, x1, z, 0.5, Pen::Ground);
    for (Item& i : draw::markItems(draw::groundMark({{x0, z}, {x1, z}}, sp))) items.push_back(std::move(i));
  }
};
// A dimension whose value has no room on its line: the line alone, and the value led out level from the line's middle, away from
// what is measured (a footing's 300 written past the line's end was read as a height over the ground).
void upright(Cell& c, double x, double z0, double z1, double off, double sp, const std::string& given = {}) {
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
void level(Cell& c, double x0, double x1, double z, double off, double sp) {  // the value past the line's right end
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
void ground(Cell& c, double half, double left, double right, double sp) {
  Page p{c.items};
  for (const auto& [a, b] : {std::pair{-left, -half}, std::pair{half, right}}) {
    if (b - a < 1.0) continue;
    p.ground(a, 0, b, sp);
  }
}

// `sp`: the scale. Nothing when its height is not given. An existing one (the owner's choice, detailrest2 ③): in thin lines, by the
// sizes given; nothing of it is asked for.
std::optional<Cell> fenceCell(const SiteFence& f, double sp) {
  const bool walled = f.structure != "fence", fenced = f.structure == "fence" || f.structure == "cb_fence";
  if ((walled && f.wallHeightMm <= 0) || (f.structure == "fence" && f.fenceHeightMm <= 0)) return std::nullopt;
  Cell c;
  Page p{c.items};
  const bool existing = f.status == "existing";
  if (existing && walled && f.thicknessMm <= 0) return std::nullopt;
  const double pen = existing || f.baseExisting ? 0.18 : 0.5, fencePen = existing ? 0.18 : 0.35;
  c.title = fenceStructureName(f.structure) + (existing ? "（既存）" : "");
  const double t = walled ? f.thicknessMm : 0, half = t / 2, wallTop = walled ? f.wallHeightMm : 0;
  const double top = wallTop + (fenced ? f.fenceHeightMm : 0);
  c.left = c.right = kSide * sp;
  c.top = top;
  std::vector<std::string> open;
  // The footing: its top and bottom as given; without its width its two ends are left broken.
  const bool footing = f.embedmentMm > 0 && f.footingDepthMm > 0;
  const double footTop = -(f.embedmentMm - f.footingDepthMm), footBottom = -f.embedmentMm;
  const bool wide = footing && f.footingWidthMm > 0;
  const double footHalf = wide ? std::max(f.footingWidthMm / 2, half) : half + 8.0 * sp;
  if (wide) c.left = c.right = std::max(kSide * sp, footHalf + 14.0 * sp);
  if (walled) {
    const double from = footing ? std::min(footTop, wallTop) : 0.0;
    if (t > 0) {
      p.line(-half, from, -half, wallTop, pen), p.line(half, from, half, wallTop, pen), p.line(-half, wallTop, half, wallTop, pen);
      level(c, -half, half, wallTop, (fenced ? -6.0 : 4.0) * sp, sp);
    } else {
      p.line(0, from, 0, wallTop, pen);  // no thickness: its middle only
      open.push_back("厚さ");
    }
    if (!footing) p.broken(0, -4.0 * sp, 0, sp);
  }
  if (footing) {
    p.line(-footHalf, footTop, footTop < 1.0 ? -half : footHalf, footTop, pen);
    if (footTop < 1.0) p.line(half, footTop, footHalf, footTop, pen);
    p.line(-footHalf, footBottom, footHalf, footBottom, pen);
    p.mark({{-footHalf, footBottom}, {footHalf, footBottom}, {footHalf, footTop}, {-footHalf, footTop}}, draw::MarkOf::Concrete, sp);
    c.concrete = true;
    c.bottom = footBottom;
    if (wide) {
      p.line(-footHalf, footBottom, -footHalf, footTop, pen), p.line(footHalf, footBottom, footHalf, footTop, pen);
      level(c, -footHalf, footHalf, footBottom, -5.0 * sp, sp);
      c.bottom -= 6.0 * sp;
    } else {
      p.broken(-footHalf, footBottom, footTop, sp), p.broken(footHalf, footBottom, footTop, sp);
      open.push_back("基礎の幅（端は描いていない）");
    }
    upright(c, footHalf, footBottom, 0, 6.0 * sp, sp, "根入れ " + thousands(f.embedmentMm));
    upright(c, -footHalf, footBottom, footTop, -6.0 * sp, sp, "丈 " + thousands(f.footingDepthMm));
  } else {
    c.bottom = -4.0 * sp;
    if (f.embedmentMm > 0) c.said.push_back("基礎の根入れ " + thousands(f.embedmentMm));
    if (f.footingDepthMm > 0) c.said.push_back("基礎の丈 " + thousands(f.footingDepthMm));
    if (f.footingWidthMm > 0) c.said.push_back("基礎の幅 " + thousands(f.footingWidthMm));
    open.push_back(f.embedmentMm > 0 ? "基礎の丈" : f.footingDepthMm > 0 ? "基礎の根入れ" : "基礎");
  }
  const bool fence = fenced && f.fenceHeightMm > 0;
  if (fenced && !fence) open.push_back("フェンスの高さ");  // lane codereview14: 「フェンス 0」
  if (fence) {
    // (Lane detailrest3: a fence alone goes down to its footing, whose top may be under the ground.)
    p.line(0, f.structure == "cb_fence" ? wallTop : footing ? std::min(footTop, 0.0) : 0, 0, top, fencePen);
    p.line(-1.5 * sp, top, 1.5 * sp, top, fencePen);
  }
  if (fenced && footing && !walled) {
    open.push_back("基礎の並び（続いた基礎か、柱ごとか）");
  }
  if (fenced) open.push_back("フェンスの支柱と製品");
  const double groundEdge = kSide * sp;  // (the words led out go on past it)
  ground(c, footing && footTop > 1.0 ? footHalf : half, std::max(groundEdge, footHalf + 4.0 * sp), std::max(groundEdge, footHalf + 4.0 * sp), sp);
  if (walled && fence) {
    upright(c, footing ? footHalf : half, wallTop, top, 6.0 * sp, sp, "フェンス " + thousands(f.fenceHeightMm));
    upright(c, footing ? -footHalf : -half, 0, top, footing ? -12.0 * sp : -16.0 * sp, sp);
    upright(c, footing ? footHalf : half, 0, wallTop, 6.0 * sp, sp);
  } else {
    upright(c, footing ? footHalf : half, 0, top, 6.0 * sp, sp);  // over the 根入れ, in one line
  }
  // The bars: the upright one in the middle, the level ones at their distance from the wall's top down.
  if (walled && t > 0 && f.barDiameterMm > 0 && f.barSpacingMm > 0) {
    const double foot = footing && !f.barAnchor.empty() ? footBottom + std::min(3.0 * sp, f.footingDepthMm / 4) : footing ? footTop : 0.0;
    p.line(0, foot, 0, wallTop - std::min(40.0, wallTop / 10), 0.25);
    for (double z = wallTop - (f.edgeBars ? std::min(100.0, wallTop / 10) : f.barSpacingMm); z > (footing ? footTop : 0.0) + 1.0; z -= f.barSpacingMm)
      p.dot(std::min(0.8 * sp, half / 2), z, 0.5 * sp);
    if (f.edgeBars && footing) p.dot(std::min(0.8 * sp, half / 2), footBottom + f.footingDepthMm / 2, 0.5 * sp);
  }
  if (walled) {
    if (f.structure == "cb_fence" && f.baseExisting) c.said.push_back("ブロックの部分は既存");
    if (f.barDiameterMm > 0 && f.barSpacingMm > 0) c.said.push_back("鉄筋（縦・横） 径 " + thousands(f.barDiameterMm) + "＠" + thousands(f.barSpacingMm));
    else if (!f.baseExisting) open.push_back("鉄筋");
    if (f.edgeBars) c.said.push_back("横筋：壁頂・基礎にもあり"), c.said.push_back("縦筋：端部・隅角部にもあり");
    if (f.barAnchor == "hook") c.said.push_back("鉄筋の末端：かぎ掛け");
    else if (f.barAnchor == "40d") c.said.push_back("縦筋の定着：径の 40 倍以上");
    if (f.noButtress) c.said.push_back("控壁：なし");
    else if (f.buttressSpacingMm > 0 || f.buttressProjectionMm > 0 || f.buttressHeightMm > 0) {
      c.said.push_back("控壁" + (f.buttressSpacingMm > 0 ? " ＠" + thousands(f.buttressSpacingMm) : std::string()) +
                       (f.buttressProjectionMm > 0 ? " 突出 " + thousands(f.buttressProjectionMm) : std::string()) +
                       (f.buttressHeightMm > 0 ? " 高さ " + thousands(f.buttressHeightMm) : std::string()) + "（この断面には描いていない）");
      if (f.buttressHeightMm <= 0 && !f.baseExisting) open.push_back("控壁の高さ");
    }
    else if (!f.baseExisting) open.push_back("控壁の有無");
    if (!f.blockClass.empty()) c.said.push_back("ブロックの種別：" + f.blockClass);
  }
  if (f.onRetainingWall) c.said.push_back("地面の線は擁壁の天端");
  if (!open.empty() && !existing) {
    std::string words;
    for (const std::string& o : open) words += (words.empty() ? "" : "・") + o;
    c.said.push_back("未入力：" + words);
  }
  return c;
}

// Lane detailrest3: a 擁壁 by its height, the one size kept of it: its face on the low side, its top broken off (no thickness), its foot
// broken off in the ground. The ground it holds up has no height given: a chain line at the top, and said so.
std::optional<Cell> retainingCell(const RetainingWall& w, double sp) {
  if (w.heightMm <= 0) return std::nullopt;
  Cell c;
  Page p{c.items};
  const double pen = w.existing ? 0.18 : 0.5, foot = -5.0 * sp, back = -7.0 * sp, edge = kSide * sp;
  c.title = (w.structure.empty() ? std::string("擁壁") : w.structure) + (w.existing ? "（既存）" : "");
  c.left = c.right = edge;
  c.top = w.heightMm, c.bottom = foot;
  p.line(0, foot, 0, w.heightMm, pen);
  p.line(back, w.heightMm, 0, w.heightMm, pen);
  p.broken(back, w.heightMm - 9.0 * sp, w.heightMm, sp);
  p.across({back, foot}, {0, foot}, sp);  // the foot's break lies across it
  p.ground(0, 0, edge, sp);
  p.line(-edge, w.heightMm, back, w.heightMm, 0.18, Pen::Visible, 1);
  upright(c, 0, 0, w.heightMm, 8.0 * sp, sp);
  if (!w.note.empty()) c.said.push_back("備考：" + w.note);
  if (w.existing) return c;
  c.said.push_back("未入力：" + std::string(w.structure.empty() ? "構造・" : "") +
                   "高い側の地盤の高さ（鎖線は天端の高さ）・天端と底の厚さ・底版・根入れ・鉄筋・水抜き穴と裏込め");
  return c;
}

std::optional<Cell> workCell(const ExteriorWork& w, double sp) {
  if (w.heightMm <= 0) return std::nullopt;
  Cell c;
  Page p{c.items};
  c.title = exteriorKindName(w.kind);
  c.top = w.heightMm;
  c.bottom = -4.0 * sp;
  if (w.kind == "gate") {
    const double wide = w.points.size() > 1 ? std::hypot(w.points[1][0] - w.points[0][0], w.points[1][1] - w.points[0][1]) : 0;
    if (wide < 1.0) return std::nullopt;
    c.title += "（正面）";
    p.box(-wide / 2, 0, wide / 2, w.heightMm, 0.35);
    c.left = wide / 2 + 6.0 * sp, c.right = wide / 2 + 14.0 * sp;
    ground(c, 0, c.left, c.right, sp);
    level(c, -wide / 2, wide / 2, w.heightMm, 4.0 * sp, sp);
    upright(c, wide / 2, 0, w.heightMm, 6.0 * sp, sp);
    c.said.push_back("仕上げ：" + (w.finish.empty() ? std::string("未入力") : w.finish));
    c.said.push_back("未入力：割付・開く向き・柱と地面のすき（製品図による）");
    return c;
  }
  // 門柱: a gate wall by its thickness, a post by the short side of its outline.
  double t = w.thicknessMm;
  const bool outline = w.points.size() > 3 && std::hypot(w.points.front()[0] - w.points.back()[0], w.points.front()[1] - w.points.back()[1]) < 1.0;
  if (outline) {
    t = 1e300;
    for (std::size_t i = 0; i + 1 < w.points.size(); ++i)
      if (const double s = std::hypot(w.points[i + 1][0] - w.points[i][0], w.points[i + 1][1] - w.points[i][1]); s > 1.0) t = std::min(t, s);
  }
  if (t <= 0 || t > 1e299) return std::nullopt;
  // The footing by what is given of it, as a 塀's: with its depth and 根入れ it is drawn, its ends broken without its width.
  const bool footing = w.footingDepthMm > 0 && w.embedmentMm > 0, wide = footing && w.footingWidthMm > 0;
  const double half = t / 2, footTop = w.footingDepthMm - w.embedmentMm, footBottom = -w.embedmentMm;
  const double footHalf = !footing ? half : wide ? std::max(w.footingWidthMm / 2, half) : half + 8.0 * sp;
  c.left = c.right = std::max(kSide * sp, footHalf + 14.0 * sp);
  const double from = footing ? std::min(footTop, w.heightMm) : 0.0;
  p.line(-half, from, -half, w.heightMm, 0.5), p.line(half, from, half, w.heightMm, 0.5), p.line(-half, w.heightMm, half, w.heightMm, 0.5);
  std::string open;
  const auto missing = [&](const char* what) { open += (open.empty() ? "" : "・") + std::string(what); };
  if (footing) {
    p.line(-footHalf, footTop, footTop < 1.0 ? -half : footHalf, footTop, 0.5);
    if (footTop < 1.0) p.line(half, footTop, footHalf, footTop, 0.5);
    p.line(-footHalf, footBottom, footHalf, footBottom, 0.5);
    p.mark({{-footHalf, footBottom}, {footHalf, footBottom}, {footHalf, footTop}, {-footHalf, footTop}}, draw::MarkOf::Concrete, sp);
    c.concrete = true;
    c.bottom = footBottom;
    if (wide) {
      p.line(-footHalf, footBottom, -footHalf, footTop, 0.5), p.line(footHalf, footBottom, footHalf, footTop, 0.5);
      level(c, -footHalf, footHalf, footBottom, -5.0 * sp, sp);
      c.bottom -= 6.0 * sp;
    } else {
      p.broken(-footHalf, footBottom, footTop, sp), p.broken(footHalf, footBottom, footTop, sp);
      missing("基礎の幅（端は描いていない）");
    }
    upright(c, footHalf, footBottom, 0, 8.0 * sp, sp, "根入れ " + thousands(w.embedmentMm));
    upright(c, -footHalf, footBottom, footTop, -6.0 * sp, sp, "丈 " + thousands(w.footingDepthMm));
  } else {
    p.broken(-half, -4.0 * sp, 0, sp), p.broken(half, -4.0 * sp, 0, sp);
    if (w.footingWidthMm <= 0 && w.footingDepthMm <= 0 && w.embedmentMm <= 0) {
      missing("基礎");
    } else {
      for (const auto& [value, name] : {std::pair{w.footingWidthMm, "基礎の幅"}, std::pair{w.footingDepthMm, "基礎の丈"}, std::pair{w.embedmentMm, "基礎の根入れ"}})
        if (value > 0) c.said.push_back(std::string(name) + " " + thousands(value));
        else missing(name);
    }
  }
  const double groundEdge = std::max(kSide * sp, footHalf + 4.0 * sp);
  ground(c, footing && footTop > 1.0 ? footHalf : half, groundEdge, groundEdge, sp);
  level(c, -half, half, w.heightMm, 4.0 * sp, sp);
  upright(c, footHalf, 0, w.heightMm, 8.0 * sp, sp);
  c.said.push_back("仕上げ：" + (w.finish.empty() ? std::string("未入力") : w.finish));
  if (w.barDiameterMm > 0 || w.barSpacingMm > 0)
    c.said.push_back("鉄筋 径 " + (w.barDiameterMm > 0 ? thousands(w.barDiameterMm) : std::string("未入力")) + "＠" + (w.barSpacingMm > 0 ? thousands(w.barSpacingMm) : std::string("未入力")) + "（位置は描いていない）");
  else missing("鉄筋");
  missing("中の構造");
  c.said.push_back("未入力：" + open);
  return c;
}

// By characters (Japanese has no spaces), a number whole; what must not begin a line (「・」「、」「）」) hangs on the one before.
std::vector<std::string> wrapped(const std::string& text, double width) {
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
}  // namespace

std::vector<ExteriorSectionSheet> exteriorSectionSheets(const Document& document) {
  std::vector<ExteriorSectionSheet> out;
  const SiteFences fences = siteFencesOf(document);
  const ExteriorWorks works = exteriorWorksOf(document);
  const auto marks = exteriorMarks(works);
  const SiteDrainage drainage = siteDrainageOf(document);
  bool walls = false;
  // One scale for the sheet: 1:20, smaller when the highest does not fit.
  double sp = 20.0;
  std::vector<Cell> cells;
  std::string undrawn;
  for (const double scale : {20.0, 30.0, 50.0}) {
    sp = scale;
    cells.clear(), undrawn.clear(), walls = false;
    const auto put = [&](const std::string& mark, std::optional<Cell> made) {
      if (!made) {
        undrawn += (undrawn.empty() ? "" : "・") + mark;
        return;
      }
      for (Cell& c : cells)
        if (c.key() == made->key()) {
          c.marks += "・" + mark;
          return;
        }
      made->marks = mark;
      cells.push_back(std::move(*made));
    };
    for (std::size_t i = 0; i < fences.fences.size(); ++i)
      if (const SiteFence& f = fences.fences[i]; f.status != "remove")
        if (auto made = fenceCell(f, sp); made || f.status == "new") put("塀" + std::to_string(i + 1), std::move(made));
    for (std::size_t i = 0; i < works.works.size(); ++i)
      if (const ExteriorWork& w = works.works[i]; w.status == "new" && (w.kind == "gate" || w.kind == "gate_post")) put(marks[i], workCell(w, sp));
    for (std::size_t i = 0; i < drainage.walls.size(); ++i)  // lane detailrest3
      if (auto made = retainingCell(drainage.walls[i], sp); made || !drainage.walls[i].existing) walls = walls || made, put("擁壁" + std::to_string(i + 1), std::move(made));
    if (std::all_of(cells.begin(), cells.end(), [&](const Cell& c) { return (c.top - c.bottom) / sp < 120.0 && (c.left + c.right) / sp < kPaperWidth; })) break;
  }
  if (cells.empty()) return out;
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
      if (c.concrete) v.hatchPatterns.insert(draw::patternOf(draw::MarkOf::Concrete));
      for (Item i : c.items) {
        if (i.pen == Pen::Ground) v.hatchPatterns.insert(draw::patternOf(draw::MarkOf::Ground));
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
  for (std::size_t k = 0; k < out.size(); ++k) {
    ExteriorSectionSheet& s = out[k];
    draw::View& v = s.view;
    v.spec = draw::sectionView(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0));
    v.spec.paperScale = v.spec.hatchScale = sp;
    v.spec.annotations = v.spec.grid = v.spec.levels = false;
    v.spec.withoutSite = true;
    v.spec.title = s.name = std::string(walls ? kExteriorSectionWallTitle : kExteriorSectionTitle) + (k ? " " + std::to_string(k + 1) : std::string());
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const Item& i : v.items)
      for (const gp_Pnt2d& p : i.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    v.minU = x0, v.minV = y0, v.maxU = x1, v.maxV = y1;
    v.calculationNotes = {"符号は外構図・外構表と同じ。人が入れた寸法だけを描いた図で、「未入力」の物は、造る前に決める。",
                          "高さは塀の足元の低い側の地盤（擁壁の上は天端）から。鉄筋は径と間隔を示す印で、位置と継手は配筋の図による。",
                          "塀の決まり（令第61条・第62条の8）との比べは仕様表・申請の確かめ。構造が足りる事を示す図ではない。"};
    if (walls) v.calculationNotes.push_back("擁壁の高さは、入れた値を低い側の地盤から天端までとして描いた。擁壁が土を支えられるかは、この図では分からない（未評価。擁壁の構造図・許可や確認の図書による）。");
    if (!undrawn.empty()) v.calculationNotes.push_back("高さか大きさが未入力で、描いていない物：" + undrawn + "。");
  }
  return out;
}
}  // namespace sbr::doc
