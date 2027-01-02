// The flashing where a roof ends against a wall that stands higher (C1-1: 雨押さえ, the sheet
// that turns the water back onto the roof there): along the roof's sides against walls and round
// its holes, a strip lying on the roof and an upstand against the wall. And the sheet in the
// valleys where the roof runs into the slope of a roof it is joined to (谷板金).
#pragma once

#include <vector>

#include <TopoDS_Shape.hxx>

#include "sbr/Types.h"
#include "sbr/geom/Roof.h"

namespace sbr::geom {

struct RoofFlashingSpec {
  double rise = 120.0;   // of the upstand above the roof's upper surface, measured upright (立上り)
  double width = 150.0;  // of the strip on the roof, in plan from the wall's line (屋根面にかかる幅)
  double sheet = 3.0;    // thickness of the sheet as modelled, measured upright
};

struct RoofFlashing {
  TopoDS_Shape solid;         // one piece per run (a compound of solids where there are several)
  double length = 0.0;        // along the roof's upper edge at the walls (mm), sloping stretches at their true length
  double levelLength = 0.0;   // of that, where the edge is level (the top of a slope: 水上)
  double slopingLength = 0.0; // of that, where it runs up the slope (流れ方向)
  int sides = 0;              // sides of the roof it runs along
  double valleyLength = 0.0;  // of the valleys where the roof meets the slopes of its partners (mm, true length)
};

// `spec`: the roof's sizes; `roof`: the roof as it stands in the same frame (the solid its sizes
// make, or what is left of it where it is joined to other roofs). The flashing lies on that
// solid, within each side against a wall from corner to corner (round the corner where the next
// side is against a wall too). Refused when the roof has no side against a wall, a size is not
// usable, or nothing of the roof is left at those sides.
// `partners`: the roofs it is joined to, as they stand in the same frame (geom::joinRoofs). Where
// the roof's upper faces end on a partner's upper face (a valley: a lower wing run into a slope),
// a sheet lies in the valley, `width` to either side of its line in plan, on both roofs. With a
// valley, a roof with no side against a wall is not refused.
Result<RoofFlashing> makeRoofFlashing(const RoofSpec& spec, const TopoDS_Shape& roof, const RoofFlashingSpec& flashing = {},
                                      const std::vector<TopoDS_Shape>& partners = {});

}  // namespace sbr::geom
