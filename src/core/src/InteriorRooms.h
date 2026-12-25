// A room as the 展開図 need it (InteriorElevations.cpp), shared with the construction set's sheets (InteriorDetailSheets.cpp).
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/SlopedCeiling.h"

namespace sbr::doc::interior {
struct Room {
  RoomInfo info;
  std::vector<gp_Pnt> outline;  // its inner outline (the wall faces), else the walls' lines
  bool inner = false;
  std::string level;            // the storey's floor level's name
  double floor = 0.0;           // its floor (the storey's level and the room's own step)
  std::optional<double> ceiling;
  bool board = false;           // the ceiling is a board in the model (else only the height given)
  double top = 0.0;             // how high the drawing goes: the ceiling, else the walls' top
  RoomFinish finish;
  // Lane nobori4: a sloped ceiling (勾配天井): ceiling is then its average height (令21条2項), top its highest.
  std::optional<SlopedCeiling> sloped;
};
// Lane housefix2: which of the four looks (a 0, b 1, c 2, d 3) sees the wall nearest to a point of the room; -1: not in it.
int nearestSide(const std::vector<gp_Pnt>& outline, double x, double y);
std::optional<Room> roomOf(const Document& document, const RoomInfo& info);
}  // namespace sbr::doc::interior
