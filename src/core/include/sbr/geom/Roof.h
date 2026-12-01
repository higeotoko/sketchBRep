// A roof as one solid from a plan outline, a pitch and overhangs (docs/90 G-08, docs/99).
// Gable (切妻), hip (寄棟) and shed (片流れ) over outlines whose corners are all right angles.
#pragma once

#include <map>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>

#include "sbr/Types.h"

namespace sbr::geom {

struct RoofSpec {
  std::string kind = "gable";   // gable | hip | shed
  std::vector<gp_Pnt> outline;  // plan corners (z ignored), closed implicitly: the lines the roof bears on
  double height = 0.0;          // z of the roof's underside above the outline (the top of the walls / plates)
  double pitch = 4.0;           // rise per 10 of run (寸勾配)
  double eave = 600.0;          // overhang beyond the outline at eaves, in plan (軒の出)
  double gableEave = 300.0;     // overhang at gable ends, in plan (けらばの出); shed: at the two sloping sides
  double thickness = 100.0;     // across the roof, at right angles to its slope
  // gable over one rectangle: ridge along its "long" or "short" side (several rectangles: always long).
  std::string ridge = "long";
  // shed: the plan direction the roof falls towards (snapped to the outline's nearer side direction).
  double fallX = 0.0, fallY = -1.0;
  // A gable roof over an outline with slanted sides (docs/138): the sides (0-based: side i runs
  // from outline corner i to i + 1) that end in gables. Empty: the shorter pair of parallel
  // opposite sides (the longer pair with ridge "short"). Not used for right-angled outlines.
  // With inward corners and none given: the ends of the wings (docs/160).
  std::vector<int> gableSides;
  // Sides with a pitch / an overhang of their own (docs/160), by side number as above. A side
  // not named has `pitch` and `eave` (`gableEave` where it stands upright). The overhang of a
  // gable side is its verge; a pitch there, and any in a shed roof, is not used. With either
  // given, a right-angled outline is worked out the way outlines with slanted sides are.
  std::map<int, double> sidePitch;
  std::map<int, double> sideEave;
  // Sides where the roof ends against a wall that stands higher (docs/161: a lower roof at the
  // upper storey's wall), by side number as above, for every kind: upright there, no overhang,
  // no plane rising from it. With any given, the outline is worked out side by side too.
  std::vector<int> wallSides;
  // Holes in the outline (C1-1: the roof all round an upper storey that stands free inside it):
  // plan corners of each (z ignored, either way round). Every side of a hole is a side against a
  // wall: upright, no overhang, no plane rising from it. The roof is the roof without the holes
  // (no eave is cut away by them, so every plane stays as it is), with the holes taken out.
  std::vector<std::vector<gp_Pnt>> holes;
};

struct RoofShape {
  TopoDS_Shape solid;
  double planArea = 0.0;     // of the roof seen from above, overhangs included (mm2)
  double slopeArea = 0.0;    // of its upper surface (mm2)
  double ridgeHeight = 0.0;  // z of its highest point
  double eaveHeight = 0.0;   // z of the lowest edge of its underside
  int parts = 0;             // rectangles the outline was covered with
};

// Refused with the reason when the outline has a corner that is not a right angle, crosses
// itself, or a size is not usable.
Result<RoofShape> makeRoof(const RoofSpec& spec);

// Everything above the roof's underside, within its plan (overhangs included), for `up` mm
// upwards: what a wall under the roof loses to stand up to it.
Result<TopoDS_Shape> roofSpaceAbove(const RoofSpec& spec, double up);

// The sides (numbered as drawn) a gable roof ends in gables at: those given, or the ones it
// chooses itself (sides against walls are not counted). Empty for other kinds and for outlines
// it cannot choose for. What keeps a roof's ridge where it is when its outline is cut (C1-1).
std::vector<int> roofGableSides(const RoofSpec& spec);

}  // namespace sbr::geom
