#pragma once

// Lane sashmodel1 (docs/lanes/sashmodel1.md): an opening cut to the inner size of its sash (内法) stands inside the sash's
// frame. To be looked at, the wall is given the hole the frame's outline needs; the model keeps the opening as it is, and
// with it every size, area and quantity.

#include <map>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

namespace sbr::draw {
// One opening to be shown wider: its corners (world) and what is added on each side.
struct FrameHole {
  gp_Pnt foot;   // the middle of its foot, on the face it was cut from
  gp_Vec along;  // unit, level, along the wall
  double w = 0, h = 0, side = 0, head = 0, below = 0;
  // On the wall's room face the hole ends at the 額縁's outline instead: from the foot towards the room (unit; null: as
  // outside), how far the wall's middle is that way, and what is added there.
  gp_Vec room{0, 0, 0};
  double middle = 0, roomSide = 0, roomHead = 0, roomBelow = 0;
};
// Wall id -> its openings to be shown wider.
using FrameHoles = std::map<std::string, std::vector<FrameHole>>;

// `wall` (where the hole's numbers are: world) with the hole's corners moved out. The faces and edges stay the same ones in
// the same order (a face picked in the view is told by its number). Null: not a plain hole of eight corners with straight
// edges, or something of the wall is in the way.
TopoDS_Shape widened(const TopoDS_Shape& wall, const FrameHole& hole);
}  // namespace sbr::draw
