// Lane refbuild3: what an earth floor (EarthFloor.cpp) and a lowered timber floor (LoweredFloor.cpp) have in common: the
// frames' grids and a room's outline on them, the step at the raised floor's edge. Defined in EarthFloor.cpp.
#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Modeler.h"

namespace sbr::doc::floorparts {
struct FrameGrid {
  ObjectId frame;
  std::string name;
  nlohmann::json inputs;
  gp_Trsf toGrid;
  std::vector<double> xs, ys;
};
struct StepRun {
  gp_Pnt a, b;        // on the outline, plan
  double width = 0;   // across (見込み); 0: by the sill under it
  std::string where;  // for the result
};
struct StepPiece {
  ObjectId id;
  double length = 0;
};
struct StepFit {
  std::vector<StepPiece> pieces;
  bool moved = false;  // pushed back or split
  bool left = false;   // something still overlaps
  double back = 0;     // where the back face ended across the run (from the line towards the lower floor)
  bool none = false;   // no piece is left (all of it stood in something)
};

std::string attribute(const Document& d, const Object& o, const std::string& key);
bool isRoom(const Object& o);
double area2(const std::vector<gp_Pnt>& p);
bool inside(const std::vector<gp_Pnt>& poly, double x, double y);
double toOutline(const std::vector<gp_Pnt>& poly, double x, double y);
nlohmann::json points(const std::vector<gp_Pnt>& outline);
std::string mm(double v);
std::string flText(double offset);
std::vector<FrameGrid> frameGrids(const Modeler& m);
// "" and the rectangles; "outside" (not under this frame); "off_grid".
std::string gridRectangles(const FrameGrid& f, const std::vector<gp_Pnt>& outline, std::vector<std::array<int, 4>>& rects);
nlohmann::json foundationInputs(const Document& d, const ObjectId& plan);
std::vector<ObjectId> stepsOf(const Document& d, const ObjectId& room);
bool sillUnder(const Document& d, double x, double y, double floorZ, double& top, double& width);
// Pieces taken away as a plain removal (no wall is fitted again for them).
void dropTrial(Modeler& m, const std::vector<ObjectId>& ids);
// `startBack`: where the step's back face starts across the run (none: centred on it).
StepFit fitStep(Modeler& m, const StepRun& run, Modeler::MemberSpec spec, double floorZ, const ObjectId& roomId,
                std::optional<double> startBack = std::nullopt);
const RoomInfo* findRoom(const std::vector<RoomInfo>& rooms, const ObjectId& id);
double lowestFloor(const std::vector<RoomInfo>& rooms);
bool sameOutline(const std::vector<gp_Pnt>& a, const std::vector<gp_Pnt>& b);
}  // namespace sbr::doc::floorparts
