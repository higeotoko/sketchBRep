#pragma once
// Lane plainelev1 (docs/lanes/plainelev1.md): how a window or a door looks from the front, in one place: the elevations and
// the sections draw it, and a 展開図 or a 建具表 can. The general look only (the frame's double line, the leaves and where
// they meet, the way they open, FIX, an entrance door's panels and grip): never a maker's own section or design.
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
struct OpeningRow;
}  // namespace sbr::doc
namespace sbr::draw {
// The widths of its lines, mm on paper.
inline constexpr double kFrontOutline = 0.25, kFrontLine = 0.13;
// `row`'s front for a drawing at 1:`scale`, in mm of the model: 0, 0 its lower left corner as the viewer sees it.
// `fromCutSide`: the viewer stands on the side the opening was cut from (OpeningRow::normal points at them); else the other
// side, with left and right changed over. A hinged leaf's dashed lines meet at the side it hangs on (JIS A 0150).
std::vector<Item> openingFront(const doc::Document& document, const doc::OpeningRow& row, double scale, bool fromCutSide);
}  // namespace sbr::draw
