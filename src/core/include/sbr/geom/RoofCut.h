// A roof's outline cut by what stands higher in its plan (C1-1: a lower roof drawn under the
// upper storey). What is left is one roof or several, each ending against a wall where it was
// cut (docs/161), with the sides that were not cut roofed as before.
#pragma once

#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/geom/Roof.h"

namespace sbr::geom {

struct RoofCutPieces {
  // What is left, the largest first: the outline turned the way the roof was drawn, its sides
  // numbered from the first side of the roof that is left in it. Each can be built (makeRoof).
  std::vector<RoofSpec> pieces;
  double removed = 0.0;  // of the plan within the outline (mm2)
  int dropped = 0;       // strips narrower than a roof can be (kRoofStripWidth), left out
};

// A strip left between the upper storey and the roof's own edge narrower than this is no roof.
constexpr double kRoofStripWidth = 150.0;

// `regions`: plan outlines (z ignored, either way round) of what stands higher. The sides of a
// piece that lie on the roof's sides keep those sides' pitch, overhang, gable and wall marks;
// the sides made by the cut are sides against a wall. A gable roof keeps the gables it had
// chosen, a shed roof its plane. A region standing free inside the outline (roof all round it)
// becomes a hole of the piece (RoofSpec::holes); holes the roof has stay. Refused, and nothing
// is given, when nothing would be cut, nothing would be left, or a piece cannot be roofed.
Result<RoofCutPieces> cutRoofOutline(const RoofSpec& spec, const std::vector<std::vector<gp_Pnt>>& regions);

}  // namespace sbr::geom
