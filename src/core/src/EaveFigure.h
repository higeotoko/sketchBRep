// Lane partshape1 (docs/lanes/partshape1.md): an eave drawn part by part from what the model says of it: the roof's layers, the rafter
// or the 登り梁, the 桁, the wall's top and the ceiling, with the parts of the usual detail round them (BuildingParts.h). The whole at
// 1:10, the eave's edge (A) and the wall's top (B) beside it at 1:5. Only the drawing is made here: the caller has cut the model;
// u is 0 on the wall's line and grows into the house, heights are the world's.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "SillFigure.h"

namespace sbr::doc::detail {
struct EaveScene {
  // the wall (as FootScene's)
  double outer = -103, inner = 72.5, coreOut = -60, coreIn = 60;
  std::vector<FootLayer> outside, inside;
  bool layered = false;
  double insulation = 0;
  std::string insulationName;
  // the roof: its underside over the wall's line, its slope (rise over run), its edge, its layers from the top
  double under = 0, slope = 0.4, edge = -750;
  std::vector<FootLayer> roof;
  double timberDepth = 60;      // what carries the boards here: the 垂木, or the 登り梁 under them
  bool timberInLayers = true;   // the 垂木 is one of the layers
  std::string timberName;       // 「垂木 45×60 @455」
  double roofInsulation = 0;    // between and under the 垂木
  std::string roofInsulationName;
  bool ventLayer = false;       // the layers have a cavity of their own
  // けらば: the roof cut across its slope (`slope` 0 then, `fall` the roof's own): its 垂木 cut, on what runs out past the wall
  bool verge = false;
  double fall = 0;
  std::vector<double> rafters;          // the middles of the 垂木 cut
  double rafterWidth = 45;
  std::optional<FootMember> run;        // the 母屋 (or the けらばの腕木) under them
  // what the model has of the edge
  std::optional<FootMember> fascia;
  std::optional<double> gutterWidth, gutterHeight;
  bool gutterHalf = true;
  std::string soffit, fasciaName, gutterName;   // the finish table's words
  // the frame
  std::optional<FootMember> beam;       // the 桁
  std::vector<FootMember> members;      // others that show, cut or seen
  // the room
  std::optional<double> ceiling;        // its level ceiling's face
  double ceilingThick = 9.5;
  std::string ceilingName;
  double ceilingInsulation = 0, ceilingInsulationLow = 0;
  std::string ceilingInsulationName;
  bool slopedCeiling = false;          // the board follows the roof, under its insulation
  std::string wallFinish;
  std::string beamHeight;               // 「桁の天端 2FL+2,806」
};
FootFigure eaveFigure(const EaveScene& scene);
}  // namespace sbr::doc::detail
