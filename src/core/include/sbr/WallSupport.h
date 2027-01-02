#pragma once
// Lane wallmove1 (docs/lanes/wallmove1.md, docs/lanes/compare2.md §2 1): the bearing walls of the wall calculation (筋かい・
// 面材・準耐力壁等) against the walls drawn. A drawn wall moved, deleted, made shorter or given an opening left its 筋かい and
// its share of the wall quantity where they were, told as enough. Each interval is compared with the walls drawn in its
// storey; one with no wall under it is not counted, with why (ConstructionWall: a reason, so the wall quantity, the 四分割法,
// the N values, the permit checks and the drawing set all say so).
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Document.h"

namespace sbr::doc { class Modeler; }

namespace sbr::construction {
// A wall drawn along X or Y (world mm). Hidden ones too: hiding a wall to look at the frame changes no value.
struct DrawnWall {
  doc::ObjectId id;
  std::string name;
  bool alongX = true;
  double across0 = 0, across1 = 0;  // its two faces
  double line = 0;                  // its reference line (the middle when it has none to read)
  double a = 0, b = 0;              // from end to end
  double z0 = 0, z1 = 0;
};
std::vector<DrawnWall> drawnWalls(const doc::Document& d);

// An interval of the wall calculation, in its storey (z0 its floor, z1 the next one's or the eaves').
struct WallInterval {
  bool alongX = true;
  double line = 0, a = 0, b = 0;
  double z0 = 0;
  std::optional<double> z1;
  bool partial = false;  // 腰壁・垂れ壁: its wall may be low, or cut by an opening
};
// Why no drawn wall holds the interval, in the person's words; empty when one does. `walls`: drawnWalls. A document with
// no wall drawn (a frame alone) is not compared: the caller does not ask.
std::string wallMissing(const std::vector<DrawnWall>& walls, const WallInterval& at);
// The bearing walls the walls drawn no longer hold, a line each (the wall quantity's walls_off): for the screen, after an edit.
std::vector<std::string> bearingWallsOff(const doc::Document& d);
// docs/lanes/uiwin2.md: the same intervals as places in the model (筋かい・面材・準耐力壁等), for the colours in a plan and on what
// no longer fits. off: no drawn wall holds it, or an opening is cut in it.
struct BearingBand {
  bool alongX = true;
  double line = 0, a = 0, b = 0;
  double z0 = 0, z1 = 0;
  bool off = false;
};
std::vector<BearingBand> bearingBands(const doc::Document& d);
// The studs, braces, lintels and sills of a frame that stand in no drawn wall (its wall was moved or deleted), and the columns
// in one line beside them. A column alone in a room is meant to stand there: not told.
std::vector<doc::ObjectId> membersOutsideWalls(const doc::Document& d);
}  // namespace sbr::construction
