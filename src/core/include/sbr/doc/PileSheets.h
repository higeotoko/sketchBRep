#pragma once

// Lane pile2 (docs/lanes/pile2.md): the piles (lane pile1's foundation_piles) on paper: the 杭位置図, the 杭の仕様表, the
// piles' place table, the mark (⊕) the 基礎・土台伏図 and the 杭位置図 draw, and each pile's place read from the grid
// lines. Everything read from construction::foundationPiles (the inputs as given): nothing guessed; what is not given is
// 未入力. A house without piles has none of it (no sheet, no row, no mark).

#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt2d.hxx>

#include "sbr/doc/Document.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

struct PilePoint {
  std::string n;  // P1...
  double x = 0, y = 0;  // world mm
  std::optional<double> length;  // its own or the spec's
  bool onStem = false, offFoundation = false;
  std::string under;  // the concrete over it, in words (立上り・耐圧盤 ...)
};
struct PilePlan {
  std::string foundation, name, type;  // the foundation plan's id, name, type (mat / strip / pads)
  std::string json;  // its foundation_piles entry (spec, spec_fields, checks ...)
  std::vector<PilePoint> piles;
};

// The foundation plans with piles placed (empty: a house without piles).
std::vector<PilePlan> pilePlans(const Document& document);
bool hasPiles(const Document& document);

// The pile's place from the model's grid lines (the first visible grid): "X2・Y1" on both lines, "X2+455・Y1" off one
// (the distance from the nearest line, mm). Empty when the model has no grid.
std::string pileGridReference(const Document& document, double x, double y);

// The 杭の仕様表: each spec field (未入力 where not given), the count (model / 図書), the lengths' total and the source;
// the notes name the rows of foundation_piles' checks that are 要確認 / 未評価 / 未入力.
draw::Table pileSpecTable(const Document& document);
// The piles' places: 番号, 位置（通り芯から）, 杭頭（上の基礎）, 長さ.
draw::Table pilePlaceTable(const Document& document);

// The pile's mark (⊕: a circle 1.6 mm in radius on paper with its cross) centred at `at`; `unit` is 1 mm on paper in
// the coordinates of `at`.
std::vector<draw::Item> pileMark(const gp_Pnt2d& at, double unit);
// How far the mark reaches from its centre on paper (mm): its cross's arms (lane symscale: words beside it keep clear).
inline constexpr double kPileMarkReachMm = 2.2;

}  // namespace sbr::doc
