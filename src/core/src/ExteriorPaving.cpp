// Lane exterior3 (docs/lanes/exterior3.md): the construction set's 舗装の断面図 (1:10): each new 駐車スペース・アプローチ・舗装・犬走り cut
// across at its edge, by the thicknesses a person gave and nothing more: a layer named without its thickness is a band with broken ends
// and 「厚さ 未入力」, a layer not given is told in words. The same section once for all it is of. See ExteriorWorks.h.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "ExteriorSectionCells.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/ExteriorWorks.h"

namespace sbr::doc {
namespace {
using namespace section_cells;

constexpr double kReach = 44.0;  // mm on paper: how much of the surface is drawn, from its edge
constexpr double kBand = 5.0;    // mm on paper: a layer whose thickness is not given

// A layer's mark by what its words say it is (MaterialMark.h, lane marks1); None: by its name alone.
draw::MarkOf materialOf(const std::string& words) {
  const auto has = [&](const char* w) { return words.find(w) != std::string::npos; };
  if (has("砕石") || has("割栗") || has("割ぐり") || has("クラッシャ")) return draw::MarkOf::Gravel;
  if (has("コンクリート") && !has("ブロック") && !has("平板") && !has("アスファルト"))
    return has("鉄筋") || has("メッシュ") || has("金網") ? draw::MarkOf::Concrete : draw::MarkOf::PlainConcrete;
  return draw::finishMarkOf(words);
}

std::optional<Cell> pavingCell(const ExteriorWork& w, double sp) {
  if (w.thicknessMm <= 0 && w.bedMm <= 0 && w.baseMm <= 0) return std::nullopt;
  Cell c;
  Page p{c.items};
  c.title = exteriorKindName(w.kind);
  const double end = kReach * sp;
  std::string open;
  const auto missing = [&](const std::string& what) { open += (open.empty() ? "" : "・") + what; };
  struct Layer {
    const char* name;
    std::string words;
    double thickness;
  };
  double z = 0, right = end;
  struct Told {
    double at, shown;
    std::string text;
  };
  std::vector<Told> told;  // from the top down: each layer's words, spread where the layers are thinner than their words
  double jointFrom = 0, jointTo = 0;
  for (const Layer& l : {Layer{"表層", w.finish, w.thicknessMm}, Layer{"下地", w.bed, w.bedMm}, Layer{"砕石", w.base, w.baseMm}}) {
    const bool face = l.name == std::string("表層");
    const draw::MarkOf material = materialOf(l.words);
    if (!face && l.words.empty() && l.thickness <= 0) {
      missing(l.name);
      continue;
    }
    const double bottom = z - (l.thickness > 0 ? l.thickness : kBand * sp);
    double from = 0;
    if (face && w.jointWidthMm > 0) {  // one joint, through the face
      jointFrom = 0.45 * end - w.jointWidthMm / 2, jointTo = jointFrom + w.jointWidthMm;
      p.line(jointFrom, z, jointFrom, bottom, 0.25), p.line(jointTo, z, jointTo, bottom, 0.25);
      addMark(c, 0, bottom, jointFrom, z, material, sp);
      from = jointTo;
    }
    addMark(c, from, bottom, end, z, material, sp);
    if (face) {
      p.line(0, z, end, z, 0.5);
    }
    p.line(0, bottom, end, bottom, face ? 0.35 : 0.25);
    if (l.thickness > 0) {
      p.line(0, z, 0, bottom, 0.35);
      c.dims.push_back({gp_Pnt2d(end, bottom), gp_Pnt2d(end, z), gp_Vec2d(6.0 * sp, 0), std::string()});
      told.push_back({(z + bottom) / 2, (z + bottom) / 2, l.name + std::string(" ") + thousands(l.thickness)});
    } else {
      p.broken(0, bottom, z, sp);
      told.push_back({(z + bottom) / 2, (z + bottom) / 2, std::string(l.name) + "　厚さ 未入力"});
      missing(std::string(l.name) + "の厚さ");
    }
    p.broken(end, bottom, z, sp);  // it goes on
    c.said.push_back(std::string(l.name) + "：" + (l.words.empty() ? "材料 未入力" : l.words));
    if (l.words.empty()) missing(std::string(l.name) + "の材料");
    z = bottom;
  }
  for (std::size_t i = 1; i < told.size(); ++i) told[i].shown = std::min(told[i].shown, told[i - 1].shown - 4.0 * sp);
  for (const Told& t : told) {
    const double x0 = end + 6.0 * sp, x1 = x0 + 3.0 * sp;
    p.line(x0, t.at, x1, t.shown);
    Item words = draw::placing::word(Pen::Text, gp_Pnt2d(x1 + 0.6 * sp, t.shown), t.text, kWords);
    words.hAlign = 0, words.vAlign = 1;
    right = std::max(right, x1 + 1.6 * sp + wordWidth(t.text, kWords) * sp);
    c.items.push_back(std::move(words));
  }
  // What it lies on.
  addMark(c, draw::groundMark({{0, z}, {end, z}}, sp), draw::MarkOf::Ground);
  c.bottom = std::min(z, told.empty() ? z : told.back().shown) - 2.0 * sp;
  // Its edge: the 縁石 by its two sizes, its top level with the face; the ground beside it.
  double edge = 0;
  if (w.curbWidthMm > 0 && w.curbHeightMm > 0) {
    edge = -w.curbWidthMm;
    p.box(edge, -w.curbHeightMm, 0, 0, 0.5);
    addMark(c, edge, -w.curbHeightMm, 0, 0, materialOf(w.curb), sp);
    level(c, edge, 0, 0, 4.0 * sp, sp);
    upright(c, edge, -w.curbHeightMm, 0, -6.0 * sp, sp);
    c.bottom = std::min(c.bottom, -w.curbHeightMm - 2.0 * sp);
    c.top = std::max(c.top, 8.0 * sp);
  }
  const bool curb = !w.curb.empty() || w.curbWidthMm > 0 || w.curbHeightMm > 0;
  if (curb) {
    c.said.push_back("縁石：" + (w.curb.empty() ? std::string("材料 未入力") : w.curb) + "（天端を舗装の面にそろえて描いた）");
    if (w.curbWidthMm <= 0 || w.curbHeightMm <= 0) c.said.back() = "縁石：" + (w.curb.empty() ? std::string("材料 未入力") : w.curb) + "（描いていない）", missing("縁石の幅・丈");
  } else {
    missing("縁石の有無");
  }
  const double outer = edge - 14.0 * sp;
  groundLine(c, outer, edge, sp);
  c.left = std::max(c.left, -outer + 2.0 * sp);
  c.right = std::max(c.right, right);
  c.top = std::max(c.top, 4.0 * sp);
  if (!w.joint.empty() || w.jointWidthMm > 0 || w.jointSpacingMm > 0)
    c.said.push_back("目地：" + (w.joint.empty() ? std::string("材料 未入力") : w.joint) + (w.jointWidthMm > 0 ? "　幅 " + thousands(w.jointWidthMm) : "　幅 未入力") +
                     (w.jointSpacingMm > 0 ? "　＠" + thousands(w.jointSpacingMm) : "　間隔 未入力") + (w.jointWidthMm > 0 ? "（表層の厚さまで描いた）" : "（描いていない）"));
  else missing("目地");
  if (!w.slope.empty()) c.said.push_back("勾配 " + w.slope + "（この断面には描いていない）");
  if (!open.empty()) c.said.push_back("未入力：" + open);
  return c;
}
}  // namespace

std::vector<ExteriorSectionSheet> exteriorPavingSheets(const Document& document) {
  std::vector<ExteriorSectionSheet> out;
  const ExteriorWorks works = exteriorWorksOf(document);
  const auto marks = exteriorMarks(works);
  std::vector<Cell> cells;
  std::string undrawn;
  double sp = 10.0;
  for (const double scale : {10.0, 20.0}) {
    sp = scale;
    cells.clear(), undrawn.clear();
    for (std::size_t i = 0; i < works.works.size(); ++i) {
      const ExteriorWork& w = works.works[i];
      if (w.status != "new" || !exteriorKindIsPaved(w.kind)) continue;
      auto made = pavingCell(w, sp);
      if (!made) {
        undrawn += (undrawn.empty() ? "" : "・") + marks[i];
        continue;
      }
      const auto same = std::find_if(cells.begin(), cells.end(), [&](const Cell& c) { return c.key() == made->key(); });
      if (same != cells.end()) {
        same->marks += "・" + marks[i];
        continue;
      }
      made->marks = marks[i];
      cells.push_back(std::move(*made));
    }
    if (std::all_of(cells.begin(), cells.end(), [&](const Cell& c) { return (c.top - c.bottom) / sp < 110.0; })) break;
  }
  if (cells.empty()) return out;
  layOut(cells, sp, out);
  for (std::size_t k = 0; k < out.size(); ++k) {
    setUpSheet(out[k], std::string(kExteriorPavingTitle) + (k ? " " + std::to_string(k + 1) : std::string()), sp);
    auto& notes = out[k].view.calculationNotes;
    notes = {"符号は外構図・外構表と同じ。人が入れた厚さだけを寸法にした図で、「未入力」の物は、造る前に決める。端の折れ線は、その先に続く所。",
             "層の中の印は、名前から材料が分かる物だけに付けた（凡例）。印の無い層は名前を見る。",
             "車の重さや地盤に対して厚さが足りるかは見ていない（未評価）。"};
    if (!undrawn.empty()) notes.push_back("厚さが 1 つも未入力で、描いていない物：" + undrawn + "。");
  }
  return out;
}
}  // namespace sbr::doc
