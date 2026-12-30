// Lane drawfix3 (docs/lanes/drawfix3.md): the packing between a foundation's top and the sill on it, drawn and named by one part
// on every section that shows the two (the 矩計図, the 部分詳細図, the details of a step and a stair). The model has no solid for it:
// it is the gap between the stem's top and the sill's underside, its height as they stand; its kind as given (床下の換気).
#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <gp_Ax3.hxx>
#include <gp_Pnt2d.hxx>

#include "sbr/doc/Document.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc::detail {
std::string packingKind(const Document& document);  // 気密パッキン / 基礎パッキン（換気） / 基礎パッキン (not given)
struct SillGap {
  double u0 = 0, v0 = 0, u1 = 0, v1 = 0;
};
// The gaps a plane cuts, in its coordinates.
std::vector<SillGap> sillGaps(const Document& document, const gp_Ax3& frame);
// Draws them in the window; the one nearest `centre`, to be named: its place and its words.
struct NamedPacking {
  gp_Pnt2d at;
  std::string words;
};
std::optional<NamedPacking> drawSillPacking(const Document& document, const gp_Ax3& frame, draw::View& view, const std::array<double, 4>& window, double paperScale,
                                            const gp_Pnt2d& centre);
}  // namespace sbr::doc::detail
