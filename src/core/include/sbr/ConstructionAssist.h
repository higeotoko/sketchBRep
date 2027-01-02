#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/doc/Document.h"

namespace sbr::construction {
// Read-only structural figures taken from the model's shape (docs/87), for the
// designer to check and then enter into the wall calculation:
//  - wind projected areas per storey and direction (the part up to FL + 1.35 m left out),
//  - floor-slab areas and plan extents per storey,
//  - column alignment (the share of upper posts with a post directly below) and the
//    posts standing on beams, with what they stand on,
//  - beam spans between the supports found under / at the ends of each beam, with
//    span / depth (judged only against a limit the caller gives with its basis).
// Geometry only: no loads, joints, sections or code compliance are assessed.
Result<std::string> structureAssist(const doc::Document& document, const std::string& options = "{}");

// Lane draw4 (製図レビュー 3 N-7): the outline of the shape the wind meets, as the 見付面積 estimate projects it (the same
// visible bodies and cells), between the heights lo and hi (model Z; hi infinite: to the top): the polygons (h, z) of each
// run of filled columns, h the model's Y for the wind along X (the YZ plane), its X for the wind along Y. A column is
// taken from lo to its highest filled cell in the band (an opening in a wall and the space under an eave counted with it:
// the outline of the elevation above the line, the safe side); its profile's corners kept within 1.5 cells (Douglas–Peucker), so the parts
// are the outline's straight runs. Empty when nothing is filled there.
std::vector<std::vector<std::array<double, 2>>> windOutlines(const doc::Document& document, bool windAlongX, double lo,
                                                             double hi, double cellMm = 25.0);

// Lane guidefix1 (docs/lanes/guide2.md 不具合 5): each storey's 見付面積 (mm²) above its cut (`cuts`: model Z, from the lowest
// up) as the 見付面積算定図 sums it: the parts of windOutlines, those of the storeys over it added.
std::vector<double> windStoreyAreas(const doc::Document& document, bool windAlongX, const std::vector<double>& cuts,
                                    double cellMm = 25.0);

// Lane wind1 (docs/lanes/wind1.md): the bodies the projections above are made of (all that is seen but the grid), as
// triangles in the world, for the wind pressure's faces (doc/WindLoad.h): one choice of what the wind meets for the wall
// quantity's 見付面積 and for 令87条. `lo`, `hi`: their box (x, y, z); no bodies: nothing seen.
struct WindBody {
  std::vector<std::array<gp_Pnt, 3>> triangles;
};
struct WindBodies {
  std::vector<WindBody> bodies;
  std::array<double, 3> lo{}, hi{};
  std::size_t skipped = 0;  // objects without faces
};
// `hiddenWalls` (lane structaudit2): the walls that are hidden with them, to tell what the wind misses without them.
WindBodies windBodies(const doc::Document& document, double cellMm = 25.0, bool hiddenWalls = false);
// Lane sheeteyes1: the empty cells (0) of a raster `nu` wide and `nv` high that the filled ones enclose (no way out to the
// raster's edge, side by side): windows in line through the house, seen through from one side to the other. The openings are
// closed when the wind blows: they count as the wall. Sky under an eave or over a lower roof is not enclosed.
std::vector<std::size_t> enclosedCells(const std::vector<std::uint8_t>& filled, int nu, int nv);
}  // namespace sbr::construction
