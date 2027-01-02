#pragma once
// Lane light1 (docs/lanes/light1.md): the walls of a room as the placing (Lighting.cpp) and the room's proposal
// (LightingProposal.cpp) read them.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/doc/Lighting.h"

namespace sbr::doc::lighting {

bool inside(const std::vector<gp_Pnt>& outline, double x, double y);

// One straight face of a room: from its start along its length, the way into the room (an outer wall's: the way out).
struct Wall {
  gp_Pnt from;
  gp_Dir along{1, 0, 0}, inward{0, 1, 0};
  double length = 0;
  double at(const gp_Pnt& p) const;   // along it
  double off(const gp_Pnt& p) const;  // into the room
  gp_Pnt point(double t, double z) const;
};
std::vector<Wall> wallsOf(const std::vector<gp_Pnt>& outline);

bool openingOn(const Wall& wall, const LightModel::Opening& opening);  // whether the opening is in this wall
// Where the middle of a thing `half` wide each way can be on the wall at the height z: off the doors, the windows and the
// fixtures standing against it.
std::vector<std::pair<double, double>> freeOn(const LightModel& model, const Wall& wall, double floorZ, double z, double half);
std::optional<double> nearestFree(const std::vector<std::pair<double, double>>& free, double t);
double halfWidth(const std::string& kind);

// A storey's walls with no room behind them: their outer faces.
struct OuterWall {
  ObjectId room;
  Wall wall;
};
std::vector<OuterWall> outerWalls(const LightModel& model, int storey);

}  // namespace sbr::doc::lighting
