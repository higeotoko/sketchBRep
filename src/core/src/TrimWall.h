#pragma once
// Lane trimedit (G-D, docs/lanes/trimedit.md): a wall drawn by the wall tool as trim / extend reads
// it (Modeler.cpp, where walls and their joints are read; used by TrimExtend.cpp).

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Document.h"

namespace sbr::doc {

struct TrimWallInfo {
  gp_Pnt start;  // world: where its line starts (at its foot)
  gp_Dir dir, left;
  double length = 0.0;
  double z0 = 0.0, z1 = 0.0;
  // Per end (0 start, 1 end): the wall it is joined to there (a corner, a T, straight on), "" none.
  std::array<std::string, 2> joined;
  // Walls whose end is joined to this one (a T or a corner): name and where along this wall's line.
  std::vector<std::pair<std::string, double>> joinedHere;
  bool pinned = false;  // its ends are pinned to a grid (docs/129)
};

// None when `id` is not a wall as its tool made it (kind wall, a rectangle pushed up).
std::optional<TrimWallInfo> trimWallInfo(const Document& document, const ObjectId& id);

}  // namespace sbr::doc
