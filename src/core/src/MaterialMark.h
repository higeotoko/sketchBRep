#pragma once
// Lane marks1 (docs/lanes/marks1.md): the one place the marks of the materials in a cut are made (the 3 lines of reinforced
// concrete from edge to edge, the insulation's zigzag, the ground's strokes ...), for every drawing and for the legend's
// samples. Sizes are paper mm whatever the scale; `scale` is what one of them is in the drawing's own units. A pattern is
// counted from the drawing's origin, so parts of one material side by side go on into each other. Only lines: nothing is
// filled, and the lines are cut to the loops (even-odd: holes and re-entrant shapes), so PDF, DXF and JWW show the same.

#include <string>
#include <utility>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::draw {

enum class MarkOf {
  None,
  Concrete,       // 鉄筋コンクリート: three lines at 45 degrees, up to the right, from edge to edge
  PlainConcrete,  // 捨て・無筋コンクリート: the same, closer; none in a layer too thin for it
  OpenConcrete,   // コンクリート whose bars are not given: the reinforced one's lines, its name says so (docs/lanes/codereview17.md, ConcreteMark.h)
  Gravel,         // 砕石・割栗: between its two faces, a slant and a small V in turn
  Earth,          // 埋め戻し: a row of the ground's strokes under its top
  Ground,         // 地盤: groundMark under its line
  Timber,         // 木 構造材: both diagonals
  TimberMinor,    // 木 補助構造材: one diagonal, up to the right
  TimberLayer,    // 木造壁の柱・間柱の層を一つに描く時（小さい縮尺）: an open grid
  Fibre,          // 繊維系断熱材: one zigzag from face to face, on to the ends
  Board,          // 板状・発泡系断熱材: a grid at 45 degrees; a row of × where it is thin
  Plywood,        // 合板: lines along its faces
  Packing,        // a thin piece between two parts: slanted lines
  Plaster,        // モルタル・左官: dots
  TimberFinish,   // 木 化粧材: close slanted lines, up to the right
  Tile,           // 石・タイル: the same (its joints and its name tell it from the wood)
  Tatami,         // 畳: a close upright wave from face to face
  Sheet           // 防水層・防湿シート: one heavy line between its faces
};

using MarkLoop = std::vector<gp_Pnt2d>;
using MarkLines = std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>>;

// What the words of an insulation say it is: Fibre, Board, or None (not told).
MarkOf insulationMarkOf(const std::string& words);
// What the name of a layer of finish says it is: Plaster, TimberFinish, Tile, Tatami, Sheet, or None.
MarkOf finishMarkOf(const std::string& words);

// The lines of a material's mark in the area of `loops` (the outline first, then its holes). `along`: the way a layer runs
// (none given: its longest side).
MarkLines materialMark(const std::vector<MarkLoop>& loops, MarkOf material, double scale, const gp_Vec2d& along = gp_Vec2d(0, 0));
// A layer of `thickness` under the line `top` (left to right; it may step or slope): what is laid follows it, unbroken.
MarkLoop layerUnder(const std::vector<gp_Pnt2d>& top, double thickness);
MarkLines layerMark(const std::vector<gp_Pnt2d>& top, double thickness, MarkOf material, double scale);
// The ground under its line (left to right, the earth on its right-hand side): four strokes one way, four the other, in turn.
MarkLines groundMark(const std::vector<gp_Pnt2d>& surface, double scale);
// Where a part goes on: straight, with one peak and one hollow in its middle, a little past both ends.
std::vector<gp_Pnt2d> breakLineOf(const gp_Pnt2d& a, const gp_Pnt2d& b, double scale);

// The width a mark is drawn with on paper: thinner where bars are drawn in the part.
constexpr double kMarkWidth = 0.13, kMarkWidthOverBars = 0.10;
// The width (paper mm) a material's mark is drawn with; 0: kMarkWidth.
double markWidth(MarkOf material);
// The lines as items in the marks' own pen (a layer of its own in DXF and JWW).
std::vector<Item> markItems(const MarkLines& lines, double width = 0);
// The largest scale (1 : this) a cut's material is marked at; smaller drawings have the outline only.
constexpr double kMarkedScale = 50.0;

// The materials by the numbers of View::hatchPatterns (what a drawing's legend tells); 0: None.
int patternOf(MarkOf material);
MarkOf markOfPattern(int pattern);
const std::vector<int>& markPatterns();  // in the legend's order
const char* markName(MarkOf material);   // the legend's words
// The legend's sample, in the box (x0, y0)-(x1, y1): the mark as the drawings have it, in the material's own outline.
std::vector<Item> markSample(MarkOf material, double x0, double y0, double x1, double y1, double scale);

}  // namespace sbr::draw
