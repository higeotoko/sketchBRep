// Lane partshape1 (docs/lanes/partshape1.md): the foot of an outer wall drawn part by part from what the model says of it: the
// foundation with its bars and what is laid under it (FoundationSectionDraw.h), the sill, the floor and the wall's layers as the
// things they are (BuildingParts.h). The whole at 1:10, the wall's foot beside it at 1:5. Only the drawing is made here: the caller
// has cut the model and gives the sizes; u is 0 on the wall's line and grows into the house, heights are the world's.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "FoundationSectionDraw.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc::detail {
struct FootLayer {
  std::string name;
  double thickness = 0;
};
struct FootMember {
  std::string role, name;          // 「大引 90×90」
  double u0 = 0, z0 = 0, u1 = 0, z1 = 0;
  bool along = false;              // it runs with the cut
  bool beyond = false;             // not cut: seen past the cut
};
struct FootScene {
  // the wall
  double outer = -103, inner = 72.5;                // its faces
  double coreOut = -60, coreIn = 60;
  std::vector<FootLayer> outside, inside;           // from the core outwards; inwards. Empty with `layered` false: not known
  bool layered = false;
  bool exposedInside = false;                       // 真壁: the columns show inside
  double foot = 0;                                  // its foot, as it is drawn (the skirt past the sill left out)
  double insulation = 0;                            // between the columns; 0: none, or not there
  std::string insulationName;
  // the sill and the floor
  std::optional<FootMember> sill;
  std::vector<FootMember> members;
  bool floor = false;
  double floorTop = 0, floorUnder = 0;              // the boards' underside
  std::vector<FootLayer> floorLayers;               // from the top, their sum the floor's thickness
  double floorInsulation = 0, floorInsulationTop = 0;
  std::string floorInsulationName;
  bool earthFloor = false;
  double earthTop = 0, earthThick = 150;
  std::string earthFinish;
  std::string wallFinish, floorFinish, skirtingName, foundationFinish;
  gp_Pnt place;                                     // on the wall's line
  std::string level;                                // 「1FL」
  double levelZ = 0;
  // the foundation; its stem's middle
  FoundationFigure foundation;
  double stemAt = 0;
  std::string packing;                              // its kind, no size
  struct Unit {
    double u0 = 0, z = 0;                           // its outer face by the wall; the floor it is set at
    std::string name;
  };
  std::optional<Unit> unit;                         // a unit bath there: it stands on the foundation, no floor under it
  bool packingVents = false;
};
struct FootFigure {
  draw::View view;
  std::vector<std::string> standard;                // what is drawn by the usual detail
  double scale = 10;
};
FootFigure sillFigure(const Document& document, FootScene scene);
}  // namespace sbr::doc::detail
