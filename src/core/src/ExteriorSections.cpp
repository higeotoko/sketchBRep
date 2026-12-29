// Lane detailrest2 (docs/lanes/detailrest2.md): the construction set's 塀・門の断面図 (1:20): each new 塀 (SiteFence.h) and 門柱
// cut across, each 門扉 from its front, by the sizes a person gave and nothing more. What is not given (a footing's width, a
// buttress's height, a fence's posts) is told as 未入力, never drawn by a usual size. See ExteriorWorks.h.
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "MarkPlacing.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/SiteFence.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using draw::placing::thousands;
using draw::placing::wordWidth;

constexpr double kWords = 2.5, kName = 3.0, kLine = 4.2, kSide = 26.0, kBetween = 8.0;  // mm on paper
constexpr double kPaperWidth = 374.0, kPaperHeight = 193.0;  // A3's drawing less the notes and the caption (as JoineryElevations.cpp)

struct Cell {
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
    const double m = (z0 + z1) / 2, s = std::min(1.2 * sp, (z1 - z0) / 4);
    line(x, z0, x, m - s), line(x, m - s, x + s, m), line(x + s, m, x - s, m), line(x - s, m, x, m + s), line(x, m + s, x, z1);
  }
};
void upright(Cell& c, double x, double z0, double z1, double off, const std::string& words = {}) {
  c.dims.push_back({gp_Pnt2d(x, z0), gp_Pnt2d(x, z1), gp_Vec2d(off, 0), words.empty() ? thousands(std::abs(z1 - z0)) : words});
}
void ground(Cell& c, double half, double left, double right, double sp) {
  Page p{c.items};
  for (const auto& [a, b] : {std::pair{-left, -half}, std::pair{half, right}}) {
    if (b - a < 1.0) continue;
    p.line(a, 0, b, 0, 0.35);
    for (double x = a + 1.0 * sp; x < b - 0.5 * sp; x += 2.5 * sp) p.line(x, 0, x - 1.0 * sp, -1.0 * sp);
  }
}

// `sp`: the scale. Nothing when its height is not given.
std::optional<Cell> fenceCell(const SiteFence& f, double sp) {
  const bool walled = f.structure != "fence", fenced = f.structure == "fence" || f.structure == "cb_fence";
  if ((walled && f.wallHeightMm <= 0) || (f.structure == "fence" && f.fenceHeightMm <= 0)) return std::nullopt;
  Cell c;
  Page p{c.items};
  c.title = fenceStructureName(f.structure);
  const double t = walled ? f.thicknessMm : 0, half = t / 2, wallTop = walled ? f.wallHeightMm : 0;
  const double top = wallTop + (fenced ? f.fenceHeightMm : 0);
  c.left = c.right = kSide * sp;
  c.top = top;
  std::vector<std::string> open;
  // The footing: its top and bottom as given; its width is not, so its two ends are left broken.
  const bool footing = f.embedmentMm > 0 && f.footingDepthMm > 0;
  const double footTop = -(f.embedmentMm - f.footingDepthMm), footBottom = -f.embedmentMm;
  const double footHalf = half + 8.0 * sp;
  if (walled) {
    const double from = footing ? std::min(footTop, wallTop) : 0.0;
    if (t > 0) {
      p.line(-half, from, -half, wallTop, 0.5), p.line(half, from, half, wallTop, 0.5), p.line(-half, wallTop, half, wallTop, 0.5);
      c.dims.push_back({gp_Pnt2d(-half, wallTop), gp_Pnt2d(half, wallTop), gp_Vec2d(0, (fenced ? -6.0 : 4.0) * sp), thousands(t)});
    } else {
      p.line(0, from, 0, wallTop, 0.5);  // no thickness: its middle only
      open.push_back("厚さ");
    }
    if (!footing) p.broken(0, -4.0 * sp, 0, sp);
  }
  if (footing) {
    p.line(-footHalf, footTop, footTop < 1.0 ? -half : footHalf, footTop, 0.5);
    if (footTop < 1.0) p.line(half, footTop, footHalf, footTop, 0.5);
    p.line(-footHalf, footBottom, footHalf, footBottom, 0.5);
    p.broken(-footHalf, footBottom, footTop, sp), p.broken(footHalf, footBottom, footTop, sp);
    upright(c, footHalf, footBottom, 0, 6.0 * sp, "根入れ " + thousands(f.embedmentMm));
    upright(c, -footHalf, footBottom, footTop, -6.0 * sp, "丈 " + thousands(f.footingDepthMm));
    c.bottom = footBottom;
    open.push_back("基礎の幅（端は描いていない）");
  } else {
    c.bottom = -4.0 * sp;
    if (f.embedmentMm > 0) c.said.push_back("基礎の根入れ " + thousands(f.embedmentMm));
    if (f.footingDepthMm > 0) c.said.push_back("基礎の丈 " + thousands(f.footingDepthMm));
    open.push_back(f.embedmentMm > 0 ? "基礎の丈" : f.footingDepthMm > 0 ? "基礎の根入れ" : "基礎");
  }
  if (fenced) {
    p.line(0, f.structure == "cb_fence" ? wallTop : 0, 0, top, 0.35, Pen::Visible, 1);
    p.line(-1.5 * sp, top, 1.5 * sp, top, 0.35);
    open.push_back("フェンスの支柱と製品");
  }
  ground(c, footing && footTop > 1.0 ? footHalf : half, c.left, c.right, sp);
  if (walled && fenced) {
    upright(c, footing ? footHalf : half, wallTop, top, 6.0 * sp, "フェンス " + thousands(f.fenceHeightMm));
    if (f.fenceHeightMm > 0) upright(c, footing ? -footHalf : -half, 0, top, footing ? -12.0 * sp : -16.0 * sp);
    upright(c, footing ? footHalf : half, 0, wallTop, 6.0 * sp, thousands(wallTop));
  } else {
    upright(c, footing ? footHalf : half, 0, top, 6.0 * sp);  // over the 根入れ, in one line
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
    else if (f.buttressSpacingMm > 0 || f.buttressProjectionMm > 0)
      c.said.push_back("控壁" + (f.buttressSpacingMm > 0 ? " ＠" + thousands(f.buttressSpacingMm) : std::string()) +
                       (f.buttressProjectionMm > 0 ? " 突出 " + thousands(f.buttressProjectionMm) : std::string()) + "（この断面には描いていない）");
    else if (!f.baseExisting) open.push_back("控壁の有無");
    if (!f.blockClass.empty()) c.said.push_back("ブロックの種別：" + f.blockClass);
  }
  if (f.onRetainingWall) c.said.push_back("地面の線は擁壁の天端");
  if (!open.empty()) {
    std::string words;
    for (const std::string& o : open) words += (words.empty() ? "" : "・") + o;
    c.said.push_back("未入力：" + words);
  }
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
    c.dims.push_back({gp_Pnt2d(-wide / 2, w.heightMm), gp_Pnt2d(wide / 2, w.heightMm), gp_Vec2d(0, 4.0 * sp), thousands(wide)});
    upright(c, wide / 2, 0, w.heightMm, 6.0 * sp);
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
  c.left = c.right = std::max(kSide * sp, t / 2 + 14.0 * sp);
  p.line(-t / 2, 0, -t / 2, w.heightMm, 0.5), p.line(t / 2, 0, t / 2, w.heightMm, 0.5), p.line(-t / 2, w.heightMm, t / 2, w.heightMm, 0.5);
  p.broken(-t / 2, -4.0 * sp, 0, sp), p.broken(t / 2, -4.0 * sp, 0, sp);
  ground(c, t / 2, c.left, c.right, sp);
  c.dims.push_back({gp_Pnt2d(-t / 2, w.heightMm), gp_Pnt2d(t / 2, w.heightMm), gp_Vec2d(0, 4.0 * sp), thousands(t)});
  upright(c, t / 2, 0, w.heightMm, 8.0 * sp);
  c.said.push_back("仕上げ：" + (w.finish.empty() ? std::string("未入力") : w.finish));
  c.said.push_back("未入力：基礎・鉄筋・中の構造");
  return c;
}

