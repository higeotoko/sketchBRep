// Roofs that run into each other (C1-1: ridges at different heights, a lower wing into a higher
// roof's slope, an eave over a lower roof): each loses what of it lies inside the building under
// another, so that their faces meet (a valley where a wing runs into a slope) and none passes
// through another.
#pragma once

#include <vector>

#include <TopoDS_Shape.hxx>

#include "sbr/Types.h"
#include "sbr/geom/Roof.h"

namespace sbr::geom {

struct RoofJoin {
  std::vector<TopoDS_Shape> roofs;  // as given, each without what is another's or under another
  std::vector<bool> changed;        // which of them lost something
};

// `roofs`: the roofs' sizes in one frame. For each roof, taken from the solid its sizes make:
//  - what lies under another roof's underside within that roof's outline (the lines it bears on,
//    without its holes): the inside of the building that roof covers. What only passes under
//    another's overhang (outside its outline) stays: a lower roof runs on under a higher eave.
//  - where two roofs' slabs pass through each other, that stretch stays with the higher roof
//    (the one whose highest point is higher; of equals the earlier).
// Refused when a roof would lose everything (it lies wholly inside another's building), or a
// roof cannot be made from its sizes.
Result<RoofJoin> joinRoofs(const std::vector<RoofSpec>& roofs);

}  // namespace sbr::geom
