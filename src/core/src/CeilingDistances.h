#pragma once
// Lane ceiling2 (docs/lanes/ceiling2.md): the distances to what is on a ceiling, as the 天井伏図 (CeilingPlan.cpp) and the
// construction set's 電灯・コンセント図 (LightingDrawing.cpp) both write them.
#include <vector>

#include <gp_Pnt2d.hxx>

#include "sbr/draw/Drawing.h"

namespace sbr::doc::ceiling {

struct Rect {
  double x0, y0, x1, y1;
  bool meets(const Rect& o) const { return x0 < o.x1 && o.x0 < x1 && y0 < o.y1 && o.y0 < y1; }
};
// A place measured: its distance across the sheet, up it, or both (a light on a wall: along the wall alone).
struct Stop {
  gp_Pnt2d at;
  bool across = true, up = true;
};
// In one room (`area`, view units): from the nearer wall's face to the places one after another, across and up; a place
// already told by another's distance is not told again. The lines go beside the symbols (`symbols`), off the distances
// written before (`written`, added to). `marks`: where the lines and the values will be, for the words to keep off.
void addDistances(const std::vector<gp_Pnt2d>& area, const std::vector<Stop>& stops, const std::vector<Rect>& symbols, double unit,
                  double textHeight, std::vector<draw::DimensionMark>& out, std::vector<draw::Item>& marks, std::vector<Rect>& written);

}  // namespace sbr::doc::ceiling