std::vector<std::string> wrapped(const std::string& text, double width) {  // by characters: Japanese has no spaces
  std::vector<std::string> out;
  std::string line;
  for (std::size_t p = 0; p < text.size();) {
    std::size_t next = p + 1;
    while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
    if (!line.empty() && wordWidth(line + text.substr(p, next - p), kWords) > width) out.push_back(line), line.clear();
    line += text.substr(p, next - p);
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
  // One scale for the sheet: 1:20, smaller when the highest does not fit.
  double sp = 20.0;
  std::vector<Cell> cells;
  std::string undrawn;
  for (const double scale : {20.0, 30.0, 50.0}) {
    sp = scale;
    cells.clear(), undrawn.clear();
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
      if (fences.fences[i].status == "new") put("塀" + std::to_string(i + 1), fenceCell(fences.fences[i], sp));
    for (std::size_t i = 0; i < works.works.size(); ++i)
      if (const ExteriorWork& w = works.works[i]; w.status == "new" && (w.kind == "gate" || w.kind == "gate_post")) put(marks[i], workCell(w, sp));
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
  for (std::size_t k = 0; k < out.size(); ++k) {
    ExteriorSectionSheet& s = out[k];
    draw::View& v = s.view;
    v.spec = draw::sectionView(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0));
    v.spec.paperScale = v.spec.hatchScale = sp;
    v.spec.annotations = v.spec.grid = v.spec.levels = false;
    v.spec.withoutSite = true;
    v.spec.title = s.name = std::string(kExteriorSectionTitle) + (k ? " " + std::to_string(k + 1) : std::string());
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const Item& i : v.items)
      for (const gp_Pnt2d& p : i.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    v.minU = x0, v.minV = y0, v.maxU = x1, v.maxV = y1;
    v.calculationNotes = {"符号は外構図・外構表と同じ。人が入れた寸法だけを描いた図で、「未入力」の物は、造る前に決める。",
                          "高さは塀の足元の低い側の地盤（擁壁の上は天端）から。鉄筋は径と間隔を示す印で、位置と継手は配筋の図による。",
                          "塀の決まり（令第61条・第62条の8）との比べは仕様表・申請の確かめ。構造が足りる事を示す図ではない。"};
    if (!undrawn.empty()) v.calculationNotes.push_back("高さか大きさが未入力で、描いていない物：" + undrawn + "。");
  }
  return out;
}
}  // namespace sbr::doc
