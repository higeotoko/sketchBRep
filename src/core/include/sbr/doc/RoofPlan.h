// 屋根伏図 of the construction set (docs/lanes/roofspec.md): the roofs seen from above, one sheet for the building.
//
// Everything is read from the roofs' shapes as they stand (joined, cut by the upper storey, with sides of their own), not
// from the kind they were made as: the upper faces meet in ridges, hips and valleys, and end in eaves, verges, high edges
// and against walls. A roof under a higher one is dotted where it is covered. With the outer walls' lines (壁芯, dashed),
// the grid lines, each slope's fall and pitch, the overhangs, the roofs' symbols of the 部位の構成表 (BuildUps.h), and the
// 竪樋 where the site's drainage has them, and the parts on the roofs (RoofParts.h). What the model does not hold is not drawn, and the drawing says so.
#pragma once
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_XY.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Object.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The view's preset (draw::ViewSpec::framingPreset), so nothing of the ordinary plans is drawn on it.
inline constexpr const char* kRoofPlanPreset = "roof_plan";
inline constexpr const char* kRoofPlanTitle = "屋根伏図";

enum class RoofLineKind {
  Eave,    // 軒先: the slope ends level, at its foot
  Verge,   // けらば: the slope ends along its fall
  High,    // 水上: the slope ends level, at its top (a 片流れ's)
  Wall,    // 壁際: against a wall that stands higher
  Edge,    // 屋根の端: of a level roof
  Ridge,   // 棟
  Hip,     // 隅棟
  Valley,  // 谷
  Break    // 勾配の変わり目
};
const char* roofLineWord(RoofLineKind kind);
struct RoofLine {
  RoofLineKind kind = RoofLineKind::Eave;
  ObjectId roof;
  gp_Pnt a, b;           // world, on the roof's upper surface
  bool covered = false;  // a higher roof is over it
};
// The lines of the visible roofs (kind roof) and canopies (庇), each straight run once, in pieces where a higher roof covers it.
std::vector<RoofLine> roofLines(const Document& document);
// An upper slope: its plan (the outer loop, then its holes) and its height z = a x + b y + c (world).
struct RoofSlope {
  ObjectId roof;
  std::vector<std::vector<gp_XY>> loops;
  double a = 0, b = 0, c = 0;
};
// The lines and slopes as read, for the parts on a roof (RoofParts.h). `always`: read even when hidden. The openings
// cut for its skylights are no ends of a roof: a slope is given without them.
struct RoofReading {
  std::vector<RoofLine> lines;
  std::vector<RoofSlope> slopes;
};
RoofReading roofReading(const Document& document, const ObjectId& always = {});
// The outer walls' lines (壁芯) of the storeys, each run once (world, z 0).
std::vector<std::pair<gp_Pnt, gp_Pnt>> outerWallLines(const Document& document);

bool hasRoofs(const Document& document);
draw::ViewSpec roofPlanSpec(const Document& document);
// The view (makeView gives it for this preset); `base`: the spec, the words' heights and the north, as makeView set them.
Result<draw::View> roofPlanView(const Document& document, draw::View base);
}  // namespace sbr::doc
